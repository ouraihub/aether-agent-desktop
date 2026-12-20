"""Verify the visible LVGL selection formatting toolbar."""
from __future__ import annotations
import argparse
import logging
import tempfile
import time
from pathlib import Path
import win32api
import win32con
from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver, _physical_pixels
from modal_toolbar import save_and_check
from open_edit_undo_save import open_document
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="verse-selection-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        source = root / "selection.md"
        source.write_bytes("测试".encode())
        frontend = GenericFrontend(
            name="verse-lvgl",
            main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
        )
        with GuiSession(
            executable, frontend, evidence,
            logging.getLogger("verse.gui.selection_toolbar"),
            process_launcher=isolated_verse_launcher(profile),
        ) as session:
            window = session.window
            assert isinstance(window, Win32WindowDriver)
            window.resize_client(1009, 696)
            open_document(session, "lvgl", source)
            window.screenshot_client(evidence / "before.png")
            with _physical_pixels():
                start = window._pointer(289, 122)
                finish = window._pointer(325, 122)
                win32api.SetCursorPos(start)
                win32api.mouse_event(win32con.MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0)
                time.sleep(0.06)
                win32api.SetCursorPos(finish)
                time.sleep(0.08)
                win32api.mouse_event(win32con.MOUSEEVENTF_LEFTUP, 0, 0, 0, 0)
            time.sleep(0.2)
            window.screenshot_client(evidence / "toolbar.png")
            # The fixed fixture places the bar at x=222 and y=71. Its third
            # control is underline; this is a product coordinate, not a
            # native child-window selector because LVGL owns the pixels.
            window.click_client(306, 90)
            save_and_check(window, source, "<u>测试</u>".encode(), "Underline")
            window.send_key(ord("Z"), ctrl=True)
            save_and_check(window, source, "测试".encode(), "Underline undo")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
