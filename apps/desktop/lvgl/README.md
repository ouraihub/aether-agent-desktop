# Verse — Inkora LVGL record experiment

From the repository root in cmd.exe:

```bat
call scripts\msvc-env.bat
cmake -S . -B build\inkora-lvgl -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug -DAETHER_BUILD_INKORA_LVGL=ON
cmake --build build\inkora-lvgl --target aether_inkora_lvgl verse_test verse_palettes -j 6
ctest --test-dir build\inkora-lvgl -R verse_ --output-on-failure
build\inkora-lvgl\apps\desktop\lvgl\aether_inkora_lvgl.exe --sample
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
  same editor. Click the top-left menu for files and code themes; the right
  ellipsis selects a UI theme.
- Ctrl+N/O/S, Ctrl+Shift+S, Ctrl+W, Ctrl+Tab, Ctrl+Z/Y, Ctrl+A/C/X/V and
  Ctrl+B in source mode. Save As requires a new file name. An external
  change after opening blocks normal save. Close prompts before discard.
- Six tabs, 32 snapshots per tab, UTF-8 Markdown smaller than 16 KiB,
  optional BOM and uniform LF or CRLF. The folder pane lists up to 64
  Markdown files at one level. Unsaved edits are periodically checkpointed
  (~1.5 s) as plaintext in `%LOCALAPPDATA%\Aether\Inkora\recovery`. On restart
  they open as unbound drafts, never over the original. Save to a new file
  or explicitly discard to remove the copy. Edits since the last completed
  checkpoint can be lost. The six-tab limit also applies to recovery.

`verse_documents` owns the private in-memory document and history; it has
no LVGL dependency. `verse_storage` handles local Windows files. The window
adapter serializes file requests, handing a copied snapshot to a worker;
completion updates the baseline only for the bytes actually published.
This experiment is not the Aether business Backend. It has no Runtime,
credential, WebView or database dependency. See the [validation manual](../../../docs/Inkora-LVGL复刻与记录框架实施手册.md).
