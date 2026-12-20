"""Lifecycle owner for one test-spawned desktop process."""

from __future__ import annotations

import logging
import os
import subprocess
import time
from collections.abc import Mapping, Sequence
from pathlib import Path

import pywintypes
import win32con
import win32gui
import win32process

from ..adapters.win32.driver import Win32WindowDriver, matches_window, owned_windows
from ..core.contracts import (
    FrontendAdapter,
    ProcessLauncher,
    SpawnedProcess,
    WindowDriver,
    WindowSpec,
)
from ..core.errors import (
    AmbiguousWindowError,
    CleanupError,
    ProcessExitedError,
    ProcessStartError,
    WindowNotFoundError,
)


def unique_window(matches: list[int], spec: WindowSpec, pid: int) -> int | None:
    if len(matches) > 1:
        handles = [f"{hwnd:#x}" for hwnd in matches]
        raise AmbiguousWindowError(
            f"Multiple windows match {spec!r} for PID {pid}: {handles}"
        )
    return matches[0] if matches else None


class SubprocessLauncher:
    """Start an owned process with optional child-only environment overrides."""

    def __init__(self, *, env_overrides: Mapping[str, str] | None = None) -> None:
        self.env_overrides = dict(env_overrides) if env_overrides else None

    def start(self, command: Sequence[str], cwd: Path) -> SpawnedProcess:
        env = None
        if self.env_overrides is not None:
            env = os.environ.copy()
            env.update(self.env_overrides)
        return subprocess.Popen(command, cwd=cwd, env=env)


class GuiSession:
    def __init__(
        self,
        executable: Path,
        adapter: FrontendAdapter,
        evidence_dir: Path,
        logger: logging.Logger,
        *,
        args: tuple[str, ...] = (),
        cwd: Path | None = None,
        window_timeout: float = 12.0,
        process_launcher: ProcessLauncher | None = None,
    ) -> None:
        self.executable = executable.resolve()
        self.adapter = adapter
        self.evidence_dir = evidence_dir
        self.logger = logger
        self.args = args
        self.cwd = (cwd or self.executable.parent).resolve()
        self.window_timeout = window_timeout
        self.process_launcher = (
            SubprocessLauncher() if process_launcher is None else process_launcher
        )
        self.process: SpawnedProcess | None = None
        self.window: WindowDriver | None = None

    def __enter__(self) -> GuiSession:
        if not self.executable.is_file():
            raise ProcessStartError(f"Executable not found: {self.executable}")
        self.evidence_dir.mkdir(parents=True, exist_ok=True)
        try:
            self.process = self.process_launcher.start(
                [str(self.executable), *self.adapter.launch_args, *self.args],
                self.cwd,
            )
        except OSError as exc:
            raise ProcessStartError(str(exc)) from exc
        try:
            self.logger.info(
                "process_started",
                extra={"event": "process_started", "pid": self.pid,
                       "exe": self.executable},
            )
            self.window = self._wait_for_main_window()
        except BaseException as failure:
            self._cleanup(failure)
            raise
        return self

    @property
    def pid(self) -> int:
        if self.process is None:
            raise RuntimeError("GUI session has not started")
        return self.process.pid

    def _wait_for_main_window(self) -> WindowDriver:
        assert self.process is not None
        deadline = time.monotonic() + self.window_timeout
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                raise ProcessExitedError(
                    f"PID {self.pid} exited before main window: {self.process.poll()}"
                )
            matches = [
                hwnd for hwnd in owned_windows(self.pid)
                if matches_window(hwnd, self.adapter.main_window)
            ]
            hwnd = unique_window(matches, self.adapter.main_window, self.pid)
            if hwnd is not None:
                self.logger.info(
                    "window_matched",
                    extra={"event": "window_matched", "pid": self.pid,
                           "hwnd": hwnd, "step": "main_window"},
                )
                return Win32WindowDriver(self.pid, hwnd, self.logger)
            time.sleep(0.05)
        raise WindowNotFoundError(
            f"No window matching {self.adapter.main_window!r} for PID {self.pid}"
        )

    def wait_window(
        self, spec: WindowSpec, *, timeout: float | None = None
    ) -> WindowDriver:
        wait_time = self.window_timeout if timeout is None else timeout
        deadline = time.monotonic() + wait_time
        while time.monotonic() < deadline:
            if self.process is None:
                raise ProcessExitedError("GUI session has not started")
            if self.process.poll() is not None:
                raise ProcessExitedError(
                    f"PID {self.pid} exited while waiting for {spec!r}: "
                    f"{self.process.poll()}"
                )
            matches = [
                hwnd for hwnd in owned_windows(self.pid)
                if matches_window(hwnd, spec)
            ]
            hwnd = unique_window(matches, spec, self.pid)
            if hwnd is not None:
                self.logger.info(
                    "window_matched",
                    extra={"event": "window_matched", "pid": self.pid,
                           "hwnd": hwnd, "step": "wait_window"},
                )
                return Win32WindowDriver(self.pid, hwnd, self.logger)
            time.sleep(0.05)
        raise WindowNotFoundError(
            f"No window matching {spec!r} for PID {self.pid}"
        )

    def wait_dialog(self, title: str, *, timeout: float | None = None) -> WindowDriver:
        return self.wait_window(
            WindowSpec(class_name="#32770", title=title), timeout=timeout
        )

    def capture(self, name: str) -> None:
        assert self.window is not None
        snapshot = self.window.screenshot(self.evidence_dir / f"{name}.png")
        self.logger.info(
            "screenshot_captured",
            extra={"event": "screenshot_captured", "pid": self.pid,
                   "hwnd": snapshot.hwnd, "step": name},
        )

    def _request_close(self) -> list[str]:
        failures: list[str] = []
        try:
            windows = owned_windows(self.pid, visible_only=False)
        except (OSError, pywintypes.error) as exc:
            return [f"Could not enumerate owned windows: {exc}"]
        for hwnd in windows:
            try:
                _, owner = win32process.GetWindowThreadProcessId(hwnd)
                if owner == self.pid:
                    win32gui.PostMessage(hwnd, win32con.WM_CLOSE, 0, 0)
            except (OSError, pywintypes.error) as exc:
                if win32gui.IsWindow(hwnd):
                    failures.append(f"HWND {hwnd:#x}: {exc}")
        return failures

    def _stop_owned_process(self) -> None:
        assert self.process is not None
        process = self.process
        result = process.poll()
        failures: list[str] = []
        if result is None:
            failures = self._request_close()
            try:
                try:
                    result = process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.terminate()
                    try:
                        result = process.wait(timeout=2)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        result = process.wait(timeout=2)
            except (OSError, subprocess.TimeoutExpired) as exc:
                detail = "; ".join([*failures, f"PID {self.pid}: {exc}"])
                raise CleanupError(detail) from exc
        self.logger.info(
            "process_stopped",
            extra={"event": "process_stopped", "pid": self.pid, "result": result},
        )
        if failures:
            raise CleanupError("; ".join(failures))

    def _cleanup(self, failure: BaseException | None) -> None:
        try:
            self._stop_owned_process()
        except Exception as cleanup_error:
            if failure is None:
                raise
            failure.add_note(f"GUI cleanup also failed: {cleanup_error}")
            self.logger.exception(
                "cleanup_failed_after_scenario_error",
                extra={"event": "cleanup_failed", "pid": self.pid},
            )

    def __exit__(self, exc_type, exc, traceback) -> None:
        if self.process is not None:
            self._cleanup(exc)
