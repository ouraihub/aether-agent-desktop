# Verse GUI workflows

Product-owned black-box scenarios for the LVGL and NAppGUI Verse frontends.
The shared Windows mechanics are provided by `pycore.gui`; this directory owns
only Verse selectors, actions and filesystem assertions.

## Locked pytest regression (LVGL)

From the Aether repository root, after building `verse-lvgl.exe`, run
these commands on an unlocked Windows desktop with `uv`:

```powershell
cd tests/gui/verse
uv sync --locked
uv run --locked pytest -c pyproject.toml -q test_document_workflow.py --verse-exe=../../../build/table-ops/apps/desktop/lvgl/verse-lvgl.exe --evidence-dir=../../../build/gui-consumers/verse
```

Use the path to your build if it differs. The lockfile installs the same
`pycore[gui]` Git revision as Zig Ink. The fixture owns process
startup, window verification, baseline evidence and cleanup; the test uses
a temporary profile and asserts the saved Markdown bytes.

## Reference-first replication workflow

Every UI parity slice starts with the shipped reference executable. Run the
same scenario against the reference and Verse; do not infer behavior from a
static screenshot or implement from memory.

```powershell
cd tests/gui/verse
uv run --locked python reference_edit.py \
  --exe ../../../dist/inkora.exe \
  --evidence ../../../build/reference-baseline
uv run --locked python mode_alignment.py \
  --exe ../../../build/table-ops/apps/desktop/lvgl/verse-lvgl.exe \
  --evidence ../../../build/verse-baseline
```

`reference.py` owns the standard reference session: `GuiSession` starts only
the requested EXE, matches the main window by PID and title, maximizes it,
records `run.jsonl` and screenshots, and closes only that owned PID. The
shared pycore Win32 driver records client width, height and DPI, re-resolves a
stale HWND by PID plus `WindowSpec`, and never cleans an unowned process. The
reference scenario uses New Document as its first business action, then
records typed, selected and formatted states. Opening an existing file is a
separate scenario because the reference native file dialog has different
control behavior.

For each state record the exact input, command, window client geometry and
screenshot path. Verse scenarios first clear their temporary recovery profile
and dismiss the owned startup warning about unreadable recovery copies. A
modal transition may recreate the main HWND; the startup gate refreshes the
main window before continuing. Coordinates are client-pixel coordinates tied
to the recorded DPI and client size; reusable actions live in
`editor_workflow.py`, while product-specific points stay in the Verse test. Then repeat the same user actions in Verse and compare the
visible result and persisted Markdown bytes. A passing build or a matching
static image is not a parity result.

## Product scenarios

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

`test_inline_format.py` checks stacked styles in paper mode, including the
painted Chinese italic glyph, exact saved Markdown, undo/redo, and carrying
that selection into source mode. `selection_toolbar.py` also checks that newly
entered paper text can be selected and formatted with bold and highlight. Run
these with the same executable and evidence options above.
