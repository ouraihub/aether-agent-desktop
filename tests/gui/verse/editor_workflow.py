"""Reusable real-window actions for reference and Verse editor scenarios."""

from __future__ import annotations

import time
from pathlib import Path

from PIL import ImageGrab

import win32api
import win32clipboard
import win32con
import win32gui
from pycore.gui import GuiSession
from pycore.gui.adapters.win32.driver import Win32WindowDriver, _physical_pixels


class EditorWorkflow:
    """Compose product-neutral editor actions over one owned GUI session."""

    def __init__(self, session: GuiSession, evidence: Path) -> None:
        if not isinstance(session.window, Win32WindowDriver):
            raise TypeError("EditorWorkflow requires a Win32 window driver")
        self.session = session
        self.window = session.window
        self.evidence = evidence

    def settle(self, seconds: float = 0.3) -> None:
        time.sleep(seconds)

    def capture(self, name: str) -> None:
        snapshot = self.window.snapshot()
        self.session.logger.info(
            "workflow_geometry",
            extra={
                "event": "workflow_geometry",
                "pid": snapshot.pid,
                "hwnd": snapshot.hwnd,
                "step": name,
                "details": {
                    "width": snapshot.client_rect[2],
                    "height": snapshot.client_rect[3],
                    "dpi": snapshot.dpi,
                },
            },
        )
        self.session.capture(name)

    def capture_popup(self, name: str) -> None:
        """Capture the active desktop without refocusing a transient popup."""
        with _physical_pixels():
            snapshot = self.window.snapshot()
            left, top = win32gui.ClientToScreen(self.window.hwnd, (0, 0))
            width, height = snapshot.client_rect[2:]
            path = self.evidence / f"{name}.png"
            path.parent.mkdir(parents=True, exist_ok=True)
            ImageGrab.grab(
                (left, top, left + width, top + height),
                all_screens=True,
            ).save(path)

    def click_popup(self, x: int, y: int) -> None:
        """Click a WebView popup without refocusing its owner first."""
        self.window.geometry().require_inside(x, y)
        with _physical_pixels():
            point = self.window._pointer(x, y)
            win32api.SetCursorPos(point)
            win32api.mouse_event(
                win32con.MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0
            )
            time.sleep(0.04)
            win32api.mouse_event(
                win32con.MOUSEEVENTF_LEFTUP, 0, 0, 0, 0
            )

    def new_document(self, *, capture: str | None = None) -> None:
        self.window.send_key(ord("N"), ctrl=True)
        self.settle(1.0)
        if capture:
            self.capture(capture)

    def click_code_block(self, *, capture: str | None = None) -> None:
        """Trigger the product code-block command and capture its result."""
        self.window.send_key(ord("C"), ctrl=True, alt=True)
        self.settle(0.8)
        if capture:
            self.capture(capture)

    def type_text(self, text: str, *, capture: str | None = None) -> None:
        self.window.type_text(text)
        self.settle(0.8)
        if capture:
            self.capture(capture)

    def select_all(self) -> None:
        self.window.send_key(ord("A"), ctrl=True)
        self.settle(0.2)

    def copy_selection(self) -> str:
        """Copy the focused editor selection and return Unicode clipboard text."""
        self.window.send_key(ord("C"), ctrl=True)
        self.settle(0.2)
        win32clipboard.OpenClipboard()
        try:
            try:
                value = win32clipboard.GetClipboardData(win32con.CF_UNICODETEXT)
            except win32clipboard.error:
                return ""
        finally:
            win32clipboard.CloseClipboard()
        return value.rstrip("\x00")

    def assert_selection_text(self, expected: str, step: str) -> None:
        actual = self.copy_selection()
        if actual != expected:
            raise AssertionError(
                f"{step}: expected clipboard text {expected!r}, got {actual!r}"
            )

    def shortcut(
        self, key: str, *, shift: bool = False, capture: str | None = None
    ) -> None:
        self.window.send_key(ord(key.upper()), ctrl=True, shift=shift)
        self.settle(0.8)
        if capture:
            self.capture(capture)

    def toggle_source(self, x: int, y: int, *, capture: str | None = None) -> None:
        self.window.geometry().require_inside(x, y)
        self.window.click_client(x, y)
        self.settle(0.8)
        if capture:
            self.capture(capture)

    def drag_select(
        self,
        start: tuple[int, int],
        finish: tuple[int, int],
        *,
        capture: str | None = None,
    ) -> None:
        with _physical_pixels():
            start_point = self.window._pointer(*start)
            finish_point = self.window._pointer(*finish)
            win32api.SetCursorPos(start_point)
            win32api.mouse_event(win32con.MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0)
            time.sleep(0.06)
            win32api.SetCursorPos(finish_point)
            time.sleep(0.08)
            win32api.mouse_event(win32con.MOUSEEVENTF_LEFTUP, 0, 0, 0, 0)
        self.settle(0.2)
        if capture:
            self.capture(capture)
