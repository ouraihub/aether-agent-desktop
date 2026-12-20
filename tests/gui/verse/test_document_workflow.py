"""Run the Verse document workflow with the shared session fixture."""

from pathlib import Path

from gui_testkit.testing.pytest_plugin import GuiSessionFactory
from open_edit_undo_save import run


def test_lvgl_open_edit_undo_redo_save(
    gui_session_factory: GuiSessionFactory, executable: Path, evidence: Path
) -> None:
    run(executable, "lvgl", evidence, gui_session_factory)
