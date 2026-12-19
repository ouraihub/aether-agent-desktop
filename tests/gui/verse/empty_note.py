"""Capture the empty Verse document with its placeholder caret."""
from __future__ import annotations
import argparse
import logging
import sys
from pathlib import Path
from gui_testkit import GenericFrontend, GuiSession, WindowSpec

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args(argv)
    args.evidence.mkdir(parents=True, exist_ok=True)
    identity = WindowSpec(class_name="LVGL.Window", title="Verse")
    adapter = GenericFrontend(name="verse-lvgl", main_window=identity)
    with GuiSession(args.exe, adapter, args.evidence,
                    logging.getLogger("verse.empty")) as session:
        assert session.window is not None
        session.window.resize_client(1009, 696)
        session.window.send_key(ord("N"), ctrl=True)
        session.capture("empty-note")
    return 0

if __name__ == "__main__":
    sys.exit(main())
