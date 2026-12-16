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
`dist\aether_inkora_lvgl.exe` and `dist\aether-lvgl-x64.zip`. Neither needs a
checkout or the reference EXE. The sample and palettes are derived at build
time. System fonts are mapped locally, not redistributed.

- Open the sample from the welcome page. `</>` switches between source and
  reading; `[|]` toggles source plus preview. The source pane edits plain
  Markdown, not the rendered blocks. New notes and meeting minutes use the
  same editor. Click the top-left menu for files and code themes; the right
  ellipsis selects a UI theme.
- Ctrl+N/O/S, Ctrl+Shift+S, Ctrl+W, Ctrl+Tab, Ctrl+Z/Y, Ctrl+A/C/X/V and
  Ctrl+B in source mode. Save As requires a new file name. An external
  change after opening blocks normal save. Close prompts before discard.
- Six tabs, 32 snapshots per tab, UTF-8 Markdown smaller than 16 KiB,
  optional BOM and uniform LF or CRLF. The folder pane lists up to 64
  Markdown files at one level. Use test copies: no recovery after a crash.

`verse_documents` owns the private in-memory document and history; it has
no LVGL dependency. `verse_storage` handles local Windows files. The window
adapter serializes file requests, handing a copied snapshot to a worker;
completion updates the baseline only for the bytes actually published.
This experiment is not the Aether business Backend. It has no Runtime,
credential, WebView or database dependency. See the [validation manual](../../../docs/Inkora-LVGL复刻与记录框架实施手册.md).
