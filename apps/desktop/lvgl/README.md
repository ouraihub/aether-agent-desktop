# Verse — Independent Markdown desktop app

Windows LVGL preview. See the [Verse roadmap](../../../docs/design/DESKTOP_APP_REUSE_ROADMAP.md#verse-roadmap) for product, release and component milestones.

From the repository root in cmd.exe:

```bat
call scripts\msvc-env.bat
cmake -S . -B build\verse-lvgl -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug ^
  -DAETHER_BUILD_FRAMEWORK=ON -DAETHER_BUILD_VERSE=ON -DVERSE_BUILD_LVGL=ON
cmake --build build\verse-lvgl --target verse_lvgl verse_test verse_palettes -j 6
ctest --test-dir build\verse-lvgl -R verse_ --output-on-failure
build\verse-lvgl\apps\desktop\lvgl\verse_lvgl.exe --sample
```

Omit `--sample` for the welcome page. `scripts\package-exe.bat` produces
`dist\verse.exe` and `dist\aether-lvgl-x64.zip` (the ZIP contains `verse.exe`).
Neither needs a checkout or the reference EXE. The sample and palettes are
built locally. System fonts are mapped locally, not redistributed.

- Open the sample from the welcome page. `</>` switches between source and
  paper; `[|]` toggles source plus preview. Click a heading or paragraph on
  the paper to type. Drag or Shift+arrow across paragraphs to replace text;
  Ctrl+Z restores the previous text and selection. Use source mode for table
  cells and raw delimiters. New notes and meeting minutes use the
  same editor. The top-left menu opens categories; hover or click a category
  to open its submenu. The right ellipsis opens the theme picker directly.
  Paragraph actions format the line containing the caret.
- Inline formatting applies to a single-line selection in paper or source
  mode. Bold, italic, underline, strike and highlight can be combined; removing
  one keeps the others. Inline code preserves literal text rather than parsing
  its contents as formatting.
- Ctrl+N/O/S, Ctrl+Shift+S, Ctrl+W, Ctrl+Tab, Ctrl+Z/Y, Ctrl+A/C/X/V and
  Ctrl+B in source mode. Save As requires a new file name. An external
  change after opening blocks normal save. Close prompts before discard.
- File → Quick Open (`Ctrl+Shift+O`) filters the selected folder and recently
  used Markdown files. The Recent menu holds up to eight paths for this run.
  Clear Recent Files empties that list without closing tabs, touching files, or
  clearing the separately tracked last closed tab. `Ctrl+Shift+T` reopens that
  saved tab from disk, not a discarded draft. Both records are session-only.
  In a compact window, scroll the File menu to reach the last group.
  For the current Windows menu alignment evidence and remaining UI checks,
  see the [execution record](../../../docs/tasks/EXECUTION_LOG.md#2026-12-20--ui-01-l--verse-文件菜单对齐).
  Save All saves modified and untitled tabs in order; cancellation, a conflict
  or a failed write stops the batch without rolling back earlier saves.
- Rename stays in the same folder, does not overwrite another file, and keeps
  unsaved edits and undo history, but only after the disk file still matches
  the editor's saved baseline. File Explorer selection, path copying and
  document properties are available where applicable. New window, persistent
  version history, encoding selection, import, export, print and preferences
  are visibly unavailable in this preview. Verse is separate from the formal
  NAppGUI desktop frontend.
- Six tabs, 32 snapshots per tab, UTF-8 Markdown smaller than 16 KiB,
  optional BOM and uniform LF or CRLF. The folder pane lists up to 64
  Markdown files at one level. Unsaved edits are periodically checkpointed
  (~1.5 s) as plaintext in `%LOCALAPPDATA%\Aether\Verse\recovery`. On restart
  they open as unbound drafts, never over the original. Save to a new file
  or explicitly discard to remove the copy. Edits since the last completed
  checkpoint can be lost. The six-tab limit also applies to recovery.

`aether_markdown_document` owns in-memory document history without a
UI-framework dependency. `aether_markdown_storage` handles local Windows files.
The LVGL and NAppGUI frontends link these shared targets and own their own
window, controls, input, layout and rendering state.
adapter serializes file requests, handing a copied snapshot to a worker;
completion updates the baseline only for the bytes actually published.
This experiment is not the Aether business Backend. It has no Runtime,
credential, WebView or database dependency. See the Verse frontend validation
manual in the project documentation.
