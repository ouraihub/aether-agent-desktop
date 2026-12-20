"""Verify the visible LVGL selection formatting toolbar."""
from __future__ import annotations
import argparse
import logging
import tempfile
import time
from pathlib import Path
from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory
from pycore.gui.adapters.win32.driver import Win32WindowDriver
from editor_workflow import EditorWorkflow
from modal_toolbar import save_and_check
from open_edit_undo_save import open_document
from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="verse-selection-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        source = root / "selection.md"
        source.write_bytes(b"")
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
            dismiss_startup_warnings(session)
            time.sleep(0.2)
            session.capture("startup-stable")
            window.resize_client(1009, 696)
            open_document(session, "lvgl", source)
            workflow = EditorWorkflow(session, evidence)
            workflow.type_text("测试")
            workflow.capture("typed")
            workflow.drag_select((289, 122), (325, 122), capture="toolbar")
            # The fixed fixture places the bar at x=222 and y=71. Its third
            # control is underline; this is a product coordinate, not a
            # native child-window selector because LVGL owns the pixels.
            workflow.window.click_client(242, 90)
            save_and_check(window, source, "**测试**".encode(), "Bold")
            workflow.capture("after-bold")
            workflow.settle(0.8)
            # Formatting keeps the selected body range in the new revision;
            # apply highlight to that same range without a second coordinate
            # guess after the paper has been rebuilt.
            # Use the product shortcut for the semantic command. Mouse
            # coordinates remain reserved for the paper drag selection.
            workflow.shortcut("H", shift=True)
            save_and_check(window, source, "**==测试==**".encode(), "Highlight")
            window.send_key(ord("Z"), ctrl=True)
            save_and_check(window, source, "**测试**".encode(), "Highlight undo")
            window.send_key(ord("Z"), ctrl=True)
            save_and_check(window, source, "测试".encode(), "Bold undo")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
