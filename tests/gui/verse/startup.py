"""Verse-specific startup gates used by every real-window scenario."""

from __future__ import annotations

import time
from pathlib import Path

from pycore.gui import GuiSession
from pycore.gui.adapters.win32.driver import Win32WindowDriver, owned_windows
from pycore.gui.adapters.win32.platform import win32gui

from verse_profile import isolated_verse_launcher


RECOVERY_WARNING = "部分恢复副本无法读取"


def dismiss_startup_warnings(session: GuiSession, *, timeout: float = 3.0) -> None:
    """Acknowledge only recovery warnings owned by this Verse PID."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        handled = False
        for hwnd in owned_windows(session.pid, visible_only=True):
            if win32gui.GetClassName(hwnd) != "#32770":
                continue
            dialog = Win32WindowDriver(session.pid, hwnd, session.logger)
            controls = dialog.controls()
            texts = [control.text for control in controls]
            if not any(RECOVERY_WARNING in text for text in texts):
                continue
            dialog.click_control("确定", class_name="Button")
            session.refresh_main_window()
            handled = True
            break
        if not handled:
            return
        time.sleep(0.1)
