"""Verify the LVGL image insertion modal with IME-independent ASCII input."""
from __future__ import annotations
import argparse
import logging
import tempfile
import time
from pathlib import Path
from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver
from modal_toolbar import save_and_check
from open_edit_undo_save import open_document
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="verse-image-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        source = root / "image.md"
        source.write_bytes(b"AltText")
        frontend = GenericFrontend(
            name="verse-lvgl",
            main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
        )
        with GuiSession(
            executable, frontend, evidence,
            logging.getLogger("verse.gui.image_dialog"),
            process_launcher=isolated_verse_launcher(profile),
        ) as session:
            window = session.window
            assert isinstance(window, Win32WindowDriver)
            window.resize_client(1009, 696)
            open_document(session, "lvgl", source)
            window.send_key(ord("A"), ctrl=True)
            # At the fixed 1009px client size the top toolbar image button is
            # the visible image icon immediately after the link button.
            window.click_client(885, 66)
            time.sleep(0.25)
            window.screenshot_client(evidence / "image-open.png")
            window.type_ascii("./image.png")
            window.send_key(0x09)
            window.type_ascii("AltText")
            window.click_client(694, 439)
            save_and_check(
                window, source, b"![AltText](./image.png)", "Image insert"
            )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
