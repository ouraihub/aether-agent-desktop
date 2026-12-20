"""Concrete PID-checked Win32 implementation of the public window protocol."""

from __future__ import annotations

import ctypes
import json
import logging
import time
from collections.abc import Iterator
from contextlib import contextmanager
from dataclasses import asdict
from pathlib import Path

import win32api
import win32con
import win32gui
import win32process
from PIL import ImageGrab

from ...core.contracts import DialogControl, WindowSnapshot, WindowSpec
from ...core.errors import (
    ControlNotFoundError,
    FocusError,
    InteractionError,
    WindowOwnershipError,
)


@contextmanager
def _physical_pixels() -> Iterator[None]:
    # Match per-monitor-aware windows and Pillow's physical screen pixels
    # without changing the test runner's process-wide DPI awareness.
    set_context = ctypes.windll.user32.SetThreadDpiAwarenessContext
    set_context.argtypes = [ctypes.c_void_p]
    set_context.restype = ctypes.c_void_p
    previous = set_context(ctypes.c_void_p(-4))  # PER_MONITOR_AWARE_V2
    if not previous:
        raise InteractionError("Could not enter per-monitor DPI context")
    try:
        yield
    finally:
        set_context(previous)


def owned_windows(pid: int, *, visible_only: bool = True) -> list[int]:
    found: list[int] = []

    def visit(hwnd: int, _: int) -> bool:
        if win32gui.IsWindow(hwnd):
            _, owner = win32process.GetWindowThreadProcessId(hwnd)
            if owner == pid and (not visible_only or win32gui.IsWindowVisible(hwnd)):
                found.append(hwnd)
        return True

    win32gui.EnumWindows(visit, 0)
    return found


def matches_window(hwnd: int, spec: WindowSpec) -> bool:
    if spec.class_name is not None and win32gui.GetClassName(hwnd) != spec.class_name:
        return False
    title = win32gui.GetWindowText(hwnd)
    if spec.title is not None and title != spec.title:
        return False
    if spec.title_contains is not None and spec.title_contains not in title:
        return False
    return True


class Win32WindowDriver:
    def __init__(
        self, pid: int, hwnd: int, logger: logging.Logger | None = None
    ) -> None:
        self.pid = pid
        self.hwnd = hwnd
        self.logger = logger
        self._verify_owner()

    def _step(self, action: str, **details: object) -> None:
        if self.logger is not None:
            safe_details = {
                key: str(value) if isinstance(value, Path) else value
                for key, value in details.items()
            }
            self.logger.info(
                "interaction",
                extra={"event": "interaction", "pid": self.pid,
                       "hwnd": self.hwnd, "step": action,
                       "details": safe_details},
            )

    def _focus_diagnostic(self) -> str:
        foreground = win32gui.GetForegroundWindow()
        foreground_title = (
            win32gui.GetWindowText(foreground) if foreground else ""
        )
        foreground_pid = 0
        foreground_thread = (
            win32process.GetWindowThreadProcessId(foreground)[0]
            if foreground else 0
        )
        if foreground:
            _, foreground_pid = win32process.GetWindowThreadProcessId(foreground)
        return (
            f"target_hwnd={self.hwnd:#x} target_title="
            f"{win32gui.GetWindowText(self.hwnd)!r} "
            f"target_visible={bool(win32gui.IsWindowVisible(self.hwnd))} "
            f"target_iconic={bool(win32gui.IsIconic(self.hwnd))} "
            f"foreground_hwnd={foreground:#x} "
            f"foreground_title={foreground_title!r} "
            f"foreground_pid={foreground_pid} "
            f"foreground_thread={foreground_thread} "
            f"target_thread={win32process.GetWindowThreadProcessId(self.hwnd)[0]} "
            f"target_rect={win32gui.GetWindowRect(self.hwnd)}"
        )

    def _verify_owner(self) -> None:
        if not win32gui.IsWindow(self.hwnd):
            raise WindowOwnershipError(f"HWND {self.hwnd:#x} no longer exists")
        _, actual_pid = win32process.GetWindowThreadProcessId(self.hwnd)
        if actual_pid != self.pid:
            raise WindowOwnershipError(
                f"HWND {self.hwnd:#x} belongs to PID {actual_pid}, expected {self.pid}"
            )

    @_physical_pixels()
    def snapshot(self) -> WindowSnapshot:
        self._verify_owner()
        return WindowSnapshot(
            pid=self.pid,
            hwnd=self.hwnd,
            title=win32gui.GetWindowText(self.hwnd),
            class_name=win32gui.GetClassName(self.hwnd),
            window_rect=win32gui.GetWindowRect(self.hwnd),
            client_rect=win32gui.GetClientRect(self.hwnd),
            dpi=ctypes.windll.user32.GetDpiForWindow(self.hwnd),
        )

    def focus(self) -> None:
        self._verify_owner()
        current_thread = win32api.GetCurrentThreadId()
        target_thread, _ = win32process.GetWindowThreadProcessId(self.hwnd)
        foreground = win32gui.GetForegroundWindow()
        foreground_thread = (
            win32process.GetWindowThreadProcessId(foreground)[0]
            if foreground else 0
        )
        user32 = ctypes.windll.user32
        user32.AllowSetForegroundWindow(self.pid)
        for _ in range(3):
            attached: list[int] = []
            try:
                for thread in (target_thread, foreground_thread):
                    if thread and thread != current_thread and thread not in attached:
                        if user32.AttachThreadInput(current_thread, thread, True):
                            attached.append(thread)
                if win32gui.IsIconic(self.hwnd):
                    win32gui.ShowWindow(self.hwnd, win32con.SW_RESTORE)
                win32gui.SetWindowPos(
                    self.hwnd,
                    win32con.HWND_TOP,
                    0,
                    0,
                    0,
                    0,
                    win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_SHOWWINDOW,
                )
                win32gui.BringWindowToTop(self.hwnd)
                user32.SetForegroundWindow(self.hwnd)
                user32.SetActiveWindow(self.hwnd)
                user32.SetFocus(self.hwnd)
                time.sleep(0.12)
                if win32gui.GetForegroundWindow() == self.hwnd:
                    self._step("focus", result="passed")
                    return
            finally:
                for thread in reversed(attached):
                    user32.AttachThreadInput(current_thread, thread, False)
            time.sleep(0.08)
        details = self._focus_diagnostic()
        self._step("focus_failed", diagnostic=details)
        raise FocusError(f"Could not focus owned window: {details}")

    def maximize(self) -> None:
        self._verify_owner()
        win32gui.ShowWindow(self.hwnd, win32con.SW_MAXIMIZE)
        self.focus()
        self._step("maximize")

    @_physical_pixels()
    def resize_client(self, width: int, height: int) -> WindowSnapshot:
        self._verify_owner()
        if width <= 0 or height <= 0:
            raise ValueError("Client dimensions must be positive")
        for _ in range(3):
            left, top, right, bottom = win32gui.GetWindowRect(self.hwnd)
            _, _, client_width, client_height = win32gui.GetClientRect(self.hwnd)
            delta_width = width - client_width
            delta_height = height - client_height
            win32gui.SetWindowPos(
                self.hwnd,
                None,
                left,
                top,
                right - left + delta_width,
                bottom - top + delta_height,
                win32con.SWP_NOZORDER | win32con.SWP_NOACTIVATE,
            )
            self.focus()
            result = self.snapshot()
            actual = result.client_rect[2:]
            if actual == (width, height):
                self._step(
                    "resize_client", width=width, height=height,
                    result="passed",
                )
                return result
        raise InteractionError(
            f"Requested client {width}x{height}, got "
            f"{result.client_rect[2]}x{result.client_rect[3]}"
        )

    def type_ascii(self, text: str) -> None:
        """Inject printable ASCII as WM_CHAR, bypassing the active IME."""
        if any(ord(char) > 0x7F or ord(char) < 0x20 for char in text):
            raise ValueError("type_ascii accepts printable ASCII only")
        self._verify_owner()
        self.focus()
        for char in text:
            win32gui.PostMessage(self.hwnd, win32con.WM_CHAR, ord(char), 0)
        time.sleep(0.15)
        self._step("type_ascii", characters=len(text))

    def type_text(self, text: str, *, replace: bool = False) -> None:
        self.focus()

        import win32clipboard

        win32clipboard.OpenClipboard()
        try:
            win32clipboard.EmptyClipboard()
            win32clipboard.SetClipboardText(text, win32con.CF_UNICODETEXT)
        finally:
            win32clipboard.CloseClipboard()
        if replace:
            self.send_key(ord("A"), ctrl=True)
        self.send_key(ord("V"), ctrl=True)
        self._step("type_text", characters=len(text), replace=replace)

    def _find_control(self, text: str, class_name: str | None) -> DialogControl:
        candidates = [
            item for item in self.controls()
            if item.text == text and (
                class_name is None or item.class_name == class_name
            )
        ]
        if not candidates:
            raise ControlNotFoundError(
                f"Control not found text={text!r} class={class_name!r}"
            )
        return candidates[0]

    def click_control(self, text: str, *, class_name: str | None = None) -> None:
        control = self._find_control(text, class_name)
        self._verify_owner()
        self.focus()
        win32gui.SendMessage(control.hwnd, win32con.BM_CLICK, 0, 0)
        time.sleep(0.15)
        self._step("click_control", text=text, class_name=control.class_name)

    def focus_control(self, text: str, *, class_name: str | None = None) -> None:
        control = self._find_control(text, class_name)
        self._verify_owner()
        self.focus()
        win32gui.SetFocus(control.hwnd)
        time.sleep(0.05)
        self._step("focus_control", text=text, class_name=control.class_name)

    def screenshot(self, path: Path) -> WindowSnapshot:
        return self._screenshot(path, client=False)

    def screenshot_client(self, path: Path) -> WindowSnapshot:
        """Capture pixels in the same client coordinates as click_client."""
        return self._screenshot(path, client=True)

    @_physical_pixels()
    def _screenshot(self, path: Path, *, client: bool) -> WindowSnapshot:
        self.focus()
        info = self.snapshot()
        bounds = info.window_rect
        if client:
            left, top, right, bottom = info.client_rect
            bounds = (
                *win32gui.ClientToScreen(self.hwnd, (left, top)),
                *win32gui.ClientToScreen(self.hwnd, (right, bottom)),
            )
        path.parent.mkdir(parents=True, exist_ok=True)
        ImageGrab.grab(bounds, all_screens=True).save(path)
        self._step("screenshot", path=path, client=client)
        path.with_suffix(path.suffix + ".json").write_text(
            json.dumps(asdict(info), ensure_ascii=False, indent=2), encoding="utf-8"
        )
        return info

    def _pointer(self, x: int, y: int) -> tuple[int, int]:
        self.focus()
        left, top, right, bottom = win32gui.GetClientRect(self.hwnd)
        if not (left <= x < right and top <= y < bottom):
            self._step("pointer_rejected", x=x, y=y, reason="outside_client")
            raise InteractionError(f"Point {(x, y)} is outside the client area")
        point = win32gui.ClientToScreen(self.hwnd, (x, y))
        hit = win32gui.WindowFromPoint(point)
        if win32gui.GetAncestor(hit, win32con.GA_ROOT) != self.hwnd:
            self._step("pointer_rejected", x=x, y=y, reason="outside_owned_window")
            raise InteractionError(f"Client point {(x, y)} is outside owned window")
        return point

    @_physical_pixels()
    def click_client(self, x: int, y: int) -> None:
        point = self._pointer(x, y)
        win32api.SetCursorPos(point)
        win32api.mouse_event(win32con.MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0)
        win32api.mouse_event(win32con.MOUSEEVENTF_LEFTUP, 0, 0, 0, 0)
        time.sleep(0.2)
        self._step(
            "click_client", x=x, y=y, screen_x=point[0], screen_y=point[1]
        )

    @_physical_pixels()
    def hover_client(self, x: int, y: int) -> None:
        point = self._pointer(x, y)
        win32api.SetCursorPos(point)
        time.sleep(0.3)
        self._step(
            "hover_client", x=x, y=y, screen_x=point[0], screen_y=point[1]
        )

    def send_key(
        self, virtual_key: int, *, ctrl: bool = False,
        shift: bool = False, alt: bool = False
    ) -> None:
        self.focus()
        modifiers = ([win32con.VK_CONTROL] if ctrl else []) + (
            [win32con.VK_SHIFT] if shift else []
        ) + ([win32con.VK_MENU] if alt else [])
        for key in modifiers:
            win32api.keybd_event(key, 0, 0, 0)
        win32api.keybd_event(virtual_key, 0, 0, 0)
        win32api.keybd_event(virtual_key, 0, win32con.KEYEVENTF_KEYUP, 0)
        for key in reversed(modifiers):
            win32api.keybd_event(key, 0, win32con.KEYEVENTF_KEYUP, 0)
        time.sleep(0.15)
        self._step(
            "send_key", virtual_key=virtual_key, ctrl=ctrl,
            shift=shift, alt=alt,
        )

    def controls(self) -> list[DialogControl]:
        self._verify_owner()
        controls: list[DialogControl] = []

        def visit(hwnd: int, _: int) -> bool:
            if win32gui.IsWindow(hwnd):
                controls.append(
                    DialogControl(
                        hwnd,
                        win32gui.GetClassName(hwnd),
                        win32gui.GetWindowText(hwnd),
                    )
                )
            return True

        win32gui.EnumChildWindows(self.hwnd, visit, 0)
        self._step("enumerate_controls", count=len(controls))
        return controls

    def set_filename(self, filename: str, *, cancel: bool = False) -> None:
        self._verify_owner()
        controls = self.controls()
        buttons = [item for item in controls if item.class_name == "Button"]
        if cancel:
            button = next(
                (item for item in buttons if item.text in ("取消", "Cancel")),
                None,
            )
        else:
            edits = [item for item in controls if item.class_name == "Edit"]
            if not edits:
                raise ControlNotFoundError(f"Filename edit not found: {controls!r}")
            win32gui.SendMessage(edits[-1].hwnd, win32con.WM_SETTEXT, 0, filename)
            button = next(
                (
                    item
                    for item in buttons
                    if item.text.startswith(("打开", "保存", "另存为", "Open", "Save"))
                ),
                None,
            )
        if button is None:
            raise ControlNotFoundError(f"Dialog action button not found: {controls!r}")
        win32gui.SendMessage(button.hwnd, win32con.BM_CLICK, 0, 0)
        deadline = time.monotonic() + 8
        while win32gui.IsWindow(self.hwnd) and time.monotonic() < deadline:
            time.sleep(0.05)
        if win32gui.IsWindow(self.hwnd):
            raise TimeoutError("Native dialog did not close")
        self._step("set_filename", filename=filename, cancel=cancel)
