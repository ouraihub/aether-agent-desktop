from __future__ import annotations

import json
from pathlib import Path
from unittest.mock import Mock

import pytest

from gui_testkit import GenericFrontend, GuiSession, WindowSnapshot, WindowSpec
from gui_testkit.core.errors import CleanupError, WindowNotFoundError
from gui_testkit.testing.pytest_plugin import GuiSessionFactory


@pytest.mark.parametrize("phase", ["window", "baseline", "assertion"])
@pytest.mark.parametrize("cleanup_error", [False, True])
def test_fixture_preserves_failure_and_closes_evidence(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, phase: str, cleanup_error: bool
) -> None:
    executable = tmp_path / "fake.exe"
    executable.touch()
    evidence = tmp_path / "evidence"
    frontend = GenericFrontend("fake", WindowSpec(title="fake"))
    process = Mock(pid=4242, poll=Mock(return_value=None), wait=Mock(return_value=0))
    launcher = Mock(start=Mock(return_value=process))
    window = Mock()
    snapshot = WindowSnapshot(
        4242, 1, "fake", "test", (0, 0, 1, 1), (0, 0, 1, 1), 96
    )

    def screenshot(path: Path) -> WindowSnapshot:
        if phase == "baseline":
            raise OSError("capture failed")
        path.write_bytes(b"baseline")
        return snapshot

    window.screenshot.side_effect = screenshot

    def find_window(_session: GuiSession):
        if phase == "window":
            raise WindowNotFoundError("window missing")
        return window

    monkeypatch.setattr(GuiSession, "_wait_for_main_window", find_window)
    monkeypatch.setattr(GuiSession, "_request_close", lambda _: [])
    if cleanup_error:
        process.wait.side_effect = OSError("cannot wait")
    expected = {
        "window": (WindowNotFoundError, "window missing"),
        "baseline": (OSError, "capture failed"),
        "assertion": (AssertionError, "business failed"),
    }
    failure_type, message = expected[phase]
    with pytest.raises(failure_type, match=message) as caught:
        with GuiSessionFactory()(
            executable, frontend, evidence_dir=evidence, process_launcher=launcher,
        ):
            assert (evidence / "baseline.png").read_bytes() == b"baseline"
            raise AssertionError("business failed")

    log = evidence / "run.jsonl"
    # Windows cannot rename this file while the FileHandler still has it open.
    closed_log = log.rename(evidence / "closed.jsonl")
    records = [json.loads(line) for line in closed_log.read_text("utf-8").splitlines()]
    if cleanup_error:
        assert any(record["event"] == "cleanup_failed" for record in records)
        assert "cannot wait" in caught.value.__notes__[0]
    else:
        assert any(record["event"] == "process_stopped" for record in records)
        assert not hasattr(caught.value, "__notes__")


def test_cleanup_failure_is_reported_without_a_business_error(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    executable = tmp_path / "fake.exe"
    executable.touch()
    process = Mock(pid=4242, poll=Mock(return_value=None))
    process.wait.side_effect = OSError("cannot wait")
    launcher = Mock(start=Mock(return_value=process))
    monkeypatch.setattr(GuiSession, "_wait_for_main_window", lambda _: Mock())
    monkeypatch.setattr(GuiSession, "_request_close", lambda _: [])
    with (
        pytest.raises(CleanupError, match="cannot wait"),
        GuiSessionFactory()(
            executable, GenericFrontend("fake", WindowSpec(title="fake")),
            evidence_dir=tmp_path, process_launcher=launcher,
        ),
    ):
        pass
