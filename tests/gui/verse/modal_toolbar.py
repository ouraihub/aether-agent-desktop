"""Exercise the LVGL link and formula toolbar dialogs with real input."""

from __future__ import annotations

import argparse
import logging
import os
import subprocess
import sys
import tempfile
import time
from collections.abc import Sequence
from pathlib import Path

from PIL import Image, ImageChops

from gui_testkit import GenericFrontend, GuiSession, WindowSpec
from gui_testkit.errors import ScenarioAssertionError
from gui_testkit.win32_driver import Win32WindowDriver
from open_edit_undo_save import open_document

CLIENT_SIZE = (1009, 696)
# Physical client pixels, with the default 264-pixel sidebar visible.
TOOLBAR_Y = 66
LINK_X = 849
FORMULA_X = 989
CANCEL_X = 570
INSERT_X = 650
LINK_ACTION_Y = 437
FORMULA_ACTION_Y = 424
TAB = 0x09
HOME = 0x24
RIGHT = 0x27
# Blank paper well outside both dialog boxes: detects the modal scrim without
# reacting to the hovered toolbar icon, selection, or caret.
SCRIM_SAMPLE = (820, 180, 940, 220)
# Link and Formula use a 430-pixel box. The table picker is narrower and
# would dim this patch; do not send input to it if a neighboring click landed.
BOX_SAMPLE = (699, 253, 710, 264)
# Area containing the left half of both initial input fields.
FIELD_SAMPLE = (384, 290, 580, 325)


class IsolatedVerseLauncher:
    def __init__(self, profile: Path) -> None:
        self.profile = profile

    def start(self, command: Sequence[str], cwd: Path) -> subprocess.Popen[bytes]:
        return subprocess.Popen(
            command, cwd=cwd,
            env={**os.environ, "APPDATA": str(self.profile),
                 "LOCALAPPDATA": str(self.profile)},
        )


def type_ascii(window: Win32WindowDriver, text: str) -> None:
    # Real keys exercise focus. Clipboard paste would invoke a Verse command.
    punctuation = {":": (0xBA, True), "/": (0xBF, False),
                   ".": (0xBE, False), "+": (0xBB, True)}
    for char in text:
        key, shift = punctuation.get(char, (ord(char.upper()), char.isupper()))
        window.send_key(key, shift=shift)


def capture(window: Win32WindowDriver, path: Path) -> Image.Image:
    window.screenshot_client(path)
    with Image.open(path) as image:
        if image.size != CLIENT_SIZE:
            raise ScenarioAssertionError(
                f"{path.name}: expected client pixels {CLIENT_SIZE}, got {image.size}"
            )
        return image.convert("RGB")


def changed_pixels(before: Image.Image, after: Image.Image,
                   sample: tuple[int, int, int, int]) -> int:
    diff = ImageChops.difference(before.crop(sample), after.crop(sample))
    return sum(diff.convert("L").histogram()[8:])


def scrim_changed(before: Image.Image, after: Image.Image) -> bool:
    left, top, right, bottom = SCRIM_SAMPLE
    sample_pixels = (right - left) * (bottom - top)
    return changed_pixels(before, after, SCRIM_SAMPLE) > sample_pixels // 2


def open_modal(window: Win32WindowDriver, evidence: Path, name: str,
               toolbar_x: int) -> tuple[Image.Image, Image.Image]:
    baseline = capture(window, evidence / f"{name}-before.png")
    window.click_client(toolbar_x, TOOLBAR_Y)
    opened = capture(window, evidence / f"{name}-open.png")
    if not scrim_changed(baseline, opened):
        raise ScenarioAssertionError(
            f"{name}: no modal scrim after toolbar click at ({toolbar_x}, {TOOLBAR_Y})"
        )
    if changed_pixels(baseline, opened, BOX_SAMPLE) >= 60:
        raise ScenarioAssertionError(f"{name}: unexpected dialog box at toolbar click")
    return baseline, opened


def close_modal(window: Win32WindowDriver, evidence: Path, name: str,
                baseline: Image.Image, x: int, y: int) -> None:
    window.click_client(x, y)
    closed = capture(window, evidence / f"{name}-closed.png")
    if scrim_changed(baseline, closed):
        raise ScenarioAssertionError(f"{name}: modal remained open after ({x}, {y})")


def save_and_check(window: Win32WindowDriver, source: Path, expected: bytes,
                   operation: str) -> None:
    # Even an unchanged save must be published; matching old bytes alone is
    # not evidence that Ctrl+S reached the document after closing the dialog.
    before = source.stat()
    window.send_key(ord("S"), ctrl=True)
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        after = source.stat()
        if (after.st_ino, after.st_mtime_ns) != (before.st_ino, before.st_mtime_ns):
            actual = source.read_bytes()
            if actual != expected:
                raise ScenarioAssertionError(
                    f"{operation}: expected Markdown bytes {expected!r}, got {actual!r}"
                )
            # Let Verse consume its worker result before sending the next command.
            time.sleep(0.1)
            return
        time.sleep(0.05)
    raise ScenarioAssertionError(f"{operation}: Ctrl+S did not publish the file")


def check_history(window: Win32WindowDriver, source: Path, before: bytes,
                  after: bytes, operation: str) -> None:
    window.send_key(ord("Z"), ctrl=True)
    save_and_check(window, source, before, f"{operation} undo")
    window.send_key(ord("Y"), ctrl=True)
    save_and_check(window, source, after, f"{operation} redo")


def verify_cancel(window: Win32WindowDriver, source: Path, evidence: Path,
                  name: str, toolbar_x: int, button_y: int, text: str,
                  expected: bytes) -> None:
    step = f"{name}-cancel"
    window.send_key(ord("A"), ctrl=True)
    baseline, opened = open_modal(window, evidence, step, toolbar_x)
    type_ascii(window, text)
    edited = capture(window, evidence / f"{step}-edited.png")
    if changed_pixels(opened, edited, FIELD_SAMPLE) < 60:
        raise ScenarioAssertionError(f"{step}: no visible change in the modal field")
    close_modal(window, evidence, step, baseline, CANCEL_X, button_y)
    save_and_check(window, source, expected, step)


def exercise_link(window: Win32WindowDriver, source: Path, evidence: Path) -> None:
    original = b"LinkText"
    verify_cancel(window, source, evidence, "link", LINK_X, LINK_ACTION_Y,
                  "https://cancel.test", original)
    window.send_key(ord("A"), ctrl=True)
    baseline, _ = open_modal(window, evidence, "link-insert", LINK_X)
    type_ascii(window, "https://x.test")
    # Address is initially focused. Tab goes through the prefilled label to title.
    window.send_key(TAB)
    window.send_key(TAB)
    type_ascii(window, "LinkTitle")
    capture(window, evidence / "link-insert-edited.png")
    close_modal(window, evidence, "link-insert", baseline, INSERT_X, LINK_ACTION_Y)
    linked = b'[LinkText](https://x.test "LinkTitle")'
    save_and_check(window, source, linked, "Link insert")
    check_history(window, source, original, linked, "Link")


def exercise_formula(window: Win32WindowDriver, source: Path, evidence: Path) -> None:
    original = b"FormulaText"
    verify_cancel(window, source, evidence, "formula", FORMULA_X,
                  FORMULA_ACTION_Y, "cancel+x", original)
    window.send_key(ord("A"), ctrl=True)
    window.send_key(ord("M"), ctrl=True)
    inline = b"$FormulaText$"
    save_and_check(window, source, inline, "Ctrl+M inline formula")
    check_history(window, source, original, inline, "Inline formula")
    window.send_key(ord("Z"), ctrl=True)
    save_and_check(window, source, original, "Restore original for block formula")

    window.send_key(ord("A"), ctrl=True)
    insert_block(window, source, evidence, "formula-replace", b"$$\nx+y\n$$")
    window.send_key(ord("Z"), ctrl=True)
    save_and_check(window, source, original, "Restore original for mid-line insert")

    # Insert inside the line to verify that the block's fences are standalone.
    window.send_key(HOME)
    for _ in range(4):
        window.send_key(RIGHT)
    insert_block(window, source, evidence, "formula-insert",
                 b"Form\n$$\nx+y\n$$\nulaText")


def insert_block(window: Win32WindowDriver, source: Path, evidence: Path,
                 step: str, block: bytes) -> None:
    baseline, _ = open_modal(window, evidence, step, FORMULA_X)
    type_ascii(window, "x+y")
    capture(window, evidence / f"{step}-edited.png")
    close_modal(window, evidence, step, baseline, INSERT_X, FORMULA_ACTION_Y)
    save_and_check(window, source, block, step)
    check_history(window, source, b"FormulaText", block, step)


def run(executable: Path, evidence: Path, scenario: str = "all") -> None:
    identity = WindowSpec(class_name="LVGL.Window", title="Verse")
    frontend = GenericFrontend(name="verse-lvgl", main_window=identity)
    with tempfile.TemporaryDirectory(prefix="verse-toolbar-") as directory:
        root = Path(directory)
        profile = root / "profile"
        profile.mkdir()
        link = root / "link.md"
        link.write_bytes(b"LinkText")
        formula = root / "formula.md"
        formula.write_bytes(b"FormulaText")
        with GuiSession(
            executable, frontend, evidence,
            logging.getLogger("verse.gui.modal_toolbar"),
            process_launcher=IsolatedVerseLauncher(profile),
        ) as session:
            window = session.window
            assert isinstance(window, Win32WindowDriver)
            window.resize_client(*CLIENT_SIZE)
            if scenario in ("all", "link"):
                open_document(session, "lvgl", link)
                exercise_link(window, link, evidence)
            if scenario in ("all", "formula"):
                open_document(session, "lvgl", formula)
                exercise_formula(window, formula, evidence)
            if scenario == "all":
                capture(window, evidence / "formula-redone.png")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--scenario", choices=("all", "link", "formula"),
                        default="all")
    args = parser.parse_args(argv)
    run(args.exe, args.evidence, args.scenario)
    return 0


if __name__ == "__main__":
    sys.exit(main())
