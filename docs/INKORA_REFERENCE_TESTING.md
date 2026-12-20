# Inkora 实窗功能盘点与复刻操作手册

## 目标

本目录的场景通过 `pycore.gui.GuiSession` 实际启动仓库中的
`dist/inkora.exe`，逐项观察目标产品的状态和交互。脚本按功能拆分，
不会把所有操作混成一个长场景。每个模块使用独立证据目录，包含
`run.jsonl`、窗口截图及截图 sidecar。

这个测试项目属于 Aether/Verse 的产品测试层。pycore 只提供进程生命周期、
PID 窗口匹配、客户区点击、DPI 几何、输入、截图和清理。Inkora 菜单语义、
Markdown 动作和逐项验收留在本目录。zig-ink 可以复用 pycore 公共能力、
场景步骤模式和本文中的可观察行为矩阵；不得依赖本项目私有模块或坐标。

## 环境与运行

要求 Windows 交互桌面、Python 3.13、`uv`、仓库内 `dist/inkora.exe`。
每个命令都从 `tests/gui/verse` 运行：

```powershell
uv sync --locked
uv run --locked python reference_edit.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/edit
uv run --locked python reference_file.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/file
uv run --locked python reference_format.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/format
uv run --locked python reference_paragraph.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/paragraph
uv run --locked python reference_insert.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/insert
uv run --locked python reference_navigation.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/navigation
uv run --locked python reference_application_menu.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/application-menu
uv run --locked python reference_themes.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/themes --catalog ../../../docs/inkora-reference/themes.json
uv run --locked python reference_suite.py --exe ../../../dist/inkora.exe --evidence ../../../build/inkora-reference/suite --catalog ../../../docs/inkora-reference/themes.json
```

所有坐标都是客户区物理像素。本次采样运行于 `1920x1020 @ 120 DPI`；
换屏幕、缩放或窗口状态后，先读取截图 JSON sidecar 和 `run.jsonl` 的
当前几何，再校准模块入口。禁止跨几何直接复制像素坐标。每次操作都必须
截图验证实际状态转换；点击调用成功不代表功能已激活。

## 模块边界

| 模块 | 负责行为 | 入口与证据 |
|---|---|---|
| `reference.py` | 隔离环境、启动、最大化、PID 窗口匹配、清理 | 所有场景；`run.jsonl` |
| `editor_workflow.py` | 等待、截图、输入、新建、快捷键、拖选 | 所有编辑场景；记录客户区和 DPI |
| `reference_edit.py` | 新建、中文输入、选择、加粗、源码/预览 | `edit/` |
| `reference_file.py` | 新建标签、切换/关闭标签、文件状态 | `file/` |
| `reference_format.py` | 加粗、斜体、下划线、删除线、高亮、行内代码 | `format/` |
| `reference_paragraph.py` | 标题、无序/有序/任务列表、引用 | `paragraph/` |
| `reference_insert.py` | 链接、图片、表格、公式的输入、提交与源码检查；独立验证可观察的历史行为 | `insert/` |
| `reference_navigation.py` | 大纲、搜索、反链、侧栏、源码、分栏、更多菜单 | `navigation/` |
| `reference_application_menu.py` | 应用级“更多”菜单的打开状态与菜单面板证据 | `application-menu/` |
| `reference_themes.py` | 主题入口的真实菜单路径和主题目录交接 | `themes/` |
| `reference_suite.py` | 顺序编排各模块并输出 `suite-report.json`；不持有产品选择器 | `suite/` |

公共动作函数只表达可组合输入/窗口动作。控件点位和产品菜单名称必须留在
对应场景模块。增加一个新的 Markdown App 时，可复用会话生命周期和动作
步骤，但必须重新发现该 App 的控件、窗口和坐标。

## 已观察行为与证据要求

| 功能域 | 最小操作 | 必须记录/断言 | 当前状态 |
|---|---|---|---|
| 启动/新建 | 启动 → 最大化 → Ctrl+N → 输入 | PID、窗口标题、客户区、DPI、欢迎/文档截图 | 已实测；`1920x1020 @ 120 DPI` |
| 编辑/格式 | 输入 → 全选 → B/I/U/删除线/高亮/行内代码 | 每一步真实画面；源码定界符与显示效果分别截图 | 脚本已检查源码定界符；工具栏点位仍需在实窗批次中逐项确认 |
| 源码/预览 | 点击真实源码按钮 → 截图 → 再点击恢复 | 模式提示、定界符可见性、正文起点 | 脚本已包含源码复制断言；几何固定为 `1920x1020 @ 120 DPI` |
| 文件/标签 | 两个新文档 → 切换/关闭 → 保存 | 标签状态、dirty 状态、保存结果 | 脚本已检查标签内容、保存字节和 dirty 关闭确认；保存路径由真实对话框决定 |
| 段落/列表 | 每种按钮独立操作 | 标题等级、无序/有序/任务列表、引用画面；保存字节未断言 | 脚本已加入源码标记断言；坐标仍需实窗逐项校准 |
| 插入 | 独立打开并提交各类浮层 | 对话框边界、输入、Markdown 源码、撤销/重做及保存字节 | 四类场景已有提交与源码断言；表格历史、取消路径及插入后保存字节未验收 |
| 导航/视图 | 大纲、搜索、反链、侧栏、分栏、更多 | 已运行模块；更多菜单用即时抓图确认；各面板语义仍需逐项人工复核 | 搜索词和大纲过滤有断言；搜索命中、反链和部分视图保持 `unverified` |
| 主题 | 每个主题独立选中 | 主题名、截图、稳定纸面和窗口界面区域像素 | 未确认选择器路径；14 个 UI 主题和 16 个代码主题均为 `unverified` |
| 帮助 | 从更多菜单打开 | 版本/关于面板内容和关闭路径 | 尚未发现准确菜单点位 |

“脚本已建”不是功能通过。只有真实操作后的截图与业务状态证据齐备才改为
通过；失败项记录精确操作和失败截图，不删除其场景。

## 业务断言脚本

以下断言由脚本实际执行，不以进程退出码代替业务结果：

- `reference_file.py`：选区文本、两个标签的切换保持、保存对话框发布的
  Markdown 字节，以及 dirty 标签关闭时出现丢弃确认。
- `reference_format.py`：每个格式动作切换到源码模式，复制编辑器内容并检查
  对应 Markdown 定界符；工具栏点位仅适用于记录的 `1920x1020 @ 120 DPI`。
- `reference_paragraph.py`：标题、无序/有序列表、任务列表和引用分别检查
  源码标记。
- `reference_insert.py`：链接、图片、表格、公式分别检查浮层、合成输入与
  提交后的源码。链接、图片、公式另有撤销/重做断言；表格历史未验证。
- `reference_navigation.py`：检查合成 Markdown fixture、搜索词提交和大纲
  过滤前后行状态；未能证明索引结果或反向链接时写入 `unverified`。
- `reference_themes.py`：从 `themes.json` 读取 UI 和代码主题目录。未确认
  主题选择器入口时逐项记录 `unverified`，不声称执行了切换或颜色比较。
- `reference_application_menu.py`：检查更多菜单区域变化，并对命令面板单独
  记录结果；没有可靠结果的菜单项逐项写入 `unverified`。

模块保存状态截图和运行日志；部分模块额外写入 JSON 结果。失败表示当前
操作未能满足断言，不表示目标应用一定有同名缺陷；先检查校准几何和操作证据。

## 运行约束

1. 使用隔离的 `APPDATA` 与 `LOCALAPPDATA`，避免污染调用者的 Inkora 状态。
2. 一个桌面一次运行一个 GUI 场景；禁止并发争抢焦点。
3. 只清理 `GuiSession` 创建的 Inkora PID；禁止按进程名批量关闭。
4. 每个功能从明确前置状态开始。菜单、标签和 toolbar 状态会跨操作变化，
   禁止假设上一步之后仍在欢迎页或同一文档。
5. 客户区点击前留一张基线截图，点击后必须验证面板、提示或文档内容已变化。
6. 对话框输入和确认单独留证。取消、undo/redo、保存各自作为独立状态。
7. 不用固定全屏坐标替代相对客户区/DPI 记录。Inkora 与候选应用必须用
   同一显示器状态和同类场景比较。
8. 截图可能含用户文件名或正文。只用合成 fixture；证据目录不作为公开资产。

## 当前已知风险

- Inkora 启动会恢复其工作区标签；测试启动器当前隔离环境目录，但应继续确认
  应用实际持久化位置和测试结束清理效果。每个场景必须显式新建测试文档。
- `reference_edit.py` 需通过模式提示和源码定界符断言确认其切换动作；不能仅
  根据点击日志认定切换成功。
- `reference_insert.py` 的 toolbar 点位是在 120 DPI 全屏下的初始测量值；链接、
  图片、表格和公式入口已在 `build/inkora-inventory-final/insert` 运行中打开并
  保存前后截图。输入、确认、Markdown 字节和 undo/redo 仍需独立验收。
- 当前菜单模块覆盖编辑工具栏与顶栏入口，并未确认“更多”菜单内所有子项目。
  需在真实截图确认后扩展 `reference_navigation.py`，不能根据产品名猜功能。
- 14 个 UI 主题和 16 个代码主题由 `docs/inkora-reference/themes.json` 提供目录；
  当前只确认了更多菜单入口，原版逐个切换与 UI/代码主题明暗组合仍需独立批次执行。
- 原生文件选择器需按真实 Inkora 对话框独立调查；Verse 现有文件对话框场景
  不能作为 Inkora 行为证据。

## 最终覆盖状态

最近一次完整编排输出：`build/inkora-business/suite-final/suite-report.json`。
模块退出结果：

| 模块 | 结果 | 说明 |
|---|---:|---|
| 文件/标签 | 失败 | 保存字节与标签动作已实现；dirty 关闭/标签切换仍需处理当前 Inkora 状态差异 |
| 编辑格式 | 通过 | 源码复制断言检查粗体、斜体、下划线、删除线、高亮、行内代码 |
| 段落 | 失败 | “段落”按钮先打开标题下拉菜单；菜单项坐标仍需继续按实窗校准 |
| 插入 | 失败 | 链接、图片、公式已通过各自阶段；表格源码已产生，但表格 undo 未移除块，记录为未验证 |
| 导航 | 通过 | fixture、搜索词提交和大纲过滤断言通过；搜索命中与反链仍是 `unverified` |
| 应用菜单 | 通过 | 更多菜单区域变化与命令面板探测脚本通过；其余菜单子命令逐项记录 `unverified` |
| 主题 | 仅生成清单 | 脚本退出码为 0，但未确认选择器路径；14 个 UI 主题和 16 个代码主题均为 `unverified` |

“通过”表示脚本的已定义断言通过，不表示未验证项目已实现；“失败”表示
当前实窗操作或断言仍需校准。失败证据和日志保留在对应目录，后续模型必须先
读取证据再修正，不能把旧截图升级为通过。

## 真实盘点批次

`reference_suite.py` 顺序调用各功能模块，不包含产品坐标或 Markdown 业务语义。
`suite-report.json` 的 `passed` 只反映所选模块的退出码，不汇总模块内的
`unverified` 条目。阅读结果时同时检查各模块的断言和证据，不能用退出码
推断功能覆盖率。只复跑某个模块时使用 `--only <模块名>`。

`editor_workflow.py` 的 `capture_popup()` 和 `click_popup()` 专门处理 WebView
中的瞬态菜单/浮层，避免普通截图或再次聚焦把菜单收起。这个机制属于通用 GUI
动作候选，可迁移到 zig-ink；Inkora 的坐标、菜单名称和 Markdown 语义仍属于本
项目场景层，不能复制进 pycore。

## 给后续模型的交接步骤

1. 先阅读本手册和对应 `reference_*.py` 模块，不要从 Verse 行为推断 Inkora。
2. 运行该模块，检查证据中的 `run.jsonl`、几何 sidecar 和每张状态截图。
3. 将实测结果更新到“已观察行为与证据要求”表，并写入命令、状态和失败点。
4. 只有参考场景证据稳定后，才新增或更新 Verse 对照场景；两边运行相同步骤。
5. 若增加功能，新增独立模块或同一功能域文件，不把所有流程集中到一个脚本。
6. 变更 pycore 前先确认该行为属于通用桌面机制；业务语义与产品坐标留在消费项目。
