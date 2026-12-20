"""Verify the LVGL table picker and floating commands against saved Markdown."""

from __future__ import annotations

import argparse
import logging
import tempfile
from pathlib import Path

from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver
from modal_toolbar import capture, save_and_check, scrim_changed
from open_edit_undo_save import open_document
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path) -> None:
    frontend = GenericFrontend(
        name="verse-lvgl", main_window=WindowSpec(class_name="LVGL.Window", title="Verse")
    )
    with tempfile.TemporaryDirectory(prefix="verse-table-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        source = root / "table.md"
        original = b"Before\n"
        source.write_bytes(original)
        with GuiSession(
            executable, frontend, evidence, logging.getLogger("verse.gui.table"),
            process_launcher=isolated_verse_launcher(profile),
        ) as session:
            window = session.window
            assert isinstance(window, Win32WindowDriver)
            window.resize_client(1009, 696)
            open_document(session, "lvgl", source)
            window.send_key(ord("A"), ctrl=True)
            baseline = capture(window, evidence / "picker-before.png")
            window.click_client(919, 66)
            opened = capture(window, evidence / "picker-default.png")
            assert scrim_changed(baseline, opened), "Table button did not open picker"
            window.click_client(456, 284)
            window.send_key(0x1B)
            closed = capture(window, evidence / "picker-cancelled.png")
            assert not scrim_changed(baseline, closed), "Escape did not close picker"
            save_and_check(window, source, original, "Picker cancel")

            window.send_key(ord("A"), ctrl=True)
            window.click_client(919, 66)
            # 2 total rows × 4 columns in the 8 × 10 grid.
            window.click_client(456, 284)
            capture(window, evidence / "picker-2-by-4.png")
            window.click_client(647, 472)
            expected = b"Before\n\n|  |  |  |  |\n| --- | --- | --- | --- |\n|  |  |  |  |\n"
            save_and_check(window, source, expected, "Picker insert 2 by 4")
            window.send_key(ord("Z"), ctrl=True)
            save_and_check(window, source, original, "Picker undo")
            window.send_key(ord("Y"), ctrl=True)
            save_and_check(window, source, expected, "Picker redo")
            window.click_client(802, 22)
            capture(window, evidence / "table-rendered.png")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)


if __name__ == "__main__":
    main()
