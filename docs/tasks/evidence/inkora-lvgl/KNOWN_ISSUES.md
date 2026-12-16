# Verse LVGL 复刻验证 — 已知问题与交接记录

日期: 2026-12-16
状态: 暂停开发，记录问题供后续模型接手

## 当前成果

Verse 是独立的 LVGL 9.6.0 + ISO C17 Windows 应用，对标 Inkora 记录应用。
当前可运行，展示侧栏、标签栏、主题切换（浅色/深色）和《雨后手记》Markdown 只读排版。

构建命令：
```bat
cmake -S . -B build\verse-release -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Release -DAETHER_BUILD_VERSE_LVGL=ON
cmake --build build\verse-release --target aether_verse_lvgl -j 6
```

可执行文件: `build/verse-release/apps/desktop/lvgl/aether_verse_lvgl.exe`

## 核心问题: 中文乱码（方框/豆腐块）

### 根因

LVGL 不使用系统字体。所有字形必须在编译期由 `lv_font_conv` 工具从 OTF/TTF
提取为 C 位图数组，打包进二进制。当前字体文件 `verse_font.cdata` 是子集字体，
只包含手工枚举的约 200 个汉字 + ASCII 0x20-0x7F。

**任何不在这个枚举列表中的汉字都会显示为方框（□ / 豆腐块）。**

### 表现

1. 《雨后手记》正文中绝大部分汉字已覆盖，但如果修改文档内容或打开其他中文文档，
   未枚举的字立即变成方框。
2. 工具栏原先使用 Unicode 符号（☰ ▤ ⌕）不在字体内，已改为 ASCII 字母 M/D/S。
3. 标签栏关闭按钮原先用 × (U+00D7)，已改为 ASCII x。

### 已尝试的方案

| 方案 | 结果 |
|------|------|
| `LV_FONT_SOURCE_HAN_SANS_SC_16_CJK` LVGL 内置 CJK 字体 | LVGL 9.6.0 实际只包含声明，`lv_font_source_han_sans_sc_16_cjk` 符号在库中不存在，链接报错 |
| `lv_font_conv` 子集生成 | 可工作，但只能覆盖枚举的字符，不是通用中文方案 |
| FreeType / TinyTTF 运行时字体 | `lv_conf.h` 中 `LV_USE_FREETYPE 0` / `LV_USE_TINY_TTF 0`，启用需要引入 FreeType 库或 stb_truetype，尚未验证 |

### 推荐后续方案

1. **启用 TinyTTF (LV_USE_TINY_TTF 1)**：LVGL 内置 stb_truetype，不需要外部依赖。
   在运行时加载完整的思源黑体 OTF，按需光栅化字形。这是解决通用中文的最短路径。
   需要验证: 渲染质量、首次加载性能、内存占用。
2. **启用 FreeType (LV_USE_FREETYPE 1)**：渲染质量更好，但需要编译 FreeType 库。
3. **扩大子集范围**：用 `lv_font_conv --range 0x4E00-0x9FFF` 覆盖 CJK 统一汉字
   基本区（约 20,000 字），但编译后字体数组约 5-10 MB，启动内存显著增加。

## 其他已知问题

### Markdown 渲染限制

- 仅支持 `#` / `##` 标题、`>` 引用、`- ` 列表、`` ``` `` 代码围栏、`|` 表格行
- 行内 `**粗体**`、`` `代码` ``、`~~删除线~~` 仅剥离标记符号显示纯文本，无样式区分
- 不支持有序列表、嵌套列表、图片、链接、水平线
- 表格仅着色显示，不解析为真实表格控件

### 编辑功能

- 当前为只读排版展示，无文本编辑、光标、选择、IME 输入
- LVGL 的 `lv_textarea` 存在但未集成；Windows IME 合成事件是否正确传递未验证
- 保存、撤销、文件监听均未实现

### 主题

- 浅色/深色切换可工作（整窗重建）
- 14 套 Inkora 主题数据在 `docs/inkora-reference/themes.json`，尚未接入
- 代码主题（15 套 + 明暗组合）未实现

### 截图采集

- `build/capture-window.ps1` 通过 SetForegroundWindow + SetWindowPos TOPMOST 采集
- 如果其他窗口抢焦点可能采集到覆盖画面，需手动验证

## 文件清单

| 文件 | 行数 | 职责 |
|------|------|------|
| `apps/desktop/lvgl/verse.c` | ~280 | 窗口、布局、侧栏、标签、主题、事件循环 |
| `apps/desktop/lvgl/markdown.c` | ~100 | Markdown 逐行解析与 LVGL 标签渲染 |
| `apps/desktop/lvgl/markdown.h` | ~23 | VerseTheme 结构与渲染接口 |
| `apps/desktop/lvgl/verse_font.cdata` | ~2650 | lv_font_conv 生成的子集位图字体 |
| `apps/desktop/lvgl/CMakeLists.txt` | ~40 | Verse 构建目标定义 |
| `apps/desktop/lvgl/frontend.c` | ~337 | 原有模型服务预览（未修改） |

## 交接要点

1. 中文乱码是字体子集覆盖不足，不是编码或 UTF-8 问题。源码全部 `/utf-8` 编译。
2. 解决通用中文显示的最短路径是启用 TinyTTF + 运行时加载完整字体文件。
3. `verse_font.cdata` 是生成文件，重新生成命令见文件头注释中的 `Opts:` 行。
4. Verse 构建开关是 `AETHER_BUILD_VERSE_LVGL=ON`，不影响默认 `aether_desktop`。
5. 原有 `aether_frontend_lvgl` 目标和 `frontend.c` 未被修改，开关是 `AETHER_BUILD_LVGL_FRONTEND`。
