from __future__ import annotations

import argparse
import logging
import tempfile
import time
from pathlib import Path

from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver
from modal_toolbar import capture
from open_edit_undo_save import open_document
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path) -> None:
    frontend = GenericFrontend(
        name="verse-lvgl",
        main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
    )
    with tempfile.TemporaryDirectory(prefix="verse-task-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        source = root / "tasks.md"
        original = "- [ ] 早餐\n- [x] 午餐\n- [X] 晚餐\n"
        source.write_text(original, encoding="utf-8")
        with GuiSession(
            executable,
            frontend,
            evidence,
            logging.getLogger("verse.gui.task"),
            process_launcher=isolated_verse_launcher(profile),
        ) as session:
            window = session.window
            assert isinstance(window, Win32WindowDriver)
            window.resize_client(1009, 696)
            open_document(session, "lvgl", source)
            time.sleep(0.8)
            capture(window, evidence / "source-before-toggle.png")
            window.click_client(800, 22)
            time.sleep(0.8)
            capture(window, evidence / "rendered.png")
            window.click_client(296, 152)
            time.sleep(0.8)
            capture(window, evidence / "after-click.png")
            window.send_key(ord("S"), ctrl=True)
            time.sleep(0.8)
            changed = source.read_text(encoding="utf-8")
            assert changed == "- [x] 早餐\n- [x] 午餐\n- [X] 晚餐\n", changed
            capture(window, evidence / "checked.png")
            window.send_key(ord("Z"), ctrl=True)
            time.sleep(0.8)
            window.send_key(ord("S"), ctrl=True)
            time.sleep(0.8)
            undone = source.read_text(encoding="utf-8")
            assert undone == original, undone
            capture(window, evidence / "undo.png")
            window.send_key(ord("Y"), ctrl=True)
            time.sleep(0.8)
            window.send_key(ord("S"), ctrl=True)
            time.sleep(0.8)
            assert source.read_text(encoding="utf-8") == changed
            capture(window, evidence / "redo.png")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)


if __name__ == "__main__":
    main()
