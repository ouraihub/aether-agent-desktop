"""Lifecycle owner for one test-spawned desktop process."""

from __future__ import annotations

import logging
import subprocess
import time
from pathlib import Path

from .contracts import (
    FrontendAdapter,
    ProcessLauncher,
    SpawnedProcess,
    WindowDriver,
    WindowSpec,
)
from .errors import (
    CleanupError,
    ProcessExitedError,
    ProcessStartError,
    WindowNotFoundError,
)
from .win32_driver import Win32WindowDriver, matches_window, owned_windows


class SubprocessLauncher:
    def start(self, command: list[str], cwd: Path) -> SpawnedProcess:
        return subprocess.Popen(command, cwd=str(cwd))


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
        self.process_launcher = process_launcher or SubprocessLauncher()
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
        self.logger.info(
            "process_started",
            extra={"event": "process_started", "pid": self.pid, "exe": self.executable},
        )
        try:
            self.window = self._wait_for_main_window()
        except Exception:
            self._stop_owned_process()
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
            for hwnd in owned_windows(self.pid):
                if matches_window(hwnd, self.adapter.main_window):
                    return Win32WindowDriver(self.pid, hwnd)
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
            for hwnd in owned_windows(self.pid):
                if matches_window(hwnd, spec):
                    return Win32WindowDriver(self.pid, hwnd)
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

    def _stop_owned_process(self) -> None:
        assert self.process is not None
        failures: list[str] = []
        for hwnd in owned_windows(self.pid, visible_only=False):
            try:
                import win32con
                import win32gui

                if not win32gui.IsWindow(hwnd):
                    continue
                win32gui.PostMessage(hwnd, win32con.WM_CLOSE, 0, 0)
            except Exception as exc:
                # A window may close between enumeration and PostMessage.
                # Recheck ownership state before treating that race as failure.
                if not win32gui.IsWindow(hwnd):
                    continue
                failures.append(f"HWND {hwnd:#x}: {exc}")
        try:
            self.process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            self.process.terminate()
            try:
                self.process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.logger.info(
            "process_stopped",
            extra={"event": "process_stopped", "pid": self.pid,
                   "result": self.process.poll()},
        )
        if failures:
            raise CleanupError("; ".join(failures))

    def __exit__(self, exc_type, exc, traceback) -> None:
        if self.process is None:
            return
        try:
            self._stop_owned_process()
        except CleanupError:
            if exc is None:
                raise
            self.logger.exception(
                "cleanup_failed_after_scenario_error",
                extra={"event": "cleanup_failed", "pid": self.pid},
            )
