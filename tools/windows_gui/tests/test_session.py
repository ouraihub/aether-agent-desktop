from __future__ import annotations

import logging
import os
import sys
from pathlib import Path
from unittest.mock import Mock

import pytest

from gui_testkit import SubprocessLauncher, WindowSpec
from gui_testkit.core.errors import AmbiguousWindowError, ProcessStartError
from gui_testkit.runtime.session import GuiSession, unique_window


def test_unique_window_returns_none_or_the_only_match() -> None:
    spec = WindowSpec(title="Main")
    assert unique_window([], spec, 42) is None
    assert unique_window([0x101], spec, 42) == 0x101


def test_unique_window_rejects_ambiguous_matches() -> None:
    spec = WindowSpec(title_contains="Document")
    with pytest.raises(AmbiguousWindowError, match="0x101.*0x102"):
        unique_window([0x101, 0x102], spec, 42)


class FakeProcess:
    pid = 4242

    def __init__(self, exit_code: int | None = None) -> None:
        self.exit_code = exit_code
        self.terminated = False
        self.killed = False
        self.wait_calls: list[float | None] = []

    def poll(self) -> int | None:
        return self.exit_code

    def wait(self, timeout: float | None = None) -> int:
        self.wait_calls.append(timeout)
        if self.exit_code is None:
            self.exit_code = 0
        return self.exit_code

    def terminate(self) -> None:
        self.terminated = True
        self.exit_code = 1

    def kill(self) -> None:
        self.killed = True
        self.exit_code = -9


class FakeLauncher:
    def __init__(
        self,
        process: FakeProcess | None = None,
        error: OSError | None = None,
    ):
        self.process = process or FakeProcess()
        self.error = error
        self.command: list[str] | None = None
        self.cwd: Path | None = None

    def start(self, command: list[str], cwd: Path) -> FakeProcess:
        self.command = command
        self.cwd = cwd
        if self.error is not None:
            raise self.error
        return self.process



class FakeAdapter:
    name = "fake"
    main_window = WindowSpec(title="fake")
    launch_args: tuple[str, ...] = ()


def test_spawn_failure_is_reported_as_typed_error(tmp_path: Path) -> None:
    launcher = FakeLauncher(error=OSError("missing exe"))
    executable = tmp_path / "fake.exe"
    executable.touch()
    session = GuiSession(
        executable, FakeAdapter(), tmp_path / "evidence",
        logging.getLogger("test"), process_launcher=launcher,
    )
    with pytest.raises(ProcessStartError, match="missing exe"):
        session.__enter__()


def test_cleanup_waits_for_only_owned_process(tmp_path: Path, monkeypatch) -> None:
    process = FakeProcess()
    launcher = FakeLauncher(process)
    session = GuiSession(
        tmp_path / "fake.exe", FakeAdapter(), tmp_path / "evidence",
        logging.getLogger("test"), process_launcher=launcher,
    )
    monkeypatch.setattr(Path, "is_file", lambda _: True)
    monkeypatch.setattr(session, "_wait_for_main_window", lambda: Mock())
    with pytest.raises(RuntimeError, match="scenario failure"):
        with session:
            raise RuntimeError("scenario failure")
    assert process.wait_calls == [3]
    assert not process.terminated
    assert not process.killed


def test_cleanup_terminates_only_owned_process_after_wait_timeout(
    tmp_path: Path, monkeypatch
) -> None:
    class SlowProcess(FakeProcess):
        def wait(self, timeout: float | None = None) -> int:
            self.wait_calls.append(timeout)
            if timeout == 3:
                import subprocess

                raise subprocess.TimeoutExpired("fake", timeout)
            self.exit_code = 1
            return self.exit_code

    process = SlowProcess()
    launcher = FakeLauncher(process)
    session = GuiSession(
        tmp_path / "fake.exe", FakeAdapter(), tmp_path / "evidence",
        logging.getLogger("test"), process_launcher=launcher,
    )
    monkeypatch.setattr(Path, "is_file", lambda _: True)
    monkeypatch.setattr(session, "_wait_for_main_window", lambda: Mock())
    with session:
        pass
    assert process.terminated
    assert not process.killed
    assert process.wait_calls == [3, 2]


def test_launcher_overrides_only_the_child_environment(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.setenv("GUI_TEST_PROFILE", "parent")
    launcher = SubprocessLauncher(env_overrides={"GUI_TEST_PROFILE": "child"})
    probe = (
        "import os, pathlib; "
        "pathlib.Path('profile').write_text(os.environ['GUI_TEST_PROFILE'])"
    )
    process = launcher.start([sys.executable, "-c", probe], tmp_path)
    assert process.wait(timeout=5) == 0
    assert (tmp_path / "profile").read_text() == "child"
    assert os.environ["GUI_TEST_PROFILE"] == "parent"


def test_already_exited_process_never_requests_window_close(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    process = FakeProcess(exit_code=0)
    session = GuiSession(
        tmp_path / "fake.exe", FakeAdapter(), tmp_path,
        logging.getLogger("test"), process_launcher=FakeLauncher(process),
    )
    (tmp_path / "fake.exe").touch()
    monkeypatch.setattr(session, "_wait_for_main_window", lambda: Mock())
    monkeypatch.setattr(session, "_request_close", lambda: pytest.fail("PID exited"))
    with caplog.at_level(logging.INFO), session:
        pass
    assert "process_stopped" in caplog.messages
