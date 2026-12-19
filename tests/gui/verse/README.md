# Verse GUI workflows

Product-owned black-box scenarios for the LVGL and NAppGUI Verse frontends.
The shared Windows mechanics stay in `tools/windows_gui`; this directory owns
only Verse selectors, actions and filesystem assertions.

The common document workflow is:

1. Start a frontend with an isolated temporary Markdown file.
2. Open the file through the frontend's native file dialog.
3. Edit the document with deterministic real input.
4. Undo and redo edits where applicable.
5. Save and assert the exact file bytes.
6. Capture evidence and clean only the owned process.

`modal_toolbar.py` exercises the LVGL link and formula dialogs from their
visible toolbar buttons. It checks each dialog opens and cancels after input,
then commits Markdown and verifies persisted bytes plus undo/redo behavior.
Use `--scenario link` or `--scenario formula` to rerun only one isolated
workflow; the default `all` keeps the complete regression path.
