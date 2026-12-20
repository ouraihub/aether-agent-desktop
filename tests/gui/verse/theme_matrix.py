"""Exercise every Verse UI theme through the real LVGL menu."""

from __future__ import annotations

import argparse
import json
import logging
import sys
import time
from pathlib import Path

from PIL import Image

from gui_testkit import GenericFrontend, GuiSession, WindowSpec
from gui_testkit.adapters.win32.driver import owned_windows

THEMES = (
    "宣纸", "素雪", "青岚", "丁香", "胭脂", "豆青", "素笺",
    "墨夜", "沧海", "雾松", "暮山", "松烟", "玄漆", "灯下",
)


def sample(path: Path) -> tuple[int, ...]:
    image = Image.open(path).convert("RGB")
    width, height = image.size
    points = ((width // 2, height // 2), (width - 20, height - 20),
              (20, height - 20))
    return tuple(channel for point in points for channel in image.getpixel(point))


def run(executable: Path, evidence: Path) -> None:
    identity = WindowSpec(class_name="LVGL.Window", title="Verse")
    frontend = GenericFrontend(name="verse-lvgl", main_window=identity)
    logger = logging.getLogger("verse.theme_matrix")
    with GuiSession(executable, frontend, evidence, logger) as session:
        assert session.window is not None
        session.window.resize_client(1009, 696)
        results: list[dict[str, object]] = []
        previous: tuple[int, ...] | None = None
        for index, name in enumerate(THEMES):
            session.window.click_client(23, 23)
            time.sleep(0.15)
            session.window.click_client(75, 197)
            time.sleep(0.15)
            session.window.click_client(250, 197 + index * 27)
            time.sleep(0.2)
            snapshot = session.window.screenshot(evidence / f"{index:02d}-{name}.png")
            pixel = sample(evidence / f"{index:02d}-{name}.png")
            dialogs = [
                (hwnd,)
                for hwnd in owned_windows(session.pid, visible_only=True)
                if hwnd != snapshot.hwnd
            ]
            results.append({
                "name": name,
                "window": snapshot.title,
                "client": snapshot.client_rect[2:],
                "pixel": pixel,
                "changed_from_previous": previous is None or pixel != previous,
                "unexpected_owned_windows": dialogs,
            })
            previous = pixel
            time.sleep(0.12)
        (evidence / "theme-matrix.json").write_text(
            json.dumps(results, ensure_ascii=False, indent=2), encoding="utf-8"
        )
        if any(item["unexpected_owned_windows"] for item in results):
            raise AssertionError("A theme click opened an unexpected owned window")
        if not all(item["changed_from_previous"] for item in results[1:]):
            raise AssertionError("A theme click did not change sampled theme pixels")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args(argv)
    args.evidence.mkdir(parents=True, exist_ok=True)
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    sys.exit(main())
