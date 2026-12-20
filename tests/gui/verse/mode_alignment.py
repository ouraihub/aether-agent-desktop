"""Verify paper and source modes keep the same document text baseline."""

from __future__ import annotations

import argparse
import logging
import tempfile
import time
from pathlib import Path

from PIL import Image
from pycore.gui import GenericFrontend, GuiSession, ScenarioAssertionError, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver

from open_edit_undo_save import open_document
from verse_profile import isolated_verse_launcher


TOGGLE_SOURCE = (800, 22)
CONTENT_BOX = (264, 90, 760, 180)


def ink_bbox(image: Image.Image) -> tuple[int, int, int, int]:
    left, top, right, bottom = CONTENT_BOX
    pixels = image.convert("RGB")
    points = []
    for y in range(top, bottom):
        for x in range(left, right):
            red, green, blue = pixels.getpixel((x, y))
            if red < 100 and green < 100 and blue < 100:
                points.append((x, y))
    if not points:
        raise ScenarioAssertionError("document text was not visible")
    xs = [point[0] for point in points]
    ys = [point[1] for point in points]
    return min(xs), min(ys), max(xs), max(ys)


def run(executable: Path, evidence: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="verse-mode-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        source = root / "mode.md"
        source.write_text("测试 mode", encoding="utf-8")
        frontend = GenericFrontend(
            "verse-lvgl", WindowSpec(class_name="LVGL.Window", title="Verse")
        )
        with GuiSession(
            executable,
            frontend,
            evidence,
            logging.getLogger("verse.gui.mode_alignment"),
            process_launcher=isolated_verse_launcher(profile),
        ) as session:
            window = session.window
            assert isinstance(window, Win32WindowDriver)
            window.resize_client(1009, 696)
            open_document(session, "lvgl", source)
            time.sleep(0.3)
            paper_path = evidence / "paper.png"
            window.screenshot_client(paper_path)
            with Image.open(paper_path) as image:
                paper = ink_bbox(image)

            window.click_client(*TOGGLE_SOURCE)
            time.sleep(0.3)
            source_path = evidence / "source.png"
            window.screenshot_client(source_path)
            with Image.open(source_path) as image:
                source_box = ink_bbox(image)

            if abs(paper[0] - source_box[0]) > 4:
                raise ScenarioAssertionError(
                    f"mode text start moved horizontally: paper={paper!r}, "
                    f"source={source_box!r}"
                )

            window.click_client(*TOGGLE_SOURCE)
            time.sleep(0.3)
            window.screenshot_client(evidence / "paper-restored.png")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=True)
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
