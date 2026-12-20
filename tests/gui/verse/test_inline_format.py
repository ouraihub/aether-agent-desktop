"""Verify additive inline styles and targeted removal in a real Verse window."""

from __future__ import annotations

from pathlib import Path

from pycore.gui import GenericFrontend, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from modal_toolbar import capture, save_and_check
from open_edit_undo_save import open_document
from verse_profile import isolated_verse_launcher


SOURCE_TOGGLE = (800, 22)
PAPER_TEXT_BOX = (264, 90, 760, 180)


def test_inline_format(
    gui_session_factory: GuiSessionFactory, executable: Path, evidence: Path,
    tmp_path: Path,
) -> None:
    profile = tmp_path / "profile"
    profile.mkdir()
    note = tmp_path / "inline.md"
    def markdown(text: str) -> bytes:
        return text.encode("utf-8")

    note.write_bytes(markdown("中文 Format me"))
    frontend = GenericFrontend("verse-lvgl", WindowSpec("LVGL.Window", "Verse"))
    with gui_session_factory(
        executable, frontend, evidence_dir=evidence, client_size=(1009, 696),
        process_launcher=isolated_verse_launcher(profile),
    ) as session:
        window = session.window
        assert isinstance(window, Win32WindowDriver)
        open_document(session, "lvgl", note)
        window.click_client(*SOURCE_TOGGLE)
        window.send_key(ord("A"), ctrl=True)
        window.send_key(ord("B"), ctrl=True)
        save_and_check(window, note, markdown("**中文 Format me**"), "Add bold in paper")
        bold = capture(window, evidence / "paper-bold.png")
        window.send_key(ord("I"), ctrl=True)
        combined = markdown("***中文 Format me***")
        save_and_check(window, note, combined, "Add italic to bold in paper")
        italic = capture(window, evidence / "paper-combined.png")
        # Compare only the first Chinese glyph's ink, not the selection or toolbar.
        masks = [
            image.crop(PAPER_TEXT_BOX).convert("L").point(lambda p: p < 100, "1")
            for image in (bold, italic)
        ]
        assert all(mask.getbbox() for mask in masks), "paper text was not drawn"
        assert masks[0].tobytes() != masks[1].tobytes(), "italic paint did not change"
        window.send_key(ord("B"), ctrl=True)
        italic_only = markdown("*中文 Format me*")
        save_and_check(window, note, italic_only, "Remove bold only")
        window.send_key(ord("Z"), ctrl=True)
        save_and_check(window, note, combined, "Undo format removal")
        window.send_key(ord("Y"), ctrl=True)
        save_and_check(window, note, italic_only, "Redo format removal")
        window.click_client(*SOURCE_TOGGLE)
        window.send_key(ord("U"), ctrl=True)
        save_and_check(window, note, markdown("*<u>中文 Format me</u>*"),
                       "Add underline to the carried source selection")
