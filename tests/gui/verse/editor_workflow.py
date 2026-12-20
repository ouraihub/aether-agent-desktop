"""Reusable real-window actions for reference and Verse editor scenarios."""

from __future__ import annotations

import time
from pathlib import Path

import win32api
import win32con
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

    def new_document(self, *, capture: str | None = None) -> None:
        self.window.send_key(ord("N"), ctrl=True)
        self.settle(1.0)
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
