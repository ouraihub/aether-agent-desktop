# Aether 任务执行与交接记录

任务状态唯一来源为 [各阶段任务表](README.md)，本文件记录负责人、过程、证据和阻塞；不维护另一份状态总表。

### UI-01-L · Verse 行内格式叠加

- 共享 Markdown 模块以源码字节偏移记录定界符和样式，不引入 MD4C 库或源码。等长反引号通过索引匹配，代码正文保留字面符号。Verse 通过现有 application 事务提交编辑，LVGL 负责组合样式绘制及中文斜体字体回退。
- Windows MSVC 定向构建通过；`ctest --test-dir build/table-ops -R '^(aether_markdown_inline_test|aether_markdown_document_test|verse_application_test|aether_code_quality)$' --output-on-failure` 通过 4/4。按 [实窗测试说明](../../tests/gui/verse/README.md) 运行 `test_inline_format.py` 和 `test_document_workflow.py`，通过 2/2。
- 实窗证据位于 `build/verse-inline-gui/test_inline_format/`。验证纸面中英文粗斜体、只移除粗体、撤销/重做、切换源码后保留选区，以及各步骤保存的 Markdown 字节。未验收 NAppGUI 的行内格式接线、其他平台或完整 CommonMark/GFM 一致性；UI-01-L 仍进行中。

### Windows GUI 测试框架迁入 pycore

- 框架迁入 `pycore.gui`，Zig Ink 和 Verse 均锁定 `pycore[gui]` 0.2.0（`b23725056303b480e5c68547240b207ee112c786`）。Aether 不再维护独立 GUI 工具包；产品选择器和业务断言仍由各产品测试项目持有，不改变 CMake 或 Zig 构建依赖。
- Windows CPython 3.13：pycore 基础与 GUI 合同测试共 50 项通过，Ruff、wheel 和 sdist 构建通过。两端通过 `uv sync --locked` 安装新依赖。Zig Ink 实窗编辑保存和断言失败后清理两项通过；Verse LVGL 文档工作流与图片弹窗实窗通过。
- 证据在本地 `build/pycore-gui-migration/`，包含按会话 Trace ID 关联的日志、截图及窗口元数据。重跑入口见 [Verse 实窗测试说明](../../tests/gui/verse/README.md)及 [pycore GUI 接入指南](https://github.com/ouraihub/pycore/blob/b23725056303b480e5c68547240b207ee112c786/docs/GUI_AUTOMATION.md)。未验收真实 IME、NAppGUI 或其他平台。

### 2026-12-19 · UI-01-L · 两级菜单对照

- 运行 `dist/inkora.exe` 对照真实菜单；Verse 左上菜单改为文件、编辑、段落、格式、视图、主题、帮助七组，悬停或点击展开子菜单。修复顶栏分栏入口被主题按钮覆盖；菜单随窗口 DPI 和可用空间调整。新增段落菜单操作复用文档撤销，不改变公开接口、持久化格式或 target 依赖。
- Windows 120 DPI 实窗验证 1240×820 与 680×530；验证分类切换、新建、离开菜单、分栏、主题菜单及段落改为标题后撤销。`ctest --test-dir build/package-lvgl -R verse_ --output-on-failure` 通过 2/2；打包 ZIP 完整性通过，包内 EXE 与独立文件一致。运行中的旧 `dist/verse.exe` 未关闭，更新产物位于 `dist/menu-preview/`。
- `shell.c` 477 行（窗口壳与控件装配），`menu.c` 305 行（菜单绘制与指针事件）；`shell.h` 109、`paragraph.c` 62、`verse.c` 295、`CMakeLists.txt` 55 行，受影响文件源码检查无错误。未复制原版文件菜单的快速打开、版本历史、导入导出等未实现功能；不代表整个窗口已达到视觉或功能对齐。

### 2026-12-20 · UI-01-L · Windows 实窗自动化方法复核

### 2026-12-20 · UI-01-L · Inkora 双前端与 NAppGUI 源码边界

- 项目负责人明确：LVGL 与 NAppGUI 都实现同一 Inkora 能力，文档、存储、标签和命令行为共享；两套前端分别实现窗口、控件、布局、输入、绘制和平台对话框。不是复制两套业务。
- 当前基线：Verse 的 LVGL 与 NAppGUI 前端共同使用 `components/inkora/{document,storage}`；文件命令、标签和保存编排继续抽取到 `inkora_application`。NAppGUI Provider 配置 demo 已删除。
- 发现 NAppGUI 实际源码在 `E:\workspace\desk-dev\nappgui_src`。`apps/desktop/nappgui/CMakeLists.txt` 支持 `NAPPGUI_SOURCE`，构建脚本支持同名环境变量并使用 `NAPPGUI_ROOT` SDK。NAppGUI Provider 配置 demo 已删除，当前只保留 Verse Inkora 前端 target。
- 双前端约束写入 [框架与应用复用路线](../design/DESKTOP_APP_REUSE_ROADMAP.md)；共享层不得包含 LVGL/NAppGUI 控件或窗口句柄。NAppGUI 先接共享文件菜单和标签，再接纸面/源码/预览；两套前端使用同一临时文件矩阵与无 UI 行为测试。


- 对照 Zig Ink 的《Inkora 实窗调试与取证手册》复核了两种方案。PowerShell 方案失败点：Verse 的 `MainWindowHandle` 可能为 0；固定坐标在不同窗口客户区/菜单布局下会点到“编辑”而不是“文件”；按 `FindWindow`/顶层 UIA 找原生文件对话框不稳定；失败路径曾留下多个调试进程。
- 使用 Scoop WinPython 3.13 和 pywin32/Pillow，按 PID 枚举 `LVGL.Window`，核对前台窗口与 PID，枚举同 PID 的 `#32770` 文件对话框子控件，脚本 `build/verse-menu-check/file_ui_regression.py` 使用 `try/finally` 只清理自身 PID。`pywinauto` 在 WinPython slim 中因缺少 `win32ui` DLL 不能导入；底层 pywin32 已足够完成本项目所需窗口归属、输入、截图和控件消息。
- 实际通过：打开临时 `recent-fixture.md`、关闭后源文件未改写、打开/清除最近记录、最近菜单空态、`Ctrl+Shift+T` 重开最后关闭标签；截图 `python-opened-fixture.png`、`python-recent-before-clear.png`、`python-recent-empty.png`、`python-reopened-after-clear.png`。PID 16452 退出码 0，未关闭其他版本或 `dist/verse.exe`。
- 工程结论：Windows 实窗任务统一使用独立 Python + PID 归属校验 + 原生对话框子控件操作；不再使用 PowerShell `MainWindowHandle` 猜测、跨尺寸固定坐标或按进程名清理。通用工具当时位于 `tools/windows_gui/`，现已迁入 `pycore.gui`。

### 工程方法记录 · 成熟方案优先检索

- `Aether Process Service` 的 Windows stdout/stderr flood/EOF 回归暴露了当前 `CreatePipe + PeekNamedPipe + 同步轮询` 实现的设计风险：子进程已退出且输出已基本收集时，EOF/close-complete 仍可能无法完成。
- 已检索 Microsoft `PeekNamedPipe`/`ReadFile` 文档与 libuv 1.52.1 Windows process/pipe 源码。libuv 使用 named pipe、overlapped/IOCP 和明确的异步关闭生命周期，覆盖同类问题。
- 结论：停止继续堆叠当前 pipe 特判；libuv 是后续独立 Aether Process Service 评估候选，尚未批准引入，也不阻塞当前 Inkora/C 前端复刻。该案例将作为“复杂基础设施先查成熟实现”的工程流程证据。

### 2026-12-20 · UI-01-L · Verse 文件菜单对齐

- 按最大化 Inkora 文件菜单实窗（1920×1020 客户区、120 DPI）核对标签、快捷键、菜单分组与最近子菜单。补齐「清除最近文件」，只清理进程内最近路径，不关闭标签或清空独立的最后关闭路径；调整文件命令文案和快捷键提示。尚未实现命令仍禁用。
- 修复紧凑窗口飞出菜单滚动：禁用弹性/惯性滚动，鼠标滚轮使用 LVGL bounded scroll；不改变保存、重命名和磁盘冲突规则。
- 实窗验证最终打包 `dist/verse.exe`：最大化和 700×570 客户区、120 DPI 均可展开完整文件分组；紧凑文件菜单滚轮到达底部分组；最近子菜单显示空态与清除入口。
- 验证：`cmake -S . -B build\\verse-menu-debug -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug -DAETHER_BUILD_INKORA_LVGL=ON` 与 `cmake --build build\\verse-menu-debug --target aether_inkora_lvgl verse_test verse_palettes -j 6` 成功；`ctest --test-dir build\\verse-menu-debug -R verse_ --output-on-failure` 2/2 通过；`uv run --no-project python tools/check_code.py` 通过，保留已有全仓行宽/300行审查警告。`cmd.exe /d /s /c "call scripts\\package-exe.bat"` 成功，包内 EXE 经 `fc /b` 与 `dist/verse.exe` 一致，ZIP 含 LVGL 许可证。
- 未验证：UI 自动化未能稳定驱动 Win32 打开文件对话框，因此「最近文件加入、清除后子菜单空态以及清除不影响重开关闭标签」的组合行为未实测。保存全部多标签取消/失败及完整对话框行为也未在本轮实窗回归。不得将菜单截图/文档回归描述为这些场景已通过。
- 文件规模：`menu.c` 约 430 行、超过 300 行审查阈值，仍负责菜单数据、构建和输入事件，本次未机械切分；`verse.c` 的命令分发约 301 行；均低于 500 行。菜单行宽质量检查仍报告现有 80 列目标警告。
- 产物：[dist/verse.exe](../../dist/verse.exe)、[dist/aether-lvgl-x64.zip](../../dist/aether-lvgl-x64.zip)。

### 2026-12-17 · UI-01-L · Inkora 独立记录窗口

- 当前入口：[设计](../design/ui/lvgl-frontend.md)、[构建与使用](../../apps/desktop/lvgl/README.md)、[窗口排错与限制](evidence/inkora-lvgl/KNOWN_ISSUES.md)。`docs/design/ui/` 仅保留记录应用设计，参考样本与主题在 `docs/inkora-reference/`。
- [原版欢迎页](evidence/inkora-lvgl/inkora-welcome.png)、[复刻欢迎页](evidence/inkora-lvgl/verse-welcome.png)、[宣纸样本](evidence/inkora-lvgl/verse-sample.png)、[分栏](evidence/inkora-lvgl/verse-split.png)、[主题菜单](evidence/inkora-lvgl/verse-themes.png)、[墨夜](evidence/inkora-lvgl/verse-dark.png)。同机 144 DPI、1240×820 物理客户区。原版按系统 DPI 缩放，复刻版按固定像素布局；不能直接等同比对逻辑尺寸。与附件固定样本相比，复刻版左边界 x=353，标题字顶约 y=107，引用线 y=261，表格和工具栏样式仍有差异。
- 文档回读、外部修改冲突与配色矩阵由 `ctest --test-dir build\inkora-lvgl -R verse_ --output-on-failure` 覆盖。源码编辑与预览并非就地富文本；真实拼音候选、崩溃恢复、递归目录和长文性能仍未验收。

### 2026-12-16 · UI-01-L · Aether LVGL中文字体缺字根因与修复记录

- 用户实际截图显示打包后的 `aether_frontend_lvgl.exe` 中文变成方框；调查确认不是 ZIP 丢失资源，也不是 C 源文件 UTF-8 编码转换错误。MSVC 前端目标已经使用 `/utf-8`，而 LVGL 的方框表示当前字体没有对应 Unicode 字形。
- 根因是 Aether 页面把中文控件固定设为 `lv_font_source_han_sans_sc_16_cjk`。该字体是编译进 LVGL 的有限裁剪字库，不是完整中文字体；页面实际使用的“七、牛、云、服务、商、未、选择、地址、模型、输入、密钥、管理”等字形不在该字库子集内，故显示缺字占位框。
- 对比 `c-desk`：`c-kit/src/ui/fonts_win32.c` 从 Windows `\\Fonts\\msyh.ttc` 读取微软雅黑字库到内存，通过 `lv_tiny_ttf_create_data` 按字号生成 LVGL 字体；`c-kit/config/lv_conf.h` 开启 `LV_USE_TINY_TTF`。因此 c-desk 的中文覆盖来自系统字体，不依赖有限内置字库。
- c-desk 的 ICO/页面图标是独立链路：`c-desk/src/shell/icons.c` 用 C 中的线段坐标和 `ck_icon()` 绘制矢量图标，不依赖中文字体或图标字体，所以图标能显示不能反证中文字体链路正确。
- Aether 修复方向：启用 TinyTTF，优先加载 Windows `msyh.ttc`，加载失败时回退到内置字库；UI 控件统一使用该字体指针。字体数据由应用持有，退出前先销毁 TinyTTF 字体再释放数据。该方案沿用 c-desk 已验证的字体边界，不把外部字体文件加入发布包，也不把系统字体存在性伪装成跨平台保证。
- 验证：在未初始化完整 MSVC 环境的 shell 中直接执行 `cmake --build` 会导致第三方 LVGL 编译找不到 `stdint.h`；这是编译器环境缺失，不是字体代码错误。按项目约定先执行 `call scripts\\msvc-env.bat`，再执行 `cmake --build build\\package-lvgl --target aether_frontend_lvgl`，实际 **506/506 编译/链接通过**。中文实际窗口截图、无微软雅黑系统时的回退画面、DPI/IME及独立发布机验证仍未完成，不能把本次构建通过写成视觉验收。
- 复用规则：LVGL 中文乱码排查先区分“字符串编码错误”和“字体缺字”；检查控件实际字体、字库覆盖范围、fallback 链路和打包/运行时资源来源，再检查源码编码。使用 MSVC/CMake 验证前必须加载 `scripts\\msvc-env.bat`，否则 `stdint.h` 缺失等环境错误会掩盖真实问题。

## 记录方式

每次认领、重大调整、阻塞、验证和交接追加一条记录；同一天同任务可用序号区分，不覆盖旧失败证据。记录只写实际发生的事实，不能提前填“通过”。负责人可以是明确的人或AI会话标识，不能默认所有任务都由当前AI永久负责。

每条记录使用如下字段说明组织正文，无需复制空字段到全部任务：

| 字段 | 必须填写的事实 |
| --- | --- |
| 任务ID / 记录日期 / 负责人 | 对应阶段任务行、实际日期和承担者 |
| 记录类型 | 认领、进展、待确认、阻塞、验证、完成或回归；不是第二份当前状态 |
| 依赖与基线 | 已完成前置的记录位置、已确认契约/ADR、实际仓库状态 |
| 实施范围 | 目标文件/模块、接口与调用方、明确非目标 |
| 设计与场景 | 对应设计章节和具体FE/BE/CORE/RT/DATA/EXEC/OBS/INT用例 |
| 实际变更 | 做了什么、行为差异、资源/数据/权限影响；可附提交标识 |
| 验证证据 | 平台/版本、实际命令或UI步骤、输入、预期/实际结果、持久证据文件位置 |
| 文件规模/例外 | 修改代码物理行数、超过300行的职责判断、行宽等已记录例外 |
| 决策或阻塞 | 缺失条件、已尝试方法、影响范围、需要谁提供什么、解除条件 |
| 交接与下一步 | 可复用产物、剩余工作、下一就绪任务；不要把阶段完成写成项目完成 |
| 完成审查 | 是否满足所有交付/验收、未验证范围为何不影响本任务或为何仍阻塞 |

验证输出过长时，在实际执行后按需保存到 `docs/tasks/evidence/` 或仓库已有持久CI产物并链接；不预建空证据文件，不只引用会过期的工具输出URI。证据脱敏，不存真实凭据、完整用户正文或敏感路径。

### 2026-12-19 · UI-01-L · 文件菜单对齐与文件操作

- 记录类型：实现/验证。负责人：当前 AI 会话。基线为已接受的 ADR-0009；Verse LVGL 仅为 Windows Inkora 技术切片，不是正式 Frontend。
- 范围：按用户提供的最大化 Inkora 完整文件菜单截图，整理分组、顺序、快捷键、最近文件子菜单及紧凑窗口滚动；复用现有 `verse_documents`、`verse_storage` 与 Win32 对话框，不改公共 API 或正式 UI 决策。
- 文件操作：本次运行内最多 8 条最近路径；重新打开最后关闭的已保存文件（从磁盘重读）；顺序保存所有脏/未命名标签，取消或失败即停止，已完成写入不回滚；同目录、目标不存在且源文件仍匹配保存基线时重命名；资源管理器定位、复制路径和文档属性读取当前文档状态。
- 明确禁用：新建窗口、持久版本历史、导入、导出、打印和独立偏好窗口；菜单标记尚未实现。编码选择已迁移到 Markdown 存储层，支持 11 种编码、BOM、CRLF 和无损转换检查。最近列表和重开路径不跨进程保存。
- 已执行验证：`cmake -S . -B build\\inkora-lvgl -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug -DAETHER_BUILD_INKORA_LVGL=ON`、`cmake --build build\\inkora-lvgl --target aether_inkora_lvgl verse_test verse_palettes -j 6`、`ctest --test-dir build\\inkora-lvgl -R verse_ --output-on-failure`；MSVC 19.44，构建成功，CTest 2/2 通过。`verse_document_roundtrip` 覆盖存储回读、外部修改冲突、保存另存及重命名的源/目标冲突、越目录拒绝、未保存编辑保留。
- 实窗证据：最大化 1536×816 客户区截图 `build/verse-file-menu-check.png` 显示完整文件飞出菜单和禁用项；最近子菜单截图 `build/verse-recent-menu-check.png` 显示本次运行尚无最近项时的空状态。紧凑 700×570 截图 `build/verse-compact-menu-check.png` 显示窗口缩小，但打开文件飞出菜单的自动点击转到了“编辑”分类，因此紧凑文件菜单滚动仍未验证。截图由目标窗口 PrintWindow 获取。
- 未完成验证：保存全部跨标签取消/失败停止及打开、重命名、资源管理器、复制路径等对话框端到端操作未通过窗口自动化观察。macOS/Linux、IME/AT、完整 Backend Client 与正式 Frontend 不在本切片验收内。
- 行数：`menu.c` 404，`dialogs.c` 308（超过300行职责审查阈值，负责顺序化 Win32 文件请求与回调；此次沿用既有边界），`file_tools.c` 191，`files_win32.c` 214，`notebook.c` 260，`shell.h` 126，`verse.c` 299，`window.c` 495，`shell.c` 477，`verse_test.c` 360；均低于500行。手写C窄行宽检查仍待运行。
- 质量检查：`uv run --no-project python tools/check_code.py` 退出 0，检查 178 个源码文件；输出包含现有超过 80 列警告，未对全仓历史行宽作无关修改。文件 `dialogs.c` 308 行、`menu.c` 404 行、`shell.c` 477 行、`window.c` 495 行均低于 500 行上限；`dialogs.c` 与 `menu.c` 超过 300 行，职责需继续留意。
- 发布验证：`cmd.exe /d /s /c "call scripts\\package-exe.bat"` 成功生成 `dist/verse.exe` 与 `dist/aether-lvgl-x64.zip`；`tar -tf` 列出 EXE 和六份许可证；提取 ZIP 内 EXE 后 `fc /b` 与独立 EXE 无差异。启动 `dist/verse.exe` 后标题为 Verse、窗口有响应并正常关闭。
- 交接：紧凑文件飞出菜单滚动、保存全部失败路径和文件对话框端到端自动化未完成；本轮菜单截图与存储回归不覆盖这些场景。

## 执行记录

### 2026-12-20 · ENCODING-MIGRATION · 编码选择迁移到主干

- 评估并保留 stash 中的编码功能价值；放弃旧 `notebook`、`files_win32`、`verse` 文件及旧 UI 拆分，因为远程主干已迁移到模块化 Markdown/Application 结构。
- 当前主干在 `include/aether/markdown`、`src/markdown` 和模块化 LVGL 文件工具中接入 UTF-8、GBK、GB18030、Big5、Shift_JIS、EUC-JP、EUC-KR、Windows-1252、ISO-8859-1、UTF-16LE、UTF-16BE。
- 内存正文保持 UTF-8/LF；文件边界处理所选编码、BOM、CRLF 和原始字节冲突快照。不可无损表示的字符、非法字节、非法换行和坏 BOM 被拒绝。
- 已验证：MSVC `/W4 /WX /utf-8` 编译 `aether_markdown_document_test`、`aether_markdown_inline_test`、`aether_markdown_encoding_test`、`verse_lvgl`、`verse_test`、`verse_palettes`；CTest 5/5 通过。GUI 编码菜单已接入当前模块化菜单，但未运行完整 GUI 场景套件。

### 2026-11-07 · DEC-01 · 完成

- 记录类型：基线核实/完成。
- 负责人：当前AI会话。
- 依赖与基线：仓库在本轮开始时只有规范文档；已读取任务看板、概要、详细设计和工程入口。
- 实施范围：确认先交付P1最小C17/CMake骨架；未创建Frontend、Backend、Runtime、MCP或存储空模块；P2–P7仍由独立任务跟踪。
- 验收：仓库范围和当前阶段边界已写入 `docs/tasks/00-decisions.md` 的DEC-01；没有缩减后续项目方向。
- 交接：后续以DEC-02环境证据和ENG-01工程骨架为基础。

### 2026-11-07 · DEC-02 · 完成

- 记录类型：工具链核实/完成。
- 负责人：当前AI会话。
- 实际环境：CMake 4.2.3；Clang 22.1.4，目标为x86_64-w64-windows-gnu；Ninja 1.13.2；Windows本机验证。
- 决定范围：当前采用CMake Preset `default`、Ninja、Debug、Clang和CTest作为Windows开发入口；未宣称macOS/Linux验证，也未选定第三方业务依赖。
- 验收：`cmake --preset default` 实际配置成功。后续ENG-01补充编译、测试与入口运行证据。
- 交接：三平台工具链和实际CI仍由后续任务/发布验收补充。

### 2026-11-07 · ENG-01 · 完成

- 记录类型：认领/实现/验证/完成。
- 负责人：当前AI会话。
- 设计范围：P1最小C17工程；不实现业务领域、Frontend、Backend、Runtime或第三方依赖。
- 实际变更：
  - `CMakeLists.txt`：C17、严格警告、`aether_core`静态库、桌面入口、CTest smoke目标。
  - `CMakePresets.json`：Windows当前Clang/Ninja Debug入口。
  - `include/aether/core.h`：最小不透明Core对象和状态接口。
  - `src/core.c`：创建、状态查询、销毁；显式失败和NULL安全。
  - `apps/desktop/main.c`：实际桌面骨架入口。
  - `tests/core_smoke.c`：创建、查询、无效参数和重复销毁烟测。
  - `.gitignore`：忽略生成的`build/`目录。
- 验证命令与实际结果：
  - `cmake --preset default`：成功，生成 `build/default`。
  - `cmake --build --preset default`：首次因测试缺少 `<stddef.h>` 失败；补充标准头后再次执行成功，构建3个目标。
  - `ctest --preset default --output-on-failure`：1/1测试通过，0失败。
  - `./build/default/aether_desktop.exe`：输出 `Aether desktop skeleton ready.`，退出成功。
  - `wc -l CMakeLists.txt CMakePresets.json include/aether/core.h src/core.c apps/desktop/main.c tests/core_smoke.c`：最大文件86行，低于500行；当前仅有CMake文件和最小C代码，无行宽例外。
- 未验证项：macOS/Linux构建和运行；代码规模/行宽自动检查工具（ENG-02）；真实业务功能。
- 交接：下一可实施任务为ENG-02或ENG-03；ENG-03仍需DEC-03，不能因骨架存在提前实现完整错误/ID合同。
- 完成审查：ENG-01交付物和Windows验收满足；未把跨平台或业务阶段标为完成。

### 当前模块化重组与GitHub首提交 · 完成

- 任务范围：按 `docs/design/CODE_LAYOUT.md` 将 Foundation/Core 公共头、实现和测试归档；建立 `aether_foundation` / `aether_core` CMake target边界；创建 `README.md` 与 GitHub 项目描述文档。
- 实际落位：`include/aether/foundation/`、`src/foundation/`、`tests/foundation/`、`include/aether/core/`、`src/core/`、`tests/core/`、`apps/desktop/`。
- Git：初始化 `main` 分支，远程为 `https://github.com/ouraihub/aether-agent-desktop.git`，首提交 `0f24551`，已推送并通过远程 `main` 分支核对。
- 验证：模块化重组后 Windows CMake 配置、编译、CTest 3/3、桌面入口和 `python tools/check_code.py` 实际通过；最大手写文件低于500行，无行宽例外。
- 未验证：macOS/Linux、业务Backend/Frontend/Runtime/持久化；本次GitHub推送只交付当前工程骨架和文档，不代表产品完成。
- 下一步：DEC-04/DEC-06，之后按任务依赖实现最小真实 Backend；不能先创建其他空模块。

### 2026-11-07 · DEC-03 / ENG-02 · 完成

- 记录类型：基础合同/质量检查/验证/完成。
- 实际变更：Foundation 模块实现 `AetherId`、`AetherStatus` 和固定容量 `AetherError`；`tools/check_code.py` 检查源码物理行、C 行宽、Tab、行尾空白及500行上限，并作为CTest `aether_code_quality`。
- 模块落位：`include/aether/foundation/`、`src/foundation/`、`tests/foundation/`；Core 位于 `include/aether/core/`、`src/core/`、`tests/core/`。CMake targets 为 `aether_foundation` 与 `aether_core`，依赖单向。
- 验证：Windows Clang/CMake/Ninja 下 `cmake --build --preset default`、`ctest --preset default --output-on-failure`（3/3通过）、`python tools/check_code.py`（12个源码文件通过）。
- 合同边界：ID当前为进程实例范围，不宣称跨进程/持久化全局唯一；错误为固定容量复制，超长拒绝；完整跨层ID/错误合同仍由后续DEC/接口评审扩展。
- 未验证：macOS/Linux；Platform、执行域、Core Session/Message状态、Backend和真实业务。
- 交接：DEC-04、DEC-06仍是下一阶段；不要在其完成前创建依赖执行器/领域状态的Backend空模块。

### 最小Backend/Core边界 · ENG-11 · 完成

- 实际落位：`include/aether/backend/backend.h`、`src/backend/backend.c`、`tests/backend/backend_smoke.c`；CMake target为`aether_backend`，只链接公开`aether_core`，Backend借用Core，不拥有或释放Core。
- 行为：Backend create/initialize/start/stop/close调用真实Core生命周期；无效参数和重复阶段由状态合同拒绝；未实现异步请求、DTO、Event、持久化、Runtime或UI，不创建空接口。
- 验证：`cmake --preset default`、`cmake --build --preset default`、`ctest --preset default --output-on-failure`（4/4通过）、`python tools/check_code.py`（15个源码文件通过）、`./build/default/aether_desktop.exe`运行成功。
- 未验证：macOS/Linux；DEC-04完整执行域/队列/关闭方案；DEC-06完整Workspace/Session/Message领域状态。
- 交接：下一步先完成DEC-04/DEC-06，再扩展Backend请求/DTO/事件；ENG-11不代表Backend产品能力完成。

### 文档目录纠正

- 按用户明确要求，四份规范固定保存在 `docs/`：`设计2.0.md`、`ARCHITECTURE.md`、`INTERFACE_CONTRACTS.md`、`CODING_STANDARDS.md`。
- 之前为修复引用将文件移回根目录的处理错误，现保留用户的目录安排，并修正入口、ADR、概要/详细设计和任务中的相对链接。
- 根目录只保留README和AGENTS两个Markdown入口；约束已写入AGENTS和代码落位规划。旧分包草稿改为导航，避免重复或冲突规则。

### ENG-12 · 本地有界请求记录 · 完成

- 范围：串行调用的同步8槽请求记录，不执行Runtime业务。submit清空失败输出、分配进程内ID；query复制快照；finish检查终态与结果配对且只能提交一次；release仅回收终态槽位；stop将未完成本地记录转Cancelled。完整APP-07仍未开始。
- 落位：公开合同 `include/aether/backend/request.h`；私有结构 `src/backend/internal/backend_internal.h`；请求逻辑 `src/backend/requests/request.c`；生命周期 `src/backend/backend.c`；回归场景 `tests/backend/request_test.c`。`aether_backend`的私有include路径不传给消费者，依赖仍为Backend → Core → Foundation。
- 实际验证：Windows Clang 22.1.4；`cmake --preset default`、`cmake --build --preset default`、`ctest --preset default --output-on-failure`成功（5/5）；`python tools/check_code.py`检查19个源码文件通过，无行宽例外。
- Clang Static Analyzer：`clang --analyze -std=c17 -Iinclude -Isrc/backend/internal -Xanalyzer -analyzer-output=text src/backend/backend.c src/backend/requests/request.c`退出0，无诊断；这不是动态内存检查。
- 独立行为烟测：临时无UI程序链接实际三个静态库，输出 `accepted id=1 state=0`、`completed state=1 result=0`、`released record; lookup=NOT_FOUND; backend closed`，退出0；临时源码和可执行文件已清理。
- 回归覆盖：容量满、终态不自动驱逐、显式释放再受理、旧ID不命中新记录、跨Backend隔离、快照副本、失败输出清空、非法终态配对、重复finish保持原结果、stop不覆盖已有终态。
- 手写文件行数：CMakeLists.txt 224；request.h 65；status.h 16；backend.c 118；backend_internal.h 22；request.c 124；backend_smoke.c 52；request_test.c 132。均为单一职责且低于300行，无500行/行宽例外。
- 未完成/未验证：完整异步任务、业务DTO/输入副本、deadline/事件/TraceContext、持久化及真实Runtime；macOS/Linux和动态内存工具未验证。现有进程内ID耗尽/重启语义仍由D-ID后续收敛，不宣称全局持久唯一。
- Git交付：文档目录修正已独立提交 `b327236`；本实现与本记录一起提交并推送main。不得把同步登记/手动终结报告为用户业务执行完成。

### 2026-11-08 · ENG-03 · 认领

- 记录类型：认领/实施计划。
- 负责人：当前AI会话。
- 依赖与基线：ENG-01、DEC-03及ENG-02已完成；当前工程为Foundation/Core/Backend C17静态目标，工作树认领前干净。
- 实施范围：在Foundation新增有界UTF-8 `AetherStringView`及复制/比较接口，补齐统一状态类别，增强固定容量 `AetherError`复制接口，并同步Foundation测试与CMake；不实现Platform、异步执行器、领域对象或动态容器。
- 设计与场景：`docs/design/detail/00-contract-baseline.md` §2.2；`docs/INTERFACE_CONTRACTS.md` §8–9；IM-01；覆盖空/非空视图、非法UTF-8、容量不足、错误复制和无动态资源释放路径。
- 资源边界：StringView只借用调用方UTF-8字节，调用方负责寿命；复制接口只写调用方提供的NUL终止缓冲区；AetherError固定容量、不持有动态内存，复制为值复制。
- 交接：实现后运行Windows配置、编译、CTest、质量检查和Foundation独立烟测；成功后提交并推送GitHub，再转下一个依赖满足任务。

### 2026-11-08 · ENG-03 · 完成

- 记录类型：实现/验证/完成。
- 实际变更：新增 `include/aether/foundation/string_view.h` 与 `src/foundation/string_view.c`，提供借用型有界UTF-8视图、严格编码验证、NUL终止复制和字节比较；扩展 `AetherStatus` 至接口规范要求的基础错误类别；增加固定容量 `aether_error_copy`；MSVC下将ID递增改为 `_InterlockedIncrement64`，保留非MSVC C17原子实现，解决该便携MSVC工具链未启用C原子支持的问题。
- 调用方与构建：`CMakeLists.txt`将字符串视图纳入 `aether_foundation`；Foundation smoke覆盖ASCII/UTF-8/非法编码/空指针/容量不足/错误复制，既有Core和Backend调用方只消费兼容的状态枚举。
- 资源与线程：StringView只借用输入字节且不保存；复制由调用方提供缓冲区；AetherError为固定值对象；ID生成在MSVC使用进程内原子递增，非MSVC使用C17原子；未新增动态资源或后台线程。
- 实际验证（Windows）：`D:\Applications\msvc-portable\msvc\setup_x64.bat`初始化MSVC 19.44.35228；CMake 4.4.5 + Ninja 1.13.2配置/构建成功；`ctest --test-dir build\\msvc-cmake --output-on-failure` 5/5通过；`build\\msvc-cmake\\aether_desktop.exe`输出 `Aether desktop skeleton ready.`；MSVC直接Foundation、Core、Backend请求烟测均退出0；Zig Clang C17 Foundation smoke退出0；`uv run --no-project python tools/check_code.py`等价质量检查通过（21个源码文件）；`git diff --check`通过。
- 文件规模/例外：受影响CMakeLists 225行；string_view.h 33行；string_view.c 104行；error.h 34行；error.c 53行；id.c 37行；status.h 21行；foundation_smoke.c 54行；均低于300行职责审查阈值和500行上限，无行宽例外。质量检查实际报告21个源码文件通过。
- 工具环境纠正：此前误执行过 `scoop install python` 和其随带的 `dark`；已执行 `scoop uninstall python dark` 清理。项目验证使用现有 `uv`（版本0.10.4，运行Python 3.13.7），未将工具安装写入仓库。
- 未验证：macOS/Linux；未运行动态内存分析器；CMake检测到Python后已通过CTest质量测试。ENG-03不包含Platform、执行器、异步、TraceContext或业务领域。
- 完成审查：ENG-03交付物和Windows/Clang行为证据满足本任务；下一可执行任务为DEC-04或DEC-06，ENG-04仍需DEC-04，未将基础值合同等同于完整Backend业务能力。

- 提交后复核：提交 `237f9bb` 已推送 `origin/main`。提交后首次直接运行旧CMake缓存时，CTest的缓存质量检查仍指向已卸载的临时Scoop Python，导致该测试未运行；随后重新配置时显式清除不可用解释器，MSVC构建、CTest 4/4和桌面入口均再次通过。独立 `uv run --no-project python tools/check_code.py`已通过，因此该缓存问题不属于源码失败。

### 2026-11-08 · Windows build reproducibility · 完成

- 记录类型：环境脚本/文档/验证。
- 实际变更：新增 `scripts/setup-msvc.bat`、`scripts/msvc-env.bat`、
  `scripts/build-msvc.bat` 和对应 `scripts/msvc-LICENSE.txt`；新增 `msvc`
  CMake configure/build/test presets；README补充新机器安装、便携MSVC下载、
  `uv`质量检查、干净构建和CMake缓存失效处理。
- 环境边界：脚本默认使用 `D:\Applications\msvc-portable\msvc`，支持
  `PORTABLE_MSVC_ROOT`；缺少工具链时使用Windows `curl`和`uv`下载MSVC
  14.44/Windows SDK 26100 x64。工具链不复制进仓库，遵守微软组件许可。
- 实际验证：`scripts\\build-msvc.bat --clean`完成MSVC配置、19个构建步骤、
  CTest 4/4、`uv run --no-project python tools/check_code.py`（21个源码文件）
  和桌面入口运行；`cmake --list-presets=all`列出default/msvc三类预设。
- 未验证：新机器实际下载流程未重复下载（当前机器已有工具链）；macOS/Linux
  未验证。

### 2026-11-08 · DEC-04 · 认领与调查

- 记录类型：认领/调查。
- 依赖与基线：DEC-02已完成；当前Aether已有同步Backend请求记录，但没有异步线程、队列、Timer或Process Service实现。
- 调查范围：Windows x64执行域、线程/条件变量、停止/Join、任务所有权和回调关闭边界；不引入libuv、线程池或生产异步API，不把临时试验当产品实现。
- 设计依据：`docs/design/detail/06-platform-execution.md` §2、§5、§9；`docs/ARCHITECTURE.md` §5；`docs/INTERFACE_CONTRACTS.md` §10。
- 当前结论：业务状态应由单一拥有者串行处理；IO/工作线程只投递有界事实；队列满必须显式拒绝；取消请求、底层停止、资源关闭和close-complete必须分开表达；UI不得等待Join。线程数、队列容量、跨平台抽象和强制终止策略仍未批准。
- 可调查候选：当前便携MSVC提供Windows线程API、`_beginthreadex`、SRWLOCK和Condition Variable；跨平台生产代码仍需Platform封装，不能把Windows头带入Core或Backend。
- 交接：运行一次Windows可控线程/条件变量试验；若证据满足，则将DEC-04转待确认并保留需项目负责人确认的选项，同时继续推进不依赖DEC-04的DEC-06。

### 2026-11-08 · DEC-04 · 验证/待确认

- 记录类型：验证/待确认。
- 实际试验：临时 `build/dec04_executor_probe.c` 使用便携MSVC 19.44的Windows `_beginthreadex`、SRWLOCK和Condition Variable；工作线程等待有界共享状态，主线程投递值21，工作线程产生42并通知，主线程随后设置停止事实、唤醒并等待线程退出。进程退出码0；临时源文件、对象和可执行文件已清理。
- 试验覆盖：后台工作不在提交线程执行；条件变量等待/唤醒；停止请求后不再接受工作；显式Wait/Join后释放线程句柄；没有在回调中释放仍被工作线程使用的状态。
- 结论边界：Windows原生机制可支撑候选执行域，但本试验没有批准固定线程数、无界队列、业务取消终态、Timer代次、Process Service、UI等待策略或跨平台实现。生产代码仍必须通过Platform边界隔离Windows API；Core/Backend不得包含Windows头。
- 未验证：macOS/Linux线程语义；队列满、取消竞争、deadline generation、关闭中回调、进程管道和资源压力；DEC-04因此进入待确认，不标记已完成。
- 待确认事项：项目负责人需确认（1）状态执行域采用单线程事件循环还是其他明确拓扑，（2）队列/任务容量和满载策略，（3）取消请求与实际停止/清理的可观察分离，（4）关闭等待截止及遗留资源责任，（5）Windows/POSIX Platform封装范围。确认后同步正式契约，再实施ENG-04/ENG-05。

### 2026-11-08 · DEC-06 · 认领与调查

- 记录类型：认领/调查/待确认。
- 依赖与基线：DEC-03已完成；DEC-06不依赖DEC-04。现有Core仅提供组件生命周期骨架，没有Workspace、Runtime Registry、Session或Message领域对象。
- 调查范围：`docs/design/detail/03-core.md` 全部领域关系、Runtime描述/实例区分、Workspace/Session状态表、Core验收边界及接口契约的Session/Message要求；不创建未确认的公共ABI，不把同步Core生命周期误报为领域状态实现。
- 候选收敛：第一阶段不单独创建AgentRun，除非后续出现独立查询/关闭责任；RuntimeDescription与RuntimeInstance分离，实例以`runtime_id`和`connection_generation`识别；Session必须绑定Workspace和Runtime代次；默认只允许Idle创建turn，Active并发需能力和契约明确；未知内容块拒绝，不静默转Text；普通turn结束回Idle，连接失效为RuntimeUnavailable，会话上下文中断为Interrupted，显式关闭进入Closing后才Closed。
- 必须确认：上述候选涉及公共状态和消费者行为，项目负责人需确认（1）AgentRun是否保留独立实体，（2）Active是否允许并发turn及能力条件，（3）Session初始化/恢复/关闭的外部成功边界，（4）未知ContentBlock拒绝还是受限保留，（5）Runtime重连时旧Session绑定失效或允许恢复的规则。未确认前不实现APP-01/APP-02/APP-03/APP-04。
- 未实现/未验证：未新增Core代码或空模块；未进行Runtime、持久化、权限和消息流实现。DEC-06进入待确认，不标记完成。
- 下一步：等待领域公共语义确认；在DEC-06确认前，DEC-07/DEC-08/APP-01及其后续领域任务按硬依赖保持未开始。

### 2026-11-08 · DEC-04/DEC-06 · Pi与Autorail参考调查

- 记录类型：外部实现调查/决策输入，不是实现完成。
- Autorail证据：`D:\workspace-ai\autorail\docs\design\native-multi-agent\03-architecture.md` §4采用“每个聊天一个引擎子进程”；退出顺序为停止新请求、取消待答交互、关闭stdin并等待有限宽限期，超时才终止进程树；`crates/agents/src/session.rs`使用原子`disposing/closed`、有界`mpsc::sync_channel(1)`回复等待、显式`begin_dispose`、有限等待后kill；`crates/agents/src/process.rs`将stdin、stderr、wait拆成独立线程并维护退出/管道关闭事实。该实现支持Aether候选的显式状态、关联ID、晚到响应丢弃和有限关闭，但它是Rust/Autorail实现，不能直接作为Aether C17依赖或已批准库。
- Pi证据：`D:\workspace-ai\pi\README.md`说明RPC模式是正式控制入口；Pi源码中`prompt`先检查当前回合空闲，发送`prompt`后由`agent_start/agent_settled`报告运行边界；`abort`是显式停止命令；会话通过`sessionFile`和历史恢复；Pi没有内建权限沙箱，不能把其默认权限模型当作Aether权限合同。当前Pi仓库的完整队列/关闭细节由RPC会话和引擎负责，Aether只能复用外部事实，不假设能控制Pi内部所有工具执行。
- 形成候选：DEC-04采用“单一领域状态拥有者 + 有界事实/回复通道 + 显式取消 + 有限优雅关闭后再强制终止 + close-complete后释放回调上下文”；不锁定线程库、固定线程数或Pi内部实现。DEC-06暂不建立独立AgentRun；Session默认单回合，只有Runtime能力明确支持并发才允许；普通回合结束回Idle；连接/进程退出进入RuntimeUnavailable或Closed的明确分支；旧会话通过Runtime真实session locator恢复，不把本地历史等同外部恢复；未知内容块拒绝或显式Unsupported，不转Text。
- 未解决：以上是参考证据和候选，不是Aether重大决策批准。DEC-04仍待确认；DEC-06仍待确认；没有新增Core公共ABI、Runtime适配器或Pi依赖。

### 2026-11-08 · DEC-04/DEC-06 · 正式收敛与交接

- 记录类型：用户确认后的决策收敛/完成审查/交接。
- 用户指定参考：继续参考 `D:\workspace-ai\autorail` 与 `D:\workspace-ai\pi`。调查结果已转入 ADR 0004 和正式架构/接口契约；没有复制Rust实现、没有引入Pi依赖、没有宣称控制Pi内部权限。
- DEC-04完成边界：单一逻辑状态拥有者；IO/工作线程通过有界事实交接；取消受理、底层停止、资源关闭和close-complete分离；先有限优雅关闭，随后才可按已批准策略强制终止；UI不等待Runtime或Join。具体物理线程、平台封装、队列数值仍由ENG/DEC-11实测。
- DEC-06完成边界：Runtime描述/实例分离；`runtime_id + connection_generation`；不建立独立AgentRun；Session默认单回合，能力明确时才允许并发；普通回合结束回Idle；真实session locator才代表外部恢复；未知ContentBlock不转Text。具体领域代码仍由APP-01至APP-04实现。
- 正式文件：`docs/adr/0004-execution-and-session-boundaries.md`、`docs/ARCHITECTURE.md` §5、`docs/INTERFACE_CONTRACTS.md` §10。
- 下一任务：DEC-05已认领进行中。范围限定为Backend RequestRecord与Event/OpenView交接语义；不实现Runtime、UI或Core领域对象，不冻结具体异步库。

### 2026-11-08 · DEC-05 · 认领与范围

- 记录类型：认领/实施范围。
- 依赖与基线：DEC-03、DEC-04已完成；ADR-0004和接口契约§10已生效。现有ENG-12仅为同步8槽本地记录，不能代替DEC-05的异步请求、事件订阅和退订合同。
- 调查范围：`docs/design/detail/00-contract-baseline.md` §3–4、`docs/design/detail/02-backend.md`、`docs/design/detail/01-frontend.md`及现有Backend请求代码；只收敛请求/事件公共语义，不实现Runtime、UI或Core领域对象。
- 候选规则：Backend是请求终态唯一裁决者；受理成功与业务完成分离；取消请求只设置取消事实，实际Cancelled需底层确认；deadline先由同一拥有者检查并裁决；迟到结果只更新执行/清理事实，不改已提交终态；每次OpenView原子登记订阅并返回快照、revision、subscription_id和sequence基线；队列满/gap使视图ResyncRequired；Unsubscribe后不启动新回调，close-complete后释放回调上下文。
- 待确认验收：需列出受理/完成/取消/deadline竞争的确定顺序、RequestRecord查询保留期、事件sequence作用域、快照与增量交接、队列满策略、回调线程/重入规则和退订close-complete保证。完成前不扩展APP-06/APP-07/APP-08公共ABI。

### 2026-11-08 · DEC-05 · Pi/OMP请求事件参考

- 记录类型：外部实现调查/决策输入。
- OMP证据：`D:\workspace-ai\oh-my-pi\sdk\python\omp-rpc\README.md` 将 `prompt` 的响应确认与后续 `prompt_result` 终态分开；`session_settled` 只在后台任务和队列都排空后表示会话真正稳定；`prompt_and_wait` 按自己的request ID等待，不能被其他回合的迟到`agent_end`提前结束。`D:\workspace-ai\oh-my-pi\sdk\go\omp-rpc\client.go` 以request ID关联响应，关闭取消在途Host调用、关闭stdin并有界等待/终止进程；`Frames`保留未消费通知，连接关闭后再排空。`frame.go`严格校验分片序列，坏序列关闭连接。`wire.go`定义`prompt`受理、`prompt_result`完成、`abort`、`session_settled`、steering/follow-up队列和`isSettled`。
- Pi对照：Pi/Autorail的成熟共同点是“受理确认不等于完成”“按请求ID关联”“回合结束与会话真正settled分离”“取消可观察但不伪称底层立即停止”“关闭需先停止输入再有限收尾”。Aether采用这些语义，但不复制其语言、协议字段或无界Frames实现。
- DEC-05候选收敛：请求ID在Backend实例代次内唯一；受理返回request_id但不发布完成结论；每个受理请求最多一个逻辑RequestCompleted；完成/失败/取消/deadline竞争回同一状态拥有者，先检查deadline，再按有效事实顺序裁决；迟到事实不改终态，只更新执行/清理状态。事件sequence仅在单订阅内递增，revision表达领域对象版本；OpenView原子返回快照、base_revision、subscription_id、sequence基线；队列满或sequence缺口进入ResyncRequired；Unsubscribe关闭入口后不启动新回调，已有回调退出后发送一次close-complete。
- 未解决：RequestRecord终态保留期、队列/快照容量、事件Schema版本、回调线程/重入和具体deadline数值仍需DEC-11/正式API任务确认；不把Pi/OMP协议直接暴露给Aether Frontend。

### 2026-11-08 · DEC-05 · 待确认交接

- 记录类型：候选决策完成/待确认。
- 正式文件：新增 `docs/adr/0005-request-event-handoff.md`；同步 `docs/INTERFACE_CONTRACTS.md` §4.3；保留详细设计中的实现算法，不将Pi/OMP字段复制为Aether ABI。
- 候选规则：受理与完成分离；Backend单一终态裁决；按Backend实例代次内request_id关联；deadline先检查；迟到事实只补充执行/清理/保存；OpenView原子快照握手；单订阅sequence；满载/gap进入ResyncRequired；Unsubscribe关闭入口，close-complete后释放回调上下文。
- Pi/OMP参考：OMP的`prompt_result`、`session_settled`、request ID等待、严格chunk校验和有界关闭；Pi的prompt/abort与单回合边界。参考只用于语义证据，Aether不引入其协议、语言运行时或无界Frames缓存。
- 待确认：RequestRecord保留期、输入/事实/快照/订阅容量、事件Schema版本/时间基准、回调线程与重入、deadline默认值和控制请求完成语义。DEC-05转待确认，APP-06/07/08公共实现保持未开始。

### 2026-11-08 · DEC-07 · 权限调查/待确认

- 记录类型：认领/调查/待确认。
- 设计基线：`docs/design/detail/03-core.md` §7、`docs/design/detail/06-platform-execution.md` §7、`docs/ARCHITECTURE.md` §6；权限策略与实际执行检查必须分离，Aether不能把UI隐藏、Runtime名称或子进程边界当授权/沙箱。
- Pi证据：Pi官方README明确默认继承启动进程权限，没有内建文件、进程、网络或凭据限制；其Containerization文档区分整进程隔离和仅工具隔离，并警告挂载目录、环境变量、凭据目录及网络暴露决定真实边界。该证据支持Aether必须显示Runtime控制缺口，不得宣称Pi内部行为受Aether权限拦截。
- OMP证据：OMP文档/代码存在工具确认、Host Tool取消和运行环境能力，但成熟RPC客户端的确认只覆盖暴露给Host/Adapter的调用；不能据此推断任意Runtime内部Shell、文件或网络操作均受Aether控制。未知、未暴露或无法复核目标必须拒绝或明确Unsupported。
- Aether候选：Workspace/Session/Runtime/Tool组合范围；Deny > Ask > Allow，Inherit仅继续查找；Ask绑定不可变目标摘要、policy_revision、Runtime generation、期限和一次性nonce；执行前重查，执行拥有者原子消费一次；新Deny、代次变化、过期、撤销和关闭均使旧批准失效；读与写/删除分别授权；路径不能只用字符串前缀防越界，需评估符号链接/重解析点和TOCTOU。
- 待确认：项目负责人需确认策略继承/冲突、一次授权期限与无人响应、可控Runtime权限请求映射、路径强制机制、借用/受管进程环境边界和无法控制Runtime时的默认产品行为。DEC-07不实现权限代码，不宣称Pi/OMP提供沙箱。

### 2026-11-08 · DEC-08 · 数据与配置调查/待确认

- 记录类型：认领/调查/待确认。
- 设计基线：`docs/design/detail/05-data-config.md`、`docs/design/05-infrastructure-platform.md`、`docs/INTERFACE_CONTRACTS.md` §8、§12；当前Aether没有Store、配置、迁移、Secret Store或数据目录实现，未创建空模块。
- Pi证据：Pi把会话作为按工作目录分桶的版本化JSONL文件，自动保存、可继续/恢复/分支；文档明确历史会话与Prompt History分离，`--no-session`是显式易失模式。Session格式带版本、稳定ID、parent/leaf关系和迁移；持久化设计强调原子发布/损坏或旧版本处理，真实会话恢复依赖外部session文件而不是UI历史。Pi凭据与设置是独立配置边界，秘密不应混入普通会话记录。
- OMP证据：OMP Session文档采用版本化JSONL、cwd编码目录、blob store与独立history索引；Open记录保留未知字段以支持兼容，session文件、索引和运行时状态分离。其实现还展示原子生成数据替换、失败恢复、有限输出和显式保留/淘汰策略。Aether只吸收“版本/迁移/原子发布/独立秘密引用/执行与保存分离”的语义，不复制Node/Bun/Rust实现或默认选择JSONL/SQLite。
- Aether候选：Core拥有内存领域事实，Backend协调Store提交；Store只报告保存事实。记录分离Workspace、Runtime配置引用、Session外部关联、结构化Message/Block、execution_marker、config_entry、工具配置和schema_meta；临时授权不落盘，秘密只保存secret_ref。保存采用expected_revision乐观冲突，失败不提升saved_revision；外部副作用成功而保存失败分别报告，不盲目重放。迁移读取schema_version、加互斥、逐版本验证，失败不清空/重建；崩溃在途只恢复Unknown/需核实，不自动重发，外部Resume必须经真实Adapter验证。
- 待确认：负责人需确认本地Store选型与许可证/三平台能力、写入拥有者与事务边界、Session/Message保存时点、迁移备份/回滚、配置作用域/优先级/生效时点、系统Secret Store不可用时的行为、附件与用户原文件删除边界。DEC-08不标记完成，不实现DATA-01至DATA-04。

### 2026-11-08 · DEC-10 · 日志与诊断调查/待确认

- 记录类型：认领/调查/待确认。
- 设计基线：`docs/design/detail/07-observability.md`、`docs/INTERFACE_CONTRACTS.md` §13、`docs/CODING_STANDARDS.md` §4；当前Aether无TraceContext、Logger、日志文件、轮转或诊断Query实现，未创建空模块。
- 参考边界：Pi和OMP将会话、运行状态、错误与输出诊断分开，支持有界/截断提示、请求或会话关联；Autorail明确使用分层tracing、子进程退出和错误摘要脱敏。它们的库、格式和内部字段不直接成为Aether契约；Pi/OMP不证明Aether可见第三方Runtime内部trace。
- Aether候选：显式值型TraceContext，独立root/child span，跨队列/回调按值复制；结构化记录字段含module/component/layer/operation/event/trace/span/result/duration/error_code及适用业务ID；业务事件与日志分离；有效等级CLI > ENV > persisted > INFO；先判断阈值再构造昂贵字段；单writer、有界记录/队列/文件/总量/保留期，失败递增可查询健康/丢弃事实，不递归、不改变业务结果；Backend按trace和operation/layer/component/level有界查询，Frontend不读文件。
- 脱敏边界：不写API Key、Token、密码、Authorization/Cookie、完整Prompt/模型输出、工具参数正文、完整敏感路径或未经评估哈希；控制字符转义；Runtime不支持传播时只记录Aether本地调用和实例/连接作用域映射。
- 待确认：负责人需确认Trace ID编码/唯一性及生成失败、记录编码、输出目录权限、单条/队列/文件/总量容量、轮转与保留、级别覆盖参数、查询授权和关闭截止。DEC-10不标记完成，不实现ENG-08/ENG-09/APP-11。

### 2026-11-08 · DEC-10 · Pi/OMP/Autorail观测参考

- 记录类型：外部实现调查/决策输入。
- Autorail证据：`D:\workspace-ai\autorail\docs\design\native-multi-agent\06-logging.md`采用独立observability模块、按日文件轮转保留14个、固定时区时间戳、运行时级别切换、受控tail读取和`op{id,at}`操作span；`crates/observability/src/op.rs`用进程内原子编号和单调耗时，完成行区分成功/失败。其实现是Rust/tracing，不直接迁移到Aether C17。
- Pi/OMP证据：Pi提供可选TelemetrySpan、父span显式传递、请求/轮询/工具/运行汇总等无内容或有限属性，取消保持明确状态；OMP使用结构化logger、有限诊断/输出、tool和agent span以及可选Telemetry，强调状态/事件不依赖解析日志。两者都不证明第三方Runtime内部trace可见。
- 形成候选：Aether独立TraceContext/Operation值对象，root由入口创建，child由真实边界派生；跨任务/回调复制，不用全局trace或线程ID；记录结构化且有界，优先关联ID、错误码、状态、大小、耗时，默认不记录正文/凭据；阈值过滤前跳过昂贵字段；单writer和有限队列/文件/总量，输出故障通过health/drop计数暴露，不递归、不影响业务结果；Backend提供按trace和operation/layer/component/level的有界查询，Frontend不读日志文件。
- 限制与风险：Autorail的14天、256KiB tail、300行等属于其产品实测，不直接成为Aether容量；Pi/OMP的Telemtry/Logger库不引入Aether依赖。Aether必须独立确认ID编码、文件/队列容量、轮转、权限、脱敏和关闭截止。
- 未解决：DEC-10仍待确认；不实现ENG-08/ENG-09或诊断UI，不宣称本仓库已有追踪链路。

### 2026-11-08 · DEC-09 · UI框架与循环桥接调查/待确认

- 记录类型：认领/调查/待确认。
- 设计基线：`docs/design/detail/01-frontend.md`、`docs/design/06-delivery.md` P2、`docs/ARCHITECTURE.md` §2/§5；当前Aether只有C17桌面骨架，无UI库、窗口、Backend Client或UI Queue。
- LumaDesk证据：`D:\workspace-ai\desk-dev\LumaDesk`使用Rust 2024 + `gpui-kit = 0.9.0`及LumaKit路径依赖；UI实体订阅输入/状态变化并调用`cx.notify`，后台任务通过线程/通道或poll回到UI，关闭前检查ChatSession与picker，实际功能依赖其Rust/LumaKit边界。它不能直接成为Aether C17依赖；许可证/三平台C绑定需单独核实。
- UI 仅投递意图，后台结果回 UI，状态服务与 UI 分离；窗口关闭由组合根协调。
- Aether候选：Frontend只依赖Backend DTO/Event；UI线程独占VM/控件；Backend Client持receiver_id/view_generation和独立callback context；后台结果复制后入有界UI Queue；OpenView快照与事件按base_revision/sequence安装；关闭先使receiver失效、退订、释放队列载荷，close-complete后才释放context；UI不等待Runtime/IO/Join。真实框架需提供C17绑定、后台投递、中文输入、焦点、高DPI、可访问性和销毁回调能力。
- 平台/许可缺口：当前未批准NAppGUI、GPUI、GTK、SDL或其他UI库；未验证Windows/macOS/Linux窗口与输入矩阵，也未选定最低OS/编译器、渲染后端、打包许可或C ABI策略。
- 验证矩阵：最小真实窗口提交一个Backend Command/Query/Event；后台操作不阻塞UI；中文输入/焦点/高DPI/键盘可访问性；快速切页/窗口销毁后的晚到事件；关闭截止、无悬空回调和借用Runtime不被误杀。DEC-09保持待确认，不实现UI代码。

### 2026-11-08 · ENG-04 · 认领与实施范围

- 记录类型：认领/实施计划。
- 依赖与基线：ENG-03、DEC-04已完成；当前Foundation/Core/Backend无Platform target，桌面入口仅验证Core生命周期。
- 实施范围：按代码落位规划新增 `include/aether/platform/platform.h`、`src/platform/platform.c`、`tests/platform/platform_smoke.c`，建立 `aether_platform` target。提供单调纳秒/墙钟毫秒快照、UTF-8借用输入复制为拥有型不透明路径、当前目录读取及配套释放；Windows使用Platform源内UTF-16/UTF-8边界转换，非Windows使用C/POSIX平台实现。
- 合同边界：路径对象只保证输入编码、长度、复制和生命周期，不宣称路径权限、符号链接隔离、TOCTOU防护或沙箱；当前目录是平台事实，不自动授予访问权限。时钟快照调用同步、输出由调用方提供或由Platform拥有并释放；不创建线程、不保存调用方临时指针。
- 设计与场景：`docs/design/detail/06-platform-execution.md` §5–7、EXEC-07相关基础；覆盖空/非法UTF-8、Unicode路径复制、当前目录、时钟读取、重复释放/NULL安全和MSVC/Clang编译。
- 下一步：实现后执行Windows MSVC构建、CTest、质量检查及独立平台烟测；macOS/Linux仍只做源码可移植性检查，不能宣称运行验证。

### 2026-11-08 · ENG-04 · 完成

- 记录类型：实现/验证/完成。
- 实际变更：`include/aether/platform/platform.h`、`src/platform/platform.c`、`tests/platform/platform_smoke.c`；CMake新增`aether_platform` target和`aether_platform_smoke`测试，Platform仅依赖Foundation。
- 行为：Windows使用QueryPerformanceCounter/Frequency安全分解换算单调纳秒，GetSystemTimeAsFileTime提供墙钟毫秒，GetCurrentDirectoryA读取当前目录；非Windows使用CLOCK_MONOTONIC/gettimeofday/getcwd。UTF-8路径输入先校验再复制为Platform拥有的NUL终止缓冲区，destroy支持NULL。
- 实际验证：`scripts\\build-msvc.bat --clean`配置/构建23步，CTest 5/5通过，质量检查24个源码文件通过，桌面入口输出`Aether desktop skeleton ready.`；MSVC与Zig Clang直接Platform smoke均退出0；首次Clang烟测发现性能计数器整数溢出，已改为整秒+余数换算后重跑通过；`git diff --check`通过。
- 文件规模/例外：platform.h 34行，platform.c 174行，platform_smoke.c 39行；均低于300行职责审查和500行上限。质量检查无超过100列错误，无行宽例外。
- 安全/未验证：路径对象不提供权限、符号链接/TOCTOU防护或沙箱；未验证macOS/Linux运行、动态内存工具和路径访问策略。ENG-04只交付基础平台值与资源边界。
- 交接：ENG-05仍需DEC-11；下一可推进决策为DEC-11或依赖满足的其他调查任务。

### 2026-11-08 · DEC-11 · 容量基线调查/待确认

- 记录类型：认领/调查/待确认。
- 设计范围：输入/结构块、RequestRecord/终态保留、事实/订阅/UI队列、快照/分页、日志记录/文件/查询、Process管道、关闭截止；来源为DEC-05/07/08/10、详细设计及ENG-04实际Platform能力。
- 现有Aether实测/合同基线：错误消息160字节；Backend同步请求记录8槽；Platform当前目录缓冲4096字节；其余业务输入、事件、快照、日志和关闭容量尚未实现，不能把这些值泛化为产品容量。
- Pi/OMP证据：OMP v2单帧1 MiB、重组帧64 MiB、历史页256、Autorail读取尾部/协议帧64 MiB、日志日轮转14文件且读取最多300行/256 KiB；这些是参考实现的实测/协议约束，不是Aether批准值。OMP严格校验分片顺序/长度，坏帧关闭；Pi/OMP将输出截断并保留可追踪提示，成熟实现均区分回合产出与会话settled。
- Autorail/其他证据：Autorail Terminal队列256、stderr tail 64 KiB/summary 2 KiB，退出/回调使用有限等待；其具体数值不直接迁移。Aether必须按业务数据、平台、内存和真实负载重新测量。
- Aether候选基线：所有值用条目+字节双限；关键完成/权限/控制状态独立可查询；普通Delta可聚合/采样但必须标识不完整；输入超限同步拒绝，队列满显式拒绝或ResyncRequired，日志满增drop/health，不阻塞UI；关闭截止后保留资源责任，不释放活跃回调。容量测试使用确定性时钟、受控Provider/本地进程/临时Store/日志目录，禁止sleep碰运气。
- 待确认：项目负责人需确认初始数值及内存预算、RequestRecord终态保留期、消息/附件/快照/分页上限、订阅/UI/日志队列策略、单条/文件/总日志保留、Process管道与关闭截止。DEC-11不标记完成；ENG-05/ENG-09必须依此确认后实现。

### 2026-11-08 · ENG-04 · 回归认领

- 发现与复现：真实临时中文目录下旧平台程序输出`cwd_status=1`；旧Windows墙钟输出13438572307288，而同进程Unix毫秒为1794098707000，存在1601/1970纪元偏差。
- 范围：修复Windows宽字符路径查询和Unix纪元、路径嵌入NUL/长度检查、失败输出；补齐临时目录及用户数据目录查询和不透明资源释放合同。按common/windows/posix拆分，不添加业务文件授权或沙箱。
- 旧完成记录不足：Unicode字节复制不等于真实Unicode目录查询；未覆盖系统目录和分配失败；原报告的文件行数与重复释放描述不作为本轮证据。
- DEC-11：前置DEC-05/08/10仍待确认，容量只能提前调查；新ADR-0006纠正为提议，不启动ENG-05，不将用户指定参考实现写成数值批准。

### 2026-11-08 · ENG-04 · 回归修复完成

- 变更：删除`src/platform/platform.c`聚合源，拆成common路径值、windows时钟/路径、posix时钟/路径及internal私有头；公开头明确Unix毫秒、单调时间、错误输出、借用/释放、线程兼容及阻塞性；新增TEMP/USER_DATA OS目录，不创建产品数据目录。
- Windows：GetCurrentDirectoryW/GetTempPathW/SHGetKnownFolderPath转严格UTF-8；墙钟从FILETIME扣除Unix纪元；QPC按整秒+有限余数换算，检查范围。路径输入拒绝空值、非法编码、嵌入NUL及size_t溢出；一次分配内同时持有对象和内容，回滚不留半对象。
- 真场景失败前/成功后：旧版真实中文目录查询返回InvalidArgument；修复版独立Clang程序在中文+非BMP临时目录输出完整UTF-8 cwd，墙钟1794099355355与Unix秒换算1794099355000同属1970纪元，退出0。MSVC真实目录回归创建/切换/恢复/删除中文+非BMP目录，并与OS TEMP/LocalAppData结果比较，通过。
- Windows验证：`scripts\build-msvc.bat`配置/严格编译、CTest 7/7、32个源码文件质量检查、桌面入口通过；独立Zig Clang严格编译及Windows目录回归通过。测试专用allocator替换仅编入独立测试target，覆盖每个路径分配点OOM与清零输出、分配/释放净计数为0；生产无注入开关。
- Linux验证：WSL Ubuntu `cc`严格C17编译并运行Platform smoke（实际cwd、Unix毫秒、单调差值）；POSIX目录回归验证XDG/HOME/TMPDIR选择、真实中文目录、删除cwd后NotFound；ASan/UBSan分配失败回滚退出0；`cc -fanalyzer -fsyntax-only`无诊断。这只验证Platform，不是Linux完整项目/桌面验收。macOS未运行。
- 工具缺口：Zig Clang Static Analyzer尝试报告FileNotFound，未当作分析成功；Windows MSVC Debug EXE在未注入CRT路径的独立环境退出53，现有setup脚本环境下CTest通过，独立场景使用Clang产物；不宣称Debug产物可直接分发。
- 文件规模：CMakeLists 350行，职责是当前targets及测试装配，已审查无业务逻辑；platform.h 70、common/path.c 71、internal/path_internal.h 17、windows/clock.c 48、windows/path.c 126、posix/clock.c 32、posix/path.c 135；platform_smoke.c 82、windows_path_test.c 93、posix_path_test.c 77、allocation_test.c 78。均小于500行，无C行宽例外。
- 文档：README测试数量/Platform验证范围、接口规范§15、代码落位和ADR索引同步；受影响Markdown本地链接检查无缺失。
- 后续门槛：ADR-0006仅提议，DEC-11依赖DEC-05/08/10尚未齐；ENG-05保持未开始，不把参考授权转换为容量/安全策略批准，不提前实现缺前置的执行器。

### 2026-11-08 · DEC-05 · 按Pi/OMP实际实现完成语义决策

- 用户要求：在请求竞争选择问题上指定参考Pi/OMP，不重复询问抽象选项。直接核对本机Pi RpcClient/Agent生命周期，OMP RpcPromptResults/session-settle和Rust/Go客户端；未安装参考项目依赖、未修改参考仓库。
- 纠正旧证据：此前记录把Autorail的Pi适配器代码写成Pi源码依据，不能据此断言Pi也有OMP的prompt_result；本轮明确Pi当前等待agent_settled，OMP按本请求prompt_result并独立报告session_settled。Pi/OMP不是同一协议或相同超时实现。
- 实际场景：Bun导入Pi真实RpcClient，测试专用可控timer触发waitForIdle超时，随后接收agent_settled使新等待成功；不启动模型/CLI，不发送abort。临时脚本使用类型化测试边界，完成后删除。
- OMP验证：`uv run --no-project python -c ... unittest ...`仅运行官方SDK五个用例（忽略旧回合直到自身结果、本地prompt、事件过滤不阻止完成、后台工作使settled晚于yield、受理后失败），5/5通过（0.654秒）。其fake server仅验证真实SDK客户端，不是Aether Adapter或真实Runtime验收。
- Aether决策：客户端等待超时只撤销等待、不自动改业务终态；显式单调业务deadline由Backend拥有者先检查，处理时已到期则TimedOut，迟到成功留在execution事实。此优先规则来自Aether既有设计，不虚称Pi/OMP原样规则。取消、一次终态、早到响应、OpenView原子握手、单订阅sequence/健康、非UI串行回调及close-complete等统一正式维护于接口契约§4.4/§10.4，并给出九项可判定顺序示例。
- 保留与数值：由limits定义终态保留期限，回收仍需引用全解除；未批准具体时长/队列数值。DEC-05为语义决策完成；DEC-11仍依赖DEC-08/10，ENG-05未开始；ENG-12 V1未改行为，不以已有同步记录冒充异步合同实现。
- 文档：ADR-0005置已接受，Backend/Frontend/shared基线链接迁往正式合同，移除共享设计重复状态表，任务/ADR索引同步；无C/API符号变更，无新增永久测试。
- 完成检查：受影响Markdown本地链接和标题锚点自动检查无缺失；本次无C源码、CMake或平台行为变化，不重复运行无关骨架构建；Pi真实客户端可控场景及OMP五个官方SDK行为测试作为本次调查运行证据，不把它们当Aether异步实现证明。

### 2026-11-08 · APP-01 · 认领与合同

- 依赖：ENG-03/DEC-06已完成。Core Registry维护Provider描述、Runtime实例代次和借用关系，不执行进程/协议/业务；capacity由构造者显式传入，不批准全局默认。
- 设计：不透明Registry/RuntimeRef；Provider身份由Registry生成并复制UTF-8名称/版本；Runtime绑定Provider、generation和已知能力快照，登记不等于Ready。新事实只接受当前generation；重连须递增generation并使旧ref失效；持有者仍可安全释放旧ref。
- 生命周期：begin_unregister阻止新借用，保留Closing快照；finish_unregister仅refs=0可移除。Provider在仍有Runtime时不可移除；Registry在有借用时不可销毁。查询为独立快照/复制输出，Ref通过配套release清空指针；无回调/线程/IO，调用者串行化同一Registry，销毁不杀外部Runtime。
- 文件：`include/aether/core/runtime_registry.h`，`src/core/runtime/`及私有头，`tests/core/`；aether_core继续仅链接Foundation。Provider执行函数表待真实RUN-01需求发布，不预建假操作。

### 2026-11-08 · APP-01 · 完成

### 2026-11-08 · APP-06 · inproc类型化Backend Client完成

- 新增`include/aether/backend/client.h`、`src/backend/client.c`和`tests/backend/client_test.c`。Client借用Backend，调用方负责串行化并保证Backend寿命；Client不持有输入payload、不创建UI/Runtime/IO线程。
- DTO为独立`AetherBackendClientRequest`，不暴露Backend内部记录；状态和结果显式映射，非法终态组合在Client边界拒绝，查询输出失败清零，释放通过Client转发到Backend。
- 范围严格限定当前同步V1本地请求记录；没有冒充异步Command/Query/Event、RequestContext、OpenView、deadline、取消底层工作或Runtime执行。
- Windows验证：`call scripts\\msvc-env.bat`；CMake Debug配置；`cmake --build build\\msvc --target aether_backend_client_test -j 6`；`ctest --test-dir build\\msvc -R aether_backend_client_test --output-on-failure`通过。
- 内容：Registry显式配置容量、Provider名称/版本复制与类型ID、Runtime实例代次与known/supported能力、状态快照、重连防旧事实/引用、共享引用及两阶段注销。begin_unregister关闭借用入口；finish只在refs=0移除；Provider不能在Runtime存在时移除；Registry不能在Ref存在时释放。未接通进程、协议、Adapter、Session、UI或持久化，不把登记Ready当外部握手。
- 文件/依赖：公开`include/aether/core/runtime_registry.h`；私有`src/core/internal/runtime_registry_internal.h`；`src/core/runtime/{registry,runtime,reference}.c`；两个`tests/core/runtime_registry_*test.c`。aether_core仍仅链接Foundation，私有include不传给消费者。README、接口规范§16、Core详细设计及落位规划同步；既有调用方不变，无兼容别名。
- Windows：`scripts\build-msvc.bat`严格MSVC编译、CTest 9/9、39源码文件质量检查及桌面入口通过。Zig Clang严格C17编译并运行`--smoke`：两个Runtime共享Provider，一实例双Ref阻止注销/销毁，重连拒绝旧generation/旧Ref，逐个释放后注销，复用槽位不复用ID，另一Runtime仍Ready，最后Provider/Registry释放完成，退出0。
- Linux：WSL Ubuntu严格cc编译实际Registry场景及test-only allocator替换版本，ASan/UBSan两程序都运行通过；覆盖Registry对象/Provider数组/Runtime数组/Ref每个分配点失败，无半公开输出、净持有分配数0；`cc -fanalyzer -fsyntax-only`无诊断。临时脚本/二进制清理，不修改用户Pi/OMP/Autorail仓库。
- 回归：注册不等于可借用、空/非法UTF-8/NUL/容量溢出、同名Provider与跨Registry隔离、能力不能supported超known、重复事实revision不增长、Unavailable不能新借用、Closing不能重连/更新或新借用、旧代次不覆盖、旧Ref可安全release、重复release清NULL、未知ID输出清零。两个引用模拟不同消费者，无悬空引用/共享实例误杀。
- 文件规模：CMakeLists 387行，仅target/测试装配且小于500，已审查；runtime_registry.h 110，internal头37，registry.c 165，runtime.c 159，reference.c 67，行为测试179、分配测试104；新增手写C均小于300。存在81–84列目标提示但无超过100列或特殊例外。
- 未验证：macOS；Linux完整CMake/桌面；真正Provider执行、Session关系回调或Runtime IO。Foundation ID耗尽/持久唯一性仍沿D-ID后续边界；没有声明全局持久ID。APP-01范围内无未完成项，APP-02仍需DEC-07。


### 2026-11-08 · APP-02 · Workspace与Agent配置领域完成

- 新增`include/aether/core/workspace.h`、`src/core/workspace.c`和`tests/core/workspace_test.c`。Core拥有独立Workspace/AgentConfig内存事实；Workspace保存有界UTF-8显示名/root_path、revision和Open/Closing/Closed状态，AgentConfig保存显示名/provider_id/model与revision。
- Create复制输入，失败输出清零；Query返回值快照；Update使用expected_revision，冲突拒绝且不覆盖；Workspace关闭分为begin/finish；Agent配置模型更新递增revision，删除明确释放登记。容量显式传入，无全局表、IO、Store、Runtime、Session或UI依赖。
- 安全边界：root_path只是领域引用，不授予访问权限；Agent配置不是Runtime进程别名；没有把配置变化静默应用到既有Session，因为Session尚未实现。
- Windows验证：`call scripts\\msvc-env.bat`；`cmake --build build\\msvc --target aether_workspace_test -j 6`；单测通过；完整CTest 11/11通过。
- 文件规模：`workspace.h` 107行、`workspace.c` 341行、`workspace_test.c` 78行；workspace.c超过300行但职责单一为Workspace/Agent内存领域注册表，低于500行，无行宽例外。

### 2026-11-08 · APP-02 · 回归修复与完整CTest

- 修复Workspace实现的容量乘法溢出校验、公共头`stddef.h`依赖和编辑残留；Workspace/Agent测试重新编译并通过。
- Windows完整CTest重新运行，11/11通过，包含Trace、Registry、Platform、Backend、Backend Client、Core和Workspace测试。

### 2026-11-08 · APP-05 · Permission策略与授权范围完成

- 新增`include/aether/core/permission.h`、`src/core/permission.c`和`tests/core/permission_test.c`。PermissionRegistry按Workspace隔离策略，支持`yolo`、`write`、`always-ask`、`always-ask-cached`；默认未配置策略不自动批准。
- 规则：yolo允许全部等级，write允许read/write，always-ask-cached对read无目标记忆时允许、write/exec建立Ask；Ask答复只能消费一次，remember只缓存Allow，policy revision变化使旧缓存不命中，revoke显式清除记录。
- 这是Core领域求值和有限批准记录，不是OS沙箱、路径安全、Runtime原生权限桥接或持久化；没有UI对话框，不把Ask伪造为Allow，不保存秘密。
- Windows验证：`call scripts\\msvc-env.bat`；`cmake --build build\\msvc --target aether_permission_test -j 6`；Permission测试通过；完整CTest 14/14通过。

### 2026-11-08 · APP-03 · Session状态拥有者完成

- 新增`include/aether/core/session.h`、`src/core/session.c`和`tests/core/session_test.c`。SessionRegistry借用Workspace/Runtime registry，不拥有其资源；创建时校验Workspace Open、AgentConfig存在、Runtime generation匹配且Runtime Ready，复制关联和Agent revision。
- 实现Created→Idle→Active→Idle、RuntimeUnavailable、Interrupted、Closing→Closed；Active只允许一个在途turn，Interrupted清理active turn但禁止重新StartTurn，关闭不复活Session。所有查询返回值快照，失败清零，未知ID明确NotFound。
- 不实现Message、Store、Backend RequestRecord、Runtime IO、持久化、恢复协议或权限执行；Session状态不复制Backend请求终态。
- Windows验证：`call scripts\\msvc-env.bat`；`cmake --build build\\msvc --target aether_session_test -j 6`；Session测试通过；完整CTest 12/12通过。
- 文件规模：`session.h` 111行、`session.c` 319行、`session_test.c` 76行；session.c超过300行但职责单一为Session状态注册表，低于500行，无行宽例外。

### 2026-11-08 · APP-04 · Message结构化增量完成

- 新增`include/aether/core/message.h`、`src/core/message.c`和`tests/core/message_test.c`。MessageRegistry借用SessionRegistry；创建仅接受存在且Idle的Session，快照复制Message ID/Session/role/state/revision/cursor/text。
- Text append要求连续cursor；重复同cursor幂等，跳跃cursor返回PROTOCOL_ERROR，过期cursor拒绝；replace要求expected_revision，所有内容变更先检查容量；Completed/Interrupted/Failed后拒绝晚到增量且重复finish不改终态。
- 当前实现明确只覆盖受限Text块，未伪装Image/File/ToolCall/ToolResult/StructuredData、持久化或Runtime协议归并；Session状态仍由APP-03拥有，Backend请求终态独立。
- Windows验证：`call scripts\\msvc-env.bat`；`cmake --build build\\msvc --target aether_message_test -j 6`；`ctest --test-dir build\\msvc -R aether_message_test --output-on-failure`通过。Message边界修复后测试通过。
- 文件规模：`message.h` 80行、`message.c` 205行、`message_test.c` 78行；均低于300/500行，无行宽例外。

### 2026-11-08 · DEC-07 · 真实审批门取证与安全提案

- 直接取证：Pi core/agent-session.ts工具调用钩子、extensions/runner.ts阻断、project-trust.ts无UI返回false；项目资源信任不是沙箱。OMP tools/approval.ts工具/用户deny优先、缺上下文always-ask但配置默认可为yolo；restrictedFolders每次prompt不是OS隔离。wrapper.ts对扩展修改后的参数重新求值，按实际参数审批，无UI无法满足审批则拒绝，非显式允许答复deny。
- 没有照搬：OMP允许会话/目录/跨会话缓存授权，Aether提案只单次批准；Pi默认用户权限不满足Aether最小权限保证。引用实现只用于证据，不自动批准权限扩大或未隔离模式。
- 新增ADR-0007（提议）：组合范围Deny>Ask>Allow/Inherit不授权、request/目标/代次/policy绑定nonce、有限有效期、最后检查点重查并原子消费、无UI/超时不执行、路径真实资源与TOCTOU审查、借用进程不可误杀、Runtime未暴露操作不得虚称受控，列九项威胁验收。
- 实际验证：uv运行OMP官方Python SDK三个审批交互用例（headless取消Ask使prompt结束、headless取消交互、确认/取消往返），3/3通过（0.087秒）；fake server只验证成熟客户端协议交互，不是Aether权限执行证明。源码/脚本/依赖未改，不重复构建无关骨架。
- DEC-07保持待确认：必须由负责人确认所需控制不可兑现时“默认拒绝”还是“逐实例显式未隔离运行”；不伪造批准。APP-02未开始；该安全策略确认后再迁正式合同并实现。ADR索引、任务状态同步，无新增手写代码文件。
- 文档检查：ADR-0007、ADR索引、决策任务表及执行记录共4份文档的16个本地Markdown链接目标存在，缺失0；本轮未改C源码、公共API或target依赖，无新增代码行宽/规模例外。

### 2026-11-08 · DEC-07 · 用户纠正授权体验方向

- 用户反馈：“为什么不能参考pi 和omp的做法要反复的需要我确认”“我现在再用的就是omp的感觉就特别好用”“我现在用omp 开发就没有授权”。此前把参考实现收窄为只能单次授权、再要求用户选择新增限制，是实施方向偏离，不是用户提供的信息不足。
- 修正ADR-0007：参考OMP模式化执行，普通调用不人为叠加审批；确需确认时支持按真实能力提供单次、会话、目标/目录记忆。撤回此前产品二选一，不再把它列作等待用户答复的阻塞。DEC-07恢复进行中，不伪造完整合同或功能完成。
- 源码复核：approval.ts模式等级、sessionApprovalScope、目录仅一层和多目标全覆盖；approval-cache.ts会话内存/跨会话存储及清除。OMP配置默认可为yolo；未读取当前用户实例配置，不断言具体生效项。本轮只修正文档，没有改产品代码、API或依赖，也没有新运行时验证。
- 同步Core详细设计§7、APP-05验收及任务入口，避免旧“只能一次授权”候选继续指导实现。ADR仍使用“提议”标准状态，不将方向纠正冒充完整安全合同已接受。
- 来源关系核实：OMP README明确声明fork of Pi/pi-mono；OMP coding-agent依赖自身@oh-my-pi/pi-agent-core与pi-ai，session/agent-session.ts实际导入；本机Pi对应使用@earendil-works包。共同来源不等于两个当前分支行为相同，后续以OMP实际行为为主要体验参考，Pi用于理解共同基础和差异。

### 2026-11-08 · 00决策组 · 优先收敛与DEC-07完成

- 用户要求继续任务且指出00仍未完成；本轮优先推进DEC-07至12，不跳到APP-02。APP-02委派在研究阶段暂停，确认无代码/接口改动。
- DEC-07：直接核对OMP18.18.0 approval.ts模式/显式拒绝/等级、wrapper.ts实际参数与会话记忆、approval-cache.ts目录一层及多目标匹配；采纳用户已明确的免反复授权体验，正式接口§11.1定义默认yolo、组合范围映射、单次/会话/目标批准与撤销、无UI/迟到答复、原生Runtime实际控制边界。架构§6、Core设计和验收同步；仅语义决策完成，APP-05/10和ENG-06仍须实现。
- 参考验证：uv运行OMP SDK的headless取消Ask、headless取消交互、确认/取消往返，3/3通过（0.090s）。它们启动本地fake server，仅证明参考客户端协议交互，不冒充Aether权限执行。实际安装`omp --version`输出18.18.0，与源码包版本一致。

### 2026-11-08 · DEC-08/09/10/11/12 · 决策收敛与实际试验

- 负责人：当前AI会话；00优先，不实施APP-02或新增产品空模块。参考Pi/OMP实际源码，不再把明确工程取舍挂成等用户确认。新ADR-0008/0010/0011与既有0006/0007收敛数据、日志、容量、首Runtime；ADR-0009保留真实UI门槛阻塞。
- DEC-08：SQLite3.54.1（官方chronology核对2026-10-16、Public Domain）及yyjson0.13.0/MIT只选型、未引入。CAS/短事务/一致备份、迁移损坏保全、保存与执行分离、配置saved/effective/source与secret_ref不可用合同已定。`uv run --no-project python build/decision_data_smoke.py`观察CAS拒绝旧revision、外键失败回滚多项变更及高版本拒绝后原记录保留，退出0；Python自带SQLite仅语义试验，不是3.54.1 C集成或DATA模块验收。
- DEC-10：`uv run --no-project python build/decision_log_smoke.py`启动OMP实际logger-contract-probe.ts，隔离临时目录验证交错context、显式覆盖、共享上下文清除，以及WARN保留error/warn过滤info/debug，退出0；不改外部源码/用户日志/环境。Aether16/8字节系统随机身份、严格JSONL/yyjson、私有目录/多实例锁配额、过滤/健康/查询范围正式同步§13及工程§4；不是Aether logger已实现。
- DEC-12：`omp --version`18.18.0；`uv run --no-project python build/decision_rpc_smoke.py`以环境白名单、空临时cwd/PI_CODING_AGENT_DIR禁用工具/扩展/持久session启动真实OMP，不发送prompt/凭据；观察ready versions=[1,2] frame=1048576 reassembled=67108864、v2协商/get_state成功、未知命令关联失败、stdin EOF后stdout排空exit0。首次未指定模型真实退出1“No default model selected”，加显式模型选择才通过，不回退读取用户配置。选首OMP RPCv2再Pi；全部Runtime/MCP/Skills目录与Native实际模型/工具范围落ADR-0011，其他版本/真实模型仍归RUN验收。
- DEC-11：既有8槽API不变，落定新任务/事实/请求/权限/消息/附件/Store/Process/日志双限与保留/截止；显式载荷求和175.703125MiB，加64MiB解码/16MiB快照为255.703125MiB，初始受管池272MiB。数值是有限工程起点不是RSS/SLA，后续ENG/APP/DATA必须低容量确定性边界与真实负载验证。
- DEC-09：原生Windows `where pkg-config`不可用，但WSL Ubuntu实查GTK4.14.5和WSLg可用。临时C17探针严格构建后运行：mapped=1、scale=1、accessible-role=68、worker回调断言UI线程并应用中文文本，退出0；首次GTK第三方头pedantic错误通过-isystem隔离，未关闭自研警告。EGL/MESA有驱动告警，未宣称后端无问题。程序化UTF-8不是IME，角色不是AT连接，scale1不是DPI切换；目标4.24.1/原生Windows/macOS及真实IME/焦点/DPI/AT、完整Backend关闭链仍缺运行证据，DEC-09阻塞而非等待用户确认。
- 影响：只改文档/任务/正式语义，无产品C API/source/CMake/target依赖变更，无永久手写代码新增或行宽例外；临时脚本和二进制清理。解除UI阻塞需要相应平台工具链与真实输入/AT环境，不降低验收；其他前置已就绪任务可继续。
- 文档验收：19份受影响规范/ADR/设计/任务文档共111个本地Markdown路径与章节链接有效；00共12项，11项已完成、仅DEC-09阻塞，已完成项依赖全部满足，未通过调整依赖或删除任务冒充完成。AGENTS阅读索引补§17；无产品代码变更故不重建无关骨架。

### 2026-11-08 · DEC-09 · NAppGUI/EFL原生对照演示认领

- 用户明确不采用WebView，要求先看NAppGUI和EFL效果demo后自行做最终选择。本轮只交隔离的真实控件选型程序，不改正式产品target或宣称选型已定；同一模型服务页、三预设空态和主题/交互进行比较。
- 环境准备：WSL Ubuntu原缺GTK3/EFL开发包；首次apt下载因旧索引404失败，刷新索引后安装开发/截图包成功，连带更新发行版依赖。NAppGUI锁v1.6.3官方release（MIT），zip SHA256=52fcfe34bf766b35ed044e16c32f32a5fff0878efe5964a33509ef60f10f0aa8；vendor仅存build实验目录，禁用NAPPGUI_WEB，不引入产品构建。

### 2026-11-08 · DEC-09 · GTK/NAppGUI/EFL三套原生对照演示

- 历史记录：本轮曾在`tools/ui-demos/{gtk,nappgui,efl}/`制作三套隔离原生对照实验；GTK4使用WSL `4.14.5`，EFL使用Elementary `1.27.0`，NAppGUI使用`1.6.3.7077`。该实验代码、截图和GTK便携包已在用户确认NAppGUI后清理；以下构建结果作为历史选型证据保留，不表示当前仍有GTK/EFL实现。
- 历史验证：NAppGUI Linux GTK3后端和Windows原生后端均曾构建运行；GTK/EFL仅曾在WSL验证，所有三平台、IME/焦点/DPI/AT、Backend关闭链和真实业务接线均未完成。
- 当前结论：NAppGUI是用户确认的当前Frontend入口，未来替换只允许在`ui_adapter`边界进行；不把历史实验或当前原型标记为完整产品。


### 2026-11-08 · UI-01前置 · NAppGUI Frontend入口构建验证

- `tools/ui-demos/nappgui/CMakeLists.txt` target已从选型demo命名为`aether_frontend_nappgui`；NAppGUI类型仍限制在该Frontend实现内，未进入Backend/Core公共头。入口当前仍是独立原型，不接Backend。
- Windows MSVC x64实际命令：`cmake -S tools/ui-demos/nappgui -B build/ui-native/frontend-nappgui-msvc -G Ninja -DNAPPGUI_ROOT=build/ui-native/nappgui-sdk-msvc-env -DCMAKE_BUILD_TYPE=Release`；随后`cmake --build build/ui-native/frontend-nappgui-msvc -j 6`退出0，产物复制到`build/ui-native/windows-demo/aether_frontend_nappgui.exe`。
- 实际启动：`start "Aether Frontend NAppGUI" /wait build\\ui-native\\windows-demo\\aether_frontend_nappgui.exe`；窗口保持运行导致命令超时，符合GUI进程行为；没有报告构建或链接错误。
- 已知未完成：Backend Client、UI Queue、DTO/VM、中文IME/焦点/DPI/AT、macOS和关闭链仍未实现/验证。

### 2026-11-08 · UI-01 · NAppGUI应用壳认领

- 依赖核对：ENG-01、ENG-04已完成；DEC-09已确认NAppGUI为当前Frontend入口。范围只覆盖`apps/desktop/`中的NAppGUI应用壳/UI Adapter候选、导航和模型服务配置视图；不实现APP-06 Backend Client、APP-08 OpenView事件订阅、业务DTO、持久化、Runtime或权限执行。
- 设计依据：Frontend详细设计§2/§5，ADR-0009中NAppGUI替换边界和UI线程约束。UI回调只改变本地演示视图状态并显示未接Backend，不伪造保存/检测/同步成功。
- 验收场景：Windows真实窗口启动、导航/服务商选择/主题/检测和同步按钮可见并可操作；窗口关闭无进程残留。中文IME、焦点/DPI/AT、Backend事件交接和close-complete仍是后续验证。

### 2026-11-08 · UI-01 · NAppGUI应用壳实现进展

- 已将NAppGUI原型target稳定命名为`aether_frontend_nappgui`，保留在独立Frontend路径；没有修改Core/Backend公共API，也没有创建并行GTK/EFL实现。
- 当前交付内容：1040×700窗口、三栏导航/服务商/详情布局、服务商选择、主题切换、密钥密码输入、检测/同步未接Backend提示、关闭回调和明确的NAppGUI资源销毁路径。
- 本阶段不扩展业务：回调只改变UI本地状态；不读写配置/数据库、不启动Runtime、不调用MCP、不保存密钥、不联网。

### 2026-11-08 · UI-01 · NAppGUI正式桌面target落位

- Frontend源码已从实验路径迁入`apps/desktop/nappgui/frontend.c`，构建配置迁入`apps/desktop/nappgui/CMakeLists.txt`；根CMake新增`AETHER_BUILD_NAPPGUI_FRONTEND`选项，默认OFF，避免未配置NAppGUI SDK时影响基础工程。
- target仍只依赖NAppGUI和Windows系统库，不链接Core/Backend；NAppGUI控件类型只存在Frontend实现。未来替换方案仍限于Frontend/UI Adapter边界。
- Windows实际配置/构建：`cmake -S . -B build/ui-native/desktop-nappgui-msvc -G Ninja -DAETHER_BUILD_NAPPGUI_FRONTEND=ON -DNAPPGUI_ROOT=build/ui-native/nappgui-sdk-msvc-env -DCMAKE_BUILD_TYPE=Release`；`cmake --build build/ui-native/desktop-nappgui-msvc --target aether_frontend_nappgui -j 6`退出0，产物复制至`build/ui-native/windows-demo/aether_frontend_nappgui.exe`。
- 实际启动命令保持GUI窗口运行，命令超时是窗口生命周期而非构建失败。未完成：Backend Client/DTO/UI Queue、中文IME/焦点/DPI/AT、macOS、关闭链和正式业务接线。

### 2026-11-08 · REL-04前置 · GitHub macOS NAppGUI构建工作流

- 新增`.github/workflows/macos-nappgui.yml`，固定`macos-14` runner、Xcode `15.4`、NAppGUI源码版本`1.6.3`和macOS deployment target `13.0`；workflow先从仓库源码构建NAppGUI SDK（`NAPPGUI_DEMO=OFF`、`NAPPGUI_WEB=OFF`），再配置根工程的`aether_frontend_nappgui` target。
- 工作流上传未签名的`aether_frontend_nappgui-macos.tar.gz`。没有Apple Developer secret时不执行签名/notarization，不把构建产物称为发布安装包。
- 本机Windows只做workflow静态结构检查和现有NAppGUI Windows target回归构建；macOS配置、编译、窗口、AppKit/IME/Retina/VoiceOver和关闭链必须等待GitHub macOS runner或真实Mac，未在本地宣称通过。

### 2026-11-08 · UI-01 · Win11可复现Frontend入口

- 新增`scripts/build-nappgui-frontend.bat`：调用portable MSVC、默认读取`build\\ui-native\\nappgui-sdk-msvc-env`、配置根CMake的`AETHER_BUILD_NAPPGUI_FRONTEND=ON`、构建`aether_frontend_nappgui`并复制到`build\\ui-native\\windows-demo\\aether_frontend_nappgui.exe`。可通过`NAPPGUI_ROOT`覆盖SDK位置。
- README补充Win11执行入口。实际运行`scripts\\build-nappgui-frontend.bat`成功，Ninja报告无待构建并确认产物复制；Windows配置日志仅显示Python质量检查解释器不可用，不影响Frontend target构建。
- 尝试启动Windows GUI：`start`在当前cmd包装环境受引号/权限限制未得到稳定进程观察；此前同一exe的实际GUI启动已记录，当前未把该次命令包装失败写成程序失败。应用仍可从资源管理器或README命令启动。

### 2026-11-08 · UI-01 · Windows回归验证

- `scripts\\build-nappgui-frontend.bat`重新配置并构建`aether_frontend_nappgui`成功，产物为`build\\ui-native\\windows-demo\\aether_frontend_nappgui.exe`。
- 首次直接调用`ctest --test-dir build\\msvc`未注入MSVC环境，9/9测试以`0xc0000135`失败；随后通过`call scripts\\msvc-env.bat`重新运行，同一CTest目录9/9全部通过。前者是运行环境缺失，不是源码回归。
- 当前机器未发现`uv.exe`，未运行Python质量检查；不声称质量检查通过。Frontend源码仍低于500行，未接Backend业务，不新增伪造业务测试。
- NAppGUI Frontend仍可通过资源管理器运行；Backend Client/DTO/UI Queue、中文IME/焦点/DPI/AT、macOS和关闭链保持未完成。

### 2026-11-08 · ENG-08 · TraceContext与Operation完成

- 新增`include/aether/foundation/trace.h`、`src/foundation/trace.c`和`tests/foundation/trace_test.c`；Foundation公开值类型包含16字节Trace ID、8字节Span ID、父关联、有效性、Operation状态、结果、耗时和clock regression标记。
- root/child通过调用方提供的受检随机源生成身份，随机失败或全零失败且清空输出；child复制trace并将父span保存为parent_span，不使用AetherId或全局current trace。Operation不分配、不持有业务/UI指针；重复finish返回AlreadyExists，dispose将active标为Unfinished，倒退时钟耗时为0。
- 不在本任务实现JSONL/yyjson、随机源Platform封装、logger/writer、轮转、健康或诊断查询；这些仍由ENG-09/APP-11及对应Platform任务负责。
- Windows验证：`call scripts\\msvc-env.bat`；CMake Debug配置；`cmake --build build\\msvc --target aether_trace_test -j 6`；`ctest --test-dir build\\msvc -R aether_trace_test --output-on-failure`通过。完整CTest 9/9通过。
- 文件规模：`trace.h` 98行、`trace.c` 141行、`trace_test.c` 76行；均低于300/500行，无行宽例外。


### 2026-11-08 · GitHub进展提交 · 验证与完成状态纠正

- 用户要求及时提交GitHub；本次保存当前开发进展，不宣称整个阶段完成。APP-04/05/06恢复进行中，保留完整验收范围；上文将Text子集、批准答复去重、同步客户端称为整项完成的记录不成立。resolve去重不是副作用执行前的单次原子消费。
- APP-05尚无完整规则优先级、Session/执行者/Runtime代次绑定、多目标/目录批准、期限及执行复核；现有匹配使用C字符串而非完整StringView长度语义，未覆盖非终止输入安全性。不得将该注册表用于生产执行授权；本次不把现有测试通过解释成安全合同通过。
- 恢复根CMake中此前被Trace测试替换的`aether_runtime_registry_test`入口，保留原行为覆盖；修正Frontend提示文本的108列行宽和CODE_LAYOUT中过时实验路径，删除README重复命令段。
- 本次实际运行：MSVC Debug CMake配置及全量构建成功；`ctest --test-dir build\\msvc --output-on-failure`为15/15通过；`build\\msvc\\aether_desktop.exe`输出`Aether desktop skeleton ready.`退出0。`scripts\\build-nappgui-frontend.bat`重新编译、链接、复制Windows Frontend成功；本次未重验窗口交互。
- `uv run --no-project python tools/check_code.py`首次发现Frontend超宽行，换行后检查58个源码文件通过；仍有81–100列目标警告，无100列硬限制或500行例外。CMake自身未找到Python解释器，质量工具通过uv单独运行，不计入本次CTest数量。动态内存工具、macOS/Linux及真实Runtime/权限副作用均未在本次验证。
- 当前修改代码行数：根CMake 461；Frontend CMake 67、frontend.c 287、构建bat 31；client.h/c/test 70/199/46；workspace.h/c/test 114/360/65；session.h/c/test 100/320/74；message.h/c/test 80/205/78；permission.h/c/test 85/254/63；trace.h/c/test 98/141/76。超过300行的根CMake负责target装配，workspace.c负责Workspace/AgentConfig注册表，session.c负责Session状态注册表；均未超过500行。
- 落位与依赖：Core领域代码位于`include/aether/core`和`src/core`，仍只依赖Foundation；Backend Client位于Backend边界；Trace位于Foundation；可选NAppGUI target位于`apps/desktop/nappgui`，未链接Core/Backend，未扩大UI业务访问。
- `.github/workflows/macos-nappgui.yml`暂不纳入本次提交：依赖本地build目录中的第三方源码，且Frontend CMake的非Windows分支要求GTK3，尚不能支持宣称的macOS路径。文件保留本地，不触发误导性的远端CI；此前工作流记录只是创建进展，不是可用CI证明。

### 2026-11-08 · FIX-PERM-01 · 认领

- 负责人：当前AI会话；依赖APP-02/DEC-07已满足，关联APP-05已登记安全缺口。本轮只修复现有Permission API的输入/内存/关闭边界，不新增线程、库、UI或执行服务，不将父任务缩范围或标完成。
- 范围：`src/core/permission.c`、公开权限头的生命周期说明和现有Permission行为测试；使用现有StringView长度语义，记录持有副本；显式校验枚举集合、Open Workspace和答复对应的policy revision；容量乘法在分配前检查。API签名不变。
- 验收：实际无UI程序观察缓存对完整/截短视图及关闭状态的结果；回归测试覆盖非终止视图、原输入修改、错误枚举、失效答复和满容量，失败不改变既有批准。Windows配置/全量CTest、源码检查及可用的内存检查；无真实执行端时不宣称副作用授权已验证。
- 语言服务查询返回无C语言服务器，改用目标搜索定位全部调用方；现有调用在Core测试，尚无产品执行消费者。

### 2026-11-08 · FIX-PERM-01 · 完成与真实复现

- 根因与变更：PermissionRecord原先保存借用输入且用strcmp忽略视图长度，现改存Workspace/等级及长度、复制字节并用长度+memcmp精确匹配，无调用方指针跨返回持有；复用原固定槽位，无新增分配或依赖。明确枚举集合与Allow/Deny答复，Ask不能作为答复；set_mode/evaluate/resolve重查Workspace Open，答复检查policy revision；create分配前校验乘法、失败清空输出，evaluate失败输出统一Deny/无效ID/零revision/非记忆。
- 真实复现：临时无UI C程序链接实际Core/Foundation，修复前截短target输出`decision=0 from_memory=1`、Closing Workspace输出`evaluate_status=0`，退出1；修复后同一程序输出`decision=2 from_memory=0`、`evaluate_status=2`，退出0。2分别对应Ask/NotInitialized；不执行外部命令或真实工具。首次手工链接运行库不一致有LNK4098，修复后使用/MDd匹配Debug，链接无该告警。
- Windows实际命令：`call scripts\\msvc-env.bat`；`cmake -S . -B build\\msvc -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=cl`；全量build及`ctest --test-dir build\\msvc --output-on-failure`15/15通过；桌面骨架实际输出ready退出0。新增回归覆盖精确边界无NUL输入、同缓冲不同长度、输入修改后的持有副本、非法枚举/答复、容量溢出/满载、撤销重用ID、policy变更及Closing/Closed下缓存和答复不授权。
- WSL实际使用cc严格C17+`-fsanitize=address,undefined -fno-omit-frame-pointer`编译Permission行为测试与独立烟测，`ASAN_OPTIONS=detect_leaks=1`运行均退出0、无消毒器诊断；`cc -std=c17 -Wall -Wextra -Wpedantic -fanalyzer -fsyntax-only -Iinclude src/core/permission.c`退出0无诊断。仅覆盖相关Core路径，不是Linux完整桌面/macOS/真实Runtime验收。
- `uv run --no-project python tools/check_code.py`检查58文件通过；CMake自身仍未检测到Python，检查独立执行。修改手写文件：permission.h 106行、permission.c 301行、permission_test.c 246行；permission.c超过300行但单一职责为同步权限记录生命周期/输入求值，无OS/UI/Store职责，低于500行；无100列或500行例外。target依赖不变，仍Core→Foundation。
- 公共签名不变，头文件补充当前开发API的线程/借用/输入长度/输出/错误和非生产执行门限制；APP-05仍进行中，未将本修复冒充规则优先级、Session/执行者范围、持久记忆、deadline或副作用前原子消费验收。临时烟测源码/产物清理；本次不修改本地未提交macOS工作流。

### 2026-11-08 · ENG-05 · 有界执行器与计时器认领

- 依赖ENG-04/DEC-11已满足；负责人当前AI会话。按ADR-0004/0006实现Infrastructure执行器与Platform原生线程边界，不引入libuv/线程池依赖或业务状态；初期默认1 worker，可配置1–4，1MiB线程栈。Windows原生与POSIX实现各自隔离。
- 接口先行：`include/aether/infrastructure/executor.h`声明双限队列、复制输入和TraceContext、结果保留槽、取消观测、ID/generation及显式关闭；计时器由状态拥有者传单调now领取，不创建独立计时线程。关闭/取消走独立控制门，无UI等待或worker直接写Core/Backend。
- 范围与分工：父会话拥有executor、timer、根CMake/文档整合；独立实现切片拥有两个Platform线程实现，独立测试切片拥有执行器行为测试。共享公共头由父会话维护；不在切片中运行构建，合并后统一验证。
- 计划验证：真实后台计算/Trace交接、队列条数/字节边界、关闭中满载提交、运行中取消及完成事实、旧代次/计时事实拒绝由消费者复核；Windows/Linux构建、确定性测试和消毒器、部分初始化故障清理；macOS平台仍需真实环境，不将POSIX实现等同Mac验证。

### 2026-11-08 · ENG-05 · 完成

- 实现：`aether_executor`在构造时预留任务槽/输入/计时器，投递时检查条数和字节双限并复制输入及Trace，不产生额外堆分配；默认1/最多4 worker，原生栈1MiB。运行回调在锁外，仅交回技术结果；Core/Backend/UI状态不由worker修改。计时器由状态拥有者以单调now领取，不建额外线程，携带target/generation并要求接收者复核，取消不能收回已交付事实。
- 取消/关闭：排队取消保留Cancelled且不调用工作；运行取消只置同步意图，不覆盖真实结果。结果保留到take；满载不阻塞/同步执行。关闭拒绝新工作、清排队并通知运行任务，实际worker退出后才close-complete，未完成destroy不释放；无强杀或截止后假释放。构造失败关闭并join已启动worker；故障测试覆盖4处分配、monitor创建、1至4个worker创建失败后的回滚。
- Windows实际命令：MSVC环境下CMake Debug配置/全量build及CTest18/18通过。首次测试对destroy(NULL)断言与既有安全销毁约定冲突，按实现契约改为OK后通过；未删除业务断言。真实临时程序链接实际库，输出`worker trace=17 span=23 generation=9 sum=15`、`owner result id=1 trace=17 sum=15`、`timer due delivered once; target generation preserved`、`close-complete observed; worker joined`退出0。
- Linux实际命令：`cmake -S . -B build/eng05-linux -DCMAKE_BUILD_TYPE=Debug`、build -j4及CTest19/19通过（GCC13.3，含质量检查）；首次全量build暴露旧client_test缺stddef.h，补标准头后通过。相同临时后台程序链接POSIX实际库，输出同样sum/trace/计时/关闭事实退出0。3组执行器测试`--repeat until-fail:50`全部通过；队列满、输入独立副本、运行/排队取消、旧代次、保留结果/槽复用、关闭资源未提前释放、四worker及timer截止/满载/取消/迟到身份均覆盖。
- 内存/静态：`build/eng05-asan`以`-fsanitize=address,undefined -fno-omit-frame-pointer`构建三个执行器测试，`ASAN_OPTIONS=detect_leaks=1 ctest ... -R aether_executor`3/3通过，无消毒器诊断。末次make有WSL文件时间轻微未来/clock-skew告警，目标源码实际重新编译链接后测试通过；不隐去环境告警。GCC `-fanalyzer -fsyntax-only`检查三个async源码和POSIX线程源码退出0无诊断。TSan普通与-no-pie两次均在启动时`unexpected memory mapping`退出66，环境阻断，不计数据竞争检查通过；macOS未验证。
- 架构/契约：新增公共executor/thread头及接口规范§18，Win32 SRW/condition/_beginthreadex、POSIX默认非robust mutex/condition/pthread隔离在Platform；无第三方新依赖。target为executor→Platform→Foundation；根CMake只装配子目录，模块CMake维护源码/测试。Backend client测试仅补标准头，无业务API变更；Process/Store/异步Backend尚未接通，不能将ENG-05当成它们完成。
- 文件规模：根CMake467；executor.h126、thread.h41；windows/thread.c130、posix/thread.c156；async/CMake39、executor_internal.h47、executor.c131、work.c168、timer.c85；executor_test.c413、timer_test125、failure_test107；client_test47。根CMake负责target装配、413行测试负责worker队列/取消/关闭的同一生命周期，计时器独立行为文件；均低于500行，无100列硬限制例外。质量工具检查69文件通过，81–100列目标警告保留。临时烟测及TSan产物清理，不改本地未提交macOS工作流。
- 完成审查：ENG-05交付项和EXEC-06/08基础设施场景通过；未来消费者必须验证generation再应用事实。已知工具缺口TSan/macOS如上，不声称三平台交付或产品联验。下一就绪任务：ENG-06 Process Service、ENG-09日志输出；APP-04/05/06继续按完整验收推进。

### 2026-11-08 · APP-04 · 按任务规划继续认领

- 用户要求macOS先放下、优先后端与Windows前端，随后明确继续按任务规划；不绕过APP-06/07/08等硬依赖去把演示控件临时接成产品。当前先完成已进行中的APP-04，依赖APP-03/DEC-11已满足；macOS不安排本轮实施或验证。
- 原Text-only接口无法表示块身份、真实message_end或工具关联，进行V2干净切换（`AETHER_MESSAGE_API_VERSION=2`），删除旧append_text/replace_text/finish；调用搜索只有现有消息测试，全部迁移。语言服务器不可用，已用目标搜索核对调用方。
- 模型：消息元数据+按ordinal稀疏块索引，六种类型载荷、资源使用不透明ID、工具调用有明确ID/代次；payload复制和精确last-fact去重独立于唯一apply状态机。每消息/全局字节含元数据与重放副本，构造配置只能降低ADR-0006上限；分配失败/超限不改已有内容，terminal释放支持引用保护。
- 分工：父会话拥有公开/私有合同、注册表/归并/关联、CMake和文档；payload实现与行为测试两个独立切片并行。统一合并后验证Windows全量、实际归并与可用消毒器，不将模拟消息流当真实Runtime接通。

### 2026-11-08 · APP-04 · 结构化消息V2完成

- 交付：六类结构块（Text/Image/File/ToolCall/ToolResult/Structured），Session/Message/block/Runtime generation精确关联，创建cursor1、连续后续cursor、所有变更CAS及最近事实逐字节去重；冲突/跳跃/过期明确失败。finalize只结束块，Completed必须显式END且所有块完成；Interrupted/Failed保留已提交部分。当前Runtime代次已失效、跨消息块或Closing Session新增量不改旧内容。
- 工具/资源：调用ID与调用generation配对，结果仅引用同Session/runtime generation已finalized调用，拒绝缺关联/错代次/重复调用及第二结果；保留结果阻止释放源调用，结果释放后才可释放调用。Image/File只保存受控不透明resource_id/MIME，不访问文件、不授予权限；归一化工具/structured UTF-8不隐式解析成JSON或执行。
- 资源：消息元数据快照按值，块快照一次分配独立拥有，销毁Core后仍有效。载荷单分配含内容/label/last-fact重放数据；构造limits最多16消息/256块/4MiB每消息/32MiB总量/256KiB工具参数，替换暂存新旧同时计费。额度不足或分配失败不改变原内容/块数/revision；显式release回收终态，无自动驱逐。旧Text接口和单字符串快照删除，V2主版本明示，全部调用方迁移无shim。
- 实际Windows：MSVC Debug全量build和`ctest --test-dir build\\msvc --output-on-failure`20/20通过。首轮非法UTF8测试char强转触发C4310，改字节转义字面量，未降低警告；首轮测试把关联错误/冲突终态状态码与契约不符、foreign Session辅助函数用错Session，修正测试输入/契约断言后通过，未删除行为覆盖。
- 真实归并：临时C程序链接实际Core/Foundation，输出`normalized stream: text=hello world cursor=2 revision=2`（重复增量不增长）、`block finalized: message_state=0 (Receiving=0)`、`explicit message_end: state=1 blocks=1`，退出0；这是归一化事实场景，不是第三方Runtime真实连接或Windows页面接线。
- 内存/静态：复用WSL消毒器环境，显式重新配置`-fsanitize=address,undefined -fno-omit-frame-pointer`后构建三个Message测试，`ASAN_OPTIONS=detect_leaks=1 ctest ... -R aether_message`3/3通过，无诊断；首次增量make尚未更新所有新target入口，重新配置后可构建，存在既有WSL clock-skew告警如实保留。GCC `-fanalyzer -fsyntax-only`检查4个消息源码退出0无诊断。消息分配注入覆盖构造两处、消息索引创建、创建/替换块及快照失败；观察旧内容和预算不变、销毁无剩余分配。
- 质量与规模：`uv run --no-project python tools/check_code.py`检查76文件通过。根CMake461，message.h171，message.c225，message_internal.h57，apply.c170，payload.c238，association.c93；tests/core/CMake30、fixture144、message_test335、blocks_test271、allocation_test143。335行测试单一职责为消息流的归并/绑定/终态/额度不变量，根CMake只装配target；所有文件<500，无100列例外。target仍Core→Foundation，不依赖UI/OS/Adapter。
- 完成审查：APP-04领域交付及CORE-MSG-01/02/03、适用CORE-REL/SES迟到消息场景覆盖；真实wire归一化、持久化、Backend事件和Windows呈现属于各自后续任务，不以此标记它们完成。README/正式接口§19/代码落位/任务表同步；临时烟测清理。本轮按用户指示不安排macOS。下一任务按规划继续APP-05/APP-06及其依赖，不提前把演示按钮标成功能。

### 2026-11-08 · 连续执行计划 · 后端到Windows前端

- 用户要求先规划再持续执行，macOS暂缓，优先Backend/Windows。主链按现有硬依赖：APP-05与APP-06→APP-07/08；DATA-01至04、ENG-06/07/09及RUN-01提供保存/执行/诊断；APP-09至12整合→UI-01/02→UI-03至14和Runtime真实联调。分阶段提交不终止工作，小补丁完成不单独要求用户“继续”。未知凭据/真实Runtime环境只阻塞对应联验，不阻塞其余可达任务。
- 首批连续交付APP-05-A/B（当前认领），父APP-05保持进行中，C明确保留存储/真实执行验收。V2替换现有Workspace-only开发API，只有测试消费者，全部迁移；不保留不完整API的生产别名。
- A验收：可信Workspace/Session/Runtime代次/主体校验、模式与规则优先级、父范围继承无环、缺上下文不批准；B验收：有限Ask状态、实际参数/请求/代次/policy绑定、过期/撤销/关闭拒绝、单次执行消费、目标/目录/工具会话复用、多目标必须全覆盖。Core无OS/Store/UI，持久批准不假保存。
- 保持显式所有权和现有Core→Foundation依赖，公共头不泄露内部对象；分规则、目标/记忆匹配、批准状态机和生命周期真实职责，单文件≤500行。统一Windows全量回归、实际批准后执行/拒绝无副作用及可用内存检查，运行后记录真实证据再标子任务完成。

### 2026-11-08 · APP-05-A/B · 连续交付第一批完成

- V2干净替换Workspace-only权限API：可信Session/Runtime/Provider/主体/执行者/代次校验，规则显式父范围及环/缺父拒绝，Deny>Ask>Allow及四模式、会话覆盖；无目标可信默认yolo不弹窗，缺上下文/不支持能力明确拒绝。输入/规则按长度复制，非NUL视图与精确匹配回归保留。
- 有限等待带request/actual args/targets/runtime generation/policy revision与单调expiry；resolve仅答复、consume执行前重求值且单次原子消费。目标批准不能扩大成工具批准，显式Ask仅单次；工具精确等级、目标高→低、目录自身/直接条目、多目标批准并集覆盖、范围隔离、撤销/会话关闭及代次变化均验证。记忆满/分配失败独立返回memory_status，不抹掉有效一次批准。
- Windows完整build及CTest23/23通过。独立真实烟测在执行门后写临时文件：未批准status12拒绝、批准后写一次、重放status5拒绝、新Deny后status1拒绝，确认不存在拒绝后文件，输出`once approval wrote once; replay and new deny produced no file`退出0。首次fopen触发MSVC C4996，临时Windows烟测改fopen_s，未关闭检查。不是Process Service或OS沙箱证明。
- WSL相关权限4测试ASan/UBSan+detect_leaks=1通过，GCC-fanalyzer检查五个权限实现无诊断。故障注入覆盖构造5处分配、begin无幽灵等待、remember失败一次批准仍可消费及全部释放；evaluate/consume无分配。自动reviewer在启动时工具服务错误未产生审查，改由父会话按契约逐项核对；不声称独立审查通过。
- 规模：根CMake465；permission.h226、permission.c169、internal93、input254、policy323、memory178、approval159；tests/core/CMake53、fixture99、规则测试123、批准159、边界281、分配147。policy323行单一职责为模式/规则求值和其受控更新，根CMake只装配target；均<500，无100列例外。target仍Core→Foundation。代码质量检查85文件通过；临时实际文件/烟测产物已清理。
- 父APP-05未完成：持久批准、Store重启恢复/清除和真实Process拒绝无副作用归APP-05-C，不冒充本轮完成。完成提交后不停在此，继续APP-06独立上下文/类型化DTO与实际映射路径；后续APP-07/08按硬依赖接异步与事件。

### 2026-11-08 · APP-06-A · 连续执行认领

- 首批权限A/B已提交`11ec49c`后继续，不停留于阶段汇报。Backend Query facade借用现有Core公开registry，通过独立RequestContext校验版本/trace/已验证Workspace读取范围；返回独立Workspace/Runtime/Session/Message/Block DTO和安全错误，公共DTO头不含Core/OS/UI类型。
- 不把只读查询称Command/Event已完成；APP-06-B及父任务仍保留异步合同与真实处理验收。查询在状态拥有者域执行，不在UI线程搬运大载荷；后续Client调度桥使用此端口，不创建第二套领域注册表。测试独立快照、越范围拒绝、版本/输入失败、预算/分配失败无半输出及Core销毁后DTO仍有效，实际无UI查询验证。

### 2026-11-08 · APP-06-A · 连续交付第二批完成

- 实际Backend查询服务借用Core公开registry，公共query.h独立DTO无Core/OS/UI类型；query_service.h只供组合根注入。独立RequestContext携带版本、trace和可信入口已验证caller/Workspace读取范围；查询校验后才映射Workspace/Session/Runtime/Message/Block，Runtime必须通过可读Session关联，不接受猜ID全局读取。Workspace不导出根路径/环境，错误稳定code/安全文案/Trace ID，不透传内部错误。
- Block DTO独立一次分配包含UTF-8数据/label和终止符，响应max_bytes及1MiB双限，无截断/半输出；元数据值快照和块DTO不依赖Core寿命。查询仅状态拥有者串行、同步无IO，不将此当异步Client/Command/Event完成，父APP-06及B保留未完成验收。
- Windows完整build/CTest25/25通过；首轮寿命测试修改Structured格式label被Core正确拒绝，测试改仅变正文保持csv后通过。实际独立程序输出`Backend query workspace=Primary message_blocks=2 text=hello`、`foreign Workspace rejected code=3 diagnostic=1 trace=65`、`DTO survived source shutdown; no Core pointer retained`退出0。Core/query服务已全部销毁后读DTO正文仍有效。
- 故障回归：查询服务分配失败清输出，Core快照已取得后DTO分配失败无泄漏/半输出、源revision/预算不变；DTO预算刚好可容/少1字节明确失败。Workspace越域、Session与Runtime错关联、无效版本/缺caller/trace、未知ID/失效状态及安全错误字段均验证。
- WSL复用ASan/UBSan+detect_leaks=1，两个Query及两个追加权限边界测试4/4通过；GCC-fanalyzer检查query/query_content无诊断。质量检查93文件通过。新增查询规模：根CMake469，query.h170、query_service23、internal28、query.c209、query_content205；tests/backend/CMake24、fixture128、query_test370、allocation65。370行测试职责为有界授权快照的公开行为/寿命，根CMake target装配；均<500且无100列例外。依赖仍Backend→Core→Foundation，未引入UI/数据库/OS依赖。
- 追加权限范围核对发现目标less工具记忆不应覆盖后来带新目标的调用，已限定并补回归；等待记录release后可按原approval ID定点revoke其记忆，避免只能全清。更新permission.h228、permission.c179、memory179、edge_test293，Windows/消毒器均覆盖。仍不声称持久批准或Process联验完成。
- 本轮已按计划连续完成APP-05-A/B后继续APP-06-A，未因单提交要求用户再次继续；macOS未安排，Windows前端完整接线仍遵循Backend异步/事件/存储依赖。临时程序清理；下一就绪项APP-06-B与DATA/ENG前置可继续，重大新公共语义按正式契约维护，不发布空占位接口。

### 2026-11-08 · APP-06-Q · 连续交付第三批完成

- 在权限A/B→Backend查询A完成后继续实现实际异步Query Client，避免只发布调用形状不接后台工作。固定Input/Context复制后有界受理，单worker成为借用Query服务/Core注册表的独占状态拥有者；UI入口只提交/取消/领取/关闭，无同步大型块映射。32项/4MiB最大结果预算，逐项预留固定结果+声明块最大响应，积压满拒绝不驱逐，receiver_generation随ID回传以供页面丢弃迟到结果。
- 取消匹配ID/代次，排队不执行，运行中映射前后观测但完成可胜过迟到取消；结果独立拥有。关闭停止接收并取消，实际worker退出前destroy返回AlreadyExists不释放，之后非UI join。确定性monitor门测试固定阻塞一个真实查询、排队另一个，关闭后仅实际执行一次，两个Cancelled保留ID/代次/诊断，无残留块对象；构造两处分配失败完整回滚，submit无Client额外分配。Executor自身初始化故障覆盖沿ENG-05复用。
- Windows最终全量build及CTest28/28通过；独立后台查询程序输出`query accepted id=15 receiver_generation=7`、`background result id=15 text=hello`、`owned result survived async Client/Core shutdown`，退出0。WSL相关3个异步测试ASan/UBSan+detect_leaks=1全部通过；GCC-fanalyzer检查async_query无诊断。此前WSL短暂clock-skew告警不计产品故障，不隐藏；macOS未实施/验证，TSan沿既有环境阻断未声称通过。
- 质量检查98文件通过；规模根CMake470，async_query.h93、async_query.c276，tests/backend/CMake50、异步行为110、确定性关闭92、分配79。均<300（根CMake只装配target、<500），无100列/500行例外；API/所有权/线程/错误/关闭合同同步正式§22与头文件。Backend新增私有executor依赖，未引入外部库或Core/UI反向依赖。临时烟测已清理。
- 父APP-06仍进行中，APP-06-B类型化业务Command/Event、APP-07业务状态机和APP-08 OpenView事件仍未完成；没有把查询取消当业务取消或把poll结果称事件订阅。连续计划保留这些后续出口、持久化/真实执行前置以及Windows实窗接线验收，不将本轮多个局部交付等同后端/前端整体完成。

### 2026-11-08 · APP-06-S · 连续执行第四批认领

- 查询只读能力交付后继续实际状态命令：Workspace重命名、Session请求关闭（仅进入Closing）。输入独立写授权、范围、expected_revision；与Query使用同一独占状态worker，无UI/Core直连，无第二状态机。接受复制的有限输入，执行前重查，取消前于dispatch不修改，dispatch后真实结果不被取消覆盖。
- 本地状态命令不承诺保存、Runtime停止或Session close-complete；这些保留DATA/APP-09/10/12用例。API明示local in-memory用途，不能与APP-07业务请求ID/终态混淆。实际无UI程序验证改名成功/旧revision拒绝/只读权限拒绝及Closing快照，不因只返回受理ID算完成。

### 2026-11-08 · APP-06-S · 连续交付第四批完成

- 独立StateCommandContext显式可信写权+读取范围，不将Query权当写权；Workspace rename检查expected_revision，Session request-close只进入Closing。专用异步入口复制名称/Context，在Query相同单worker状态域执行；通用Query submit拒绝命令kind，避免从通用请求注入write权。拒绝输入不产生工作ID/变更。
- 取消/关闭与提交先后：确定性monitor包装实际rename，在Core已提交后阻塞返回；此时取消首个命令/队列第二命令并关闭，最终首个保留真实成功且名称Committed/revision2，第二Cancelled且从未执行，仅一个实际调用。没有把已提交状态在UI误报“已取消、未修改”。
- Windows全量build及CTest30/30通过；独立实际后台程序输出`rename applied: name=Backend renamed revision=2`、`stale rename rejected: code=8`、`Session requested close: state=6 (Closing=6), not Runtime shutdown`退出0。写授权拒绝/CAS失败清DTO，查询观察改后事实；非NUL名称修改调用栈后仍映射正确。
- WSL相关async/state五组测试ASan/UBSan+detect_leaks=1全部通过，GCC-fanalyzer对state_command/async_query无诊断；既有clock-skew环境告警保留，不声称macOS或真实Runtime关闭通过。质量工具首次发现query.c新增冲突提示105列，按自然语义换行后重跑。文件规模：根CMake471、state_command.h68、query.h171、async_query.h96、query.c212、state_command.c99、async_query.c359、tests/backend/CMake65、state测试84、确定性取消92；359行Client单一职责为有界后台状态任务生命周期，根CMake装配target，全部<500且无100列例外。
- 本轮连续完成权限A/B→Query A→异步Query Q→本地状态S并逐批提交，不停留于一个小修复；父APP-05仍待持久/Process联验，父APP-06仍待业务Command/Event，APP-07/08未虚标完成。Windows前端仍需按UI依赖接真实后端业务；不把本地内存命令当持久产品用例。临时实际程序已清理，契约§23/落位/任务记录同步。

### 2026-11-08 · APP-08-L · 连续执行第五批认领

- 本轮不因第四批提交停止，继续实际本地状态命令→OpenView快照/事件→退订收尾。将APP-08的可独立运行Workspace/Session本地视图闭环列为稳定子任务，依赖已完成A/Q/S及ENG-05；父APP-08与APP-06-B保留业务Command/全部作用域/分页/权限事实整体验收，不绕过未完成依赖假称整项完成。
- 原子建立在同一状态worker内查询授权快照并登记subscription，base_revision/sequence0，后续rename/Session Closing真实变更带schema/event/subscription/object IDs、revision/sequence、Unix时间和trace。每订阅≤256事件/2MiB、最多16，满载不回滚状态而独立health=ResyncRequired；交付单独非UI线程，不在状态锁/Client锁下回调。
- 实施责任：父会话维护公共/私有头及async集成、打开与发布；独立切片实现Hub资源/交付线程，另切片确定性集成回归。关闭门阻止新回调、允许已进入完成，closed回调一次且返回后才能release/context释放，Client关闭等待状态及交付两域，不以超时free。

### 2026-11-08 · APP-08-L · 连续交付第五批完成

- 实际OpenView在单一状态任务内授权读取不可变Workspace/Session快照并登记订阅，base_revision/sequence0；随后rename/Session Closing真实变更发布schema/event/subscription/object/Workspace/适用Session/Runtime身份、sequence/revision/时间/trace。未变revision不重复发事件；打开失败不留半订阅/回调，最多16订阅，各1–256事件且≤2MiB。
- 独立原生交付线程和monitor负责event-entry门/串行回调，用户回调不持Client/状态锁；溢出/事实创建失败独立ResyncRequired并丢积压，不回滚已提交状态。退订后不开始新回调，已进入可结束，closed callback一次且返回后才Closed/release。Client关闭收束状态worker和交付域，不能在活跃event/closed callback期间释放上下文。
- Windows全量build/CTest33/33通过，实际独立程序输出`OpenView baseline revision=1 sequence=0`、`event sequence=1 revision=2 name=Observed change trace=65`、`unsubscribe close-complete observed, context safely released`退出0。归一化实际Backend命令驱动，不靠日志/直接Core改状态产生伪事件，不是完整Runtime/Windows页面验收。
- 确定性回归覆盖打开紧邻下一命令的原子基线、外Workspace拒绝、首事件门阻塞+queue1溢出/实际状态继续可查、Session重复关闭无多发、event回调内提交/退订、排队丢弃、closed一次、event/closed两阶段阻塞Client销毁；故障注入Hub构造/队列分配失败及16项满载，失败不持receiver、关闭恰16回调且全部内存释放。回调输入只借用、测试复制值跨销毁仍有效。
- WSL相关3个视图测试及追加Client分配测试ASan/UBSan+detect_leaks=1为4/4通过，GCC-fanalyzer检查async/view/hub无诊断。质量检查109文件通过。规模根CMake473、view.h83、async_query.h114、async_internal56、async_query.c367、view.c89、hub338；tests/backend/CMake94、view_test369、view_close291、allocation94。367行Client负责后台状态任务生命周期，338行Hub负责订阅交付资源，369行测试负责局部视图基线/积压/回收不变量；均<500，无100列例外。新增线程通过Platform边界，无Core/OS/Frontend反向依赖。
- 父APP-08/APP-06-B仍保留完整业务Command/Event、Message/Runtime/权限作用域及分页/关闭联验，未把Workspace/Session子集标成整项完成。Windows实窗与业务存储/Runtime接线未冒充已验证，macOS继续暂缓；临时实际程序已清理。与前四批同样完成后提交GitHub，连续计划/接口§24/落位同步。

### 2026-11-08 · FIX-ID-01 · 连续执行共享风险修复

- Hub实现审查发现Foundation的fetch-add/InterlockedIncrement在UINT64_MAX后先返回0再返回1，消费者只拒绝一次仍可能重用旧请求/订阅身份。临时副本仅把计数初始化到UINT64_MAX-1，实际Windows程序输出`last=18446744073709551615 exhausted=0 next=1`退出1，确认根因。
- 统一Foundation CAS饱和：最后一个合法身份只发一次，之后永远无效0；MSVC按位表示并显式跨INT64_MAX避免有符号溢出，POSIX C17原子同样饱和。不在Backend添加OS头或第二全局身份器。测试专用编译初始值，不暴露产品reset接口；新增并发近耗尽/符号边界实际验证，消费者失败契约保持不变。

### 2026-11-08 · FIX-ID-01 · 连续执行共享风险完成

- 根因复现后统一Foundation CAS饱和，未在Hub引入额外身份器。Windows原复现（仅测试初值近耗尽）输出max/0/1退出1，修复后实际相同场景max/0/0退出0；没有以吞掉单次invalid ID掩盖后续回绕。MSVC在INT64_MAX→INT64_MIN显式处理，无有符号算术溢出，POSIX原子支持无符号边界。
- 新独立测试以4个真实线程同时取得近末尾31个合法身份，验证唯一、合法范围及之后100次永久0；另一独立进程从INT64_MAX-31开始并发取得256个唯一身份，跨有符号边界不变无符号顺序。测试编译初值只在专用target，不提供生产reset接口。
- Windows完整build/CTest35/35通过；WSL相关两个边界测试ASan/UBSan+detect_leaks=1为2/2通过，既有clock-skew环境告警不隐去。质量检查110文件通过。规模根CMake475、id.h27、id.c51、边界测试57、tests/foundation/CMake27；根CMake单一装配职责且<500，其他<300，无100列例外；无新依赖、无接口签名改变，调用方原invalid-ID回滚合同保持。
- 临时源码副本/可执行/对象文件已清理，正式接口/任务表同步；macOS未安排。此为请求/订阅安全关联的共享前置修复，不声称业务请求状态机或完整Windows UI已完成。连续执行迄今权限/DTO/异步/状态命令/视图闭环均已分别验证并提交，不按小补丁中断。

### 2026-11-08 · APP-07-L · 连续执行第六批认领

- 共享ID修复完成后继续已有类型化本地状态命令的权威请求记录，父APP-06/07完整Runtime业务保持未完成，稳定子任务依赖A/Q/S及ENG-05/11/12现有可运行能力。输入副本/队列/最小终态额度在同Client门内原子发布，worker等待受理发布完毕才读取关联。
- ≤128固定记录且<1MiB元数据、默认业务deadline10min、终态10min/显式release；一条终态一次完成事实，取普通work结果不抹掉QueryRequest历史。now>=deadline优先TimedOut，实际执行started/complete/status和已提交DTO分别保留，晚成功不能覆盖终态。取消为独立可信控制入口，未dispatch防修改、运行中意图不冒充停止；工作引用/完成事实未领取不能回收。
- 父会话维护公共合同/Client受理与调度钩子，独立记录转移/控制实现与确定性测试并行，测试时钟仅目标替换、生产读取Platform单调源。验收真实改名/Closing调用、排队截止拒绝、已提交后超时仍保存实际成功、取消先后/完成一次/保留释放及范围隔离；不以接口存在或手工finish伪造业务完成。

### 2026-11-08 · APP-07-L · 连续交付第六批完成

- 接通已有真实rename/Session request-close而非手工finish：受理门预留复制输入/Ingress/保留记录并发布ID，worker过Client门后读取关联。状态Accepted/Running及首个终态，最多128固定记录/<1MiB元数据；默认10min业务截止/终态保留，显式低timeout测试可降低。now在原子受理门内采样，不把争锁等待错误计成已受理时间。
- dispatch/finish/QueryRequest均按单调deadline检查，截止先到TimedOut不回写Succeeded；已发生动作单独execution_started/complete/status与actual DTO保留。取消是原caller/范围及可信写权控制，未dispatch阻止修改、运行中意图不覆盖真实完成，已终态取消不再改变cancel事实。完成快照一次、普通work take不抹历史；release/TTL必须终态/执行已结束/work引用已解除/完成已领取，满128不驱逐未领取结果。
- Windows最终全量build/CTest37/37通过；首轮竞态测试completion条件赋值触发MSVC C4701，显式初始化后通过，未关闭警告。实际独立程序观察`accepted request=15 observed_state=0`及真实单调deadline、`retained request state=2 terminal_revision=1 execution_complete=1 name=Request applied`、`completion consumed once; explicit release removed history`退出0。状态0/2分别Accepted/Succeeded，不是后台受理即成功。
- 确定性时钟/monitor回归验证提交后取消仍Succeeded、已提交后now==deadline先TimedOut且执行未完成不可释放、随后真实成功只补execution/DTO不二发、排队到期无实际修改、超过保留期但回调/普通work或完成未领取均不回收、消费完成后恰可重用额度、128条记录满载拒绝、权限/旧revision失败结果及跨caller/范围拒绝。无sleep碰时序、无真实Runtime依赖。
- WSL相关两个请求测试ASan/UBSan+detect_leaks=1通过，GCC-fanalyzer检查command_request/command_record/async无诊断；保留既有clock-skew环境告警，不声称macOS/TSan通过。质量检查115文件通过；根CMake477、command_request.h92、async_internal79、async_query.c408、command_request.c41、command_record.c372、view.c89；tests/backend/CMake114、请求测试213、竞态测试457。408行Client调度生命周期、372行权威请求转移/控制、457行测试请求截止/保留不变量，职责明确且全部<500，无100列例外。
- 父APP-07/APP-06-B仍未完成完整Runtime/权限等待/保存/事件业务接线，局部完成事实不是全产品RequestCompleted广播。共享状态仍Backend→Core/Executor→Platform/Foundation，无UI/DB/原始协议依赖；临时烟测清理，接口§25/头/落位/任务证据同步。连续执行已覆盖权限→DTO→异步→状态命令→视图→身份风险→权威请求，全部按真实验证逐批推送，不要求用户逐项再次继续。

### 2026-11-08 · ENG-06 · 连续执行Windows受控进程认领

- 本地请求闭环提交`9a0eccd`后继续真实Runtime前置，用户要求Windows优先/macOS暂缓；依赖ENG-05/DEC-07已满足。父ENG-06保留跨平台/权限执行联验，先完成Windows受控子进程、管道、参数/环境/借用连接实际验证，不提供其他平台假成功。
- 原生CreateProcessW/CRT参数编码/Unicode环境/精确句柄继承/Job树归属隔离Platform；Infrastructure服务单一后台泵并行排空stdout/stderr、overlapped stdin、有界双流/写队列/结果保留，公有函数不在UI等待。spawn本身OS调用必须后台，调用者须已在可信执行边界验证实际参数/工作区/授权；不把Process技术API当权限批准或OS沙箱。
- 创建悬停进程，先入受管kill-on-close Job再resume；失败只清自己资源。stop先EOF优雅1s再受管Job升级终止，直到实际exit/pipe EOF/write回收才close-complete；借用PID只观察/断开不能kill。流满保留数据并背压，调用者必须继续drain，关闭截止不free活跃资源。
- 实施分工：父会话服务/IO泵与原生IO生命周期，独立切片Windows启动编码、原生spawn、真实子进程/验证并行，统一合并后MSVC严格构建、真实参数/环境/双流/EOF/stop/borrowed验证及完整CTest。临时数据隔离、不用用户凭据/Runtime，日志不回显正文/完整命令环境。

### 2026-11-08 · ENG-06-W · 实现与真实验证，静态诊断待验收

- 已实现Windows实际Process技术链：明确绝对exe/cwd、CRT argv编码、Unicode环境完整白名单替换/排序/重复拒绝，精确三句柄继承；suspended子进程入kill-on-close Job后resume。Infrastructure单泵拥有native读写，双流各≤128KiB环形、64KiB预留scratch、写≤32条/1MiB且单条64KiB；写入受理复制/实际交付结果保留，EOF/根退出/整个Job退出分别观察。borrowed PID只观察/断开，不终止。
- Windows实际配置/全量build/CTest最后40/40通过。真实助手覆盖空参数/空格/引号/尾反斜杠/Unicode、cwd与环境白名单、修改调用方缓冲后的二进制echo、写队列/进程限额、双流各257KiB在127字节缓冲中完整排空、EOF先于退出、stop一秒宽限、父退出后后代仍在Job直到关闭、借用PID关闭后STILL_ACTIVE。服务/原生两组分配故障逐点回滚，输出清空，活分配计数归零，原生失败路径句柄无逐次累积。
- 独立实际烟测输出`real child exit=23 stdout=5 stderr=10 write=5 trace=91`及`native pipes EOF, managed tree ended, service joined`退出0；非零exit仅底层事实，不推断业务失败/成功。无用户Runtime/凭据/外网，临时正文不写日志。
- 真实失败及修复：动态Debug CRT在精确无PATH环境下子进程未进入助手主函数，助手改静态CRT，产品不回退继承环境；双流小缓冲每块休眠受Windows定时粒度影响，泵有进展仅让出执行、无进展短暂停顿；EOF测试观察到native EOF时最后数据尚在服务缓存，改等待buffered==0，未放松内容断言。最后完整回归覆盖这些修正。
- 首次失败启动父句柄+1的归因调查：裸Win32 CreateProcessW对无效EXE独立程序观察before50→首次error193后55→第二/第三次55；服务预热一次后连续32次无增长。该对照证明不能直接把首次平台初始化计为逐次服务泄漏，但不宣称所有Windows内部句柄来源已逐个命名。
- 静态分析：MSVC `/W4 /WX /analyze`已实际运行，native IO/Job创建及泵栈诊断修正后仍在环境entry数组CompareStringOrdinal/cleanup报C6387/C6001，service拥有型写数组/输出buffer释放报C6001；未关闭或抑制检查，不称分析通过。参数构造改为一个复用UTF16 scratch减少并存分配、保持一次实际转换；服务记录先移出所有权、销毁native以解除pending IO后再释放输入。具体诊断保留ENG-06-W待验证，父ENG-06仍进行中，执行授权联验归ENG-06-P。
- 文件落位/依赖：原生launch/spawn/io在Platform Windows，服务service/io/control/pump在Infrastructure process，target process→Platform→Foundation，无Core/UI/Backend反向依赖；后台原生pause封装保持平台边界，创建在非UI域且创建中不持服务门进入OS。macOS/非Windows Process后端未建立，不提供假fallback；Windows ASan/动态分析工具未验证，不套用WSL测试冒充。
- 本批手写代码规模：根CMake484；platform/process.h91、infrastructure/process.h110、thread.h44、process_windows_internal.h34；process_launch409、spawn311、native_io174、Windows thread135、POSIX thread165；service221、io137、control77、pump159、private49、模块CMake50；child155、tree_helper30、process_test453、服务allocation76、原生allocation92。超过300行分别为启动值编码、native创建回滚、实际进程生命周期验收，根CMake装配target；均<500，无100列例外。质量检查131源码文件通过，最后新增所有权整合后继续执行回归再提交；临时分析/烟测产物清理。

### 2026-11-08 · ENG-06-W · 诊断收敛与技术子任务验收

- 不将诊断当默认后续项：环境entries改为一个连续UTF16存储+offset索引，按ordinal排序再输出独立环境block；不改变精确白名单/重复拒绝行为，减少并存分配。服务每记录一次分配持有双流缓存和写描述符，写正文统一dispose，减少初始化/释放交叉路径；容量与所有权行为不变、分配故障测试按实际唯一分配点迁移。
- MSVC七实现`cl /std:c17 /W4 /WX /analyze /c /Iinclude /Isrc/platform/internal ...process_launch/process_spawn/process_io/service/io/control/pump...`退出0，无诊断，无禁用/抑制告警或编译器注解。之前C6001/C6387仍保留历史，现已修正，不删失败记录。
- 修改后Windows实际全量build及CTest40/40通过，包含真实参数/环境/双流/Job树/借用PID和服务/原生逐分配失败回滚。ENG-06-W完成仅技术Windows范围；父ENG-06保留授权/Workspace实际资源校验、Runtime调用消费者以及其他平台；继续ENG-06-P的实际批准消费→子进程联验，不把测试组合根当正式产品执行授权入口。

### 2026-11-08 · ENG-06-PW · Windows实际资源批准与spawn完成

- 延续前批未提交工作，完成Platform launch_guard和Backend可信执行门：打开真实exe/cwd/Workspace root句柄、解析最终本地DOS身份、固定路径祖先并重验，cwd按精确最终路径组件范围比较，避免单纯字符串前缀和大小写敏感目录错误放行。exe防共享写/删除、目录/祖先防共享删除，计划销毁后释放；DOS驱动映射/特权命名空间及子进程内部任意文件访问不声称受控，不是OS沙箱。
- 执行计划复制argv/环境，使用≤2048字节长度前缀参数绑定，目标只来自固定后的真实exe/cwd，工具固定process.spawn/exec，忽略调用方伪目标/工具。执行前读取单调now、Core重求值/消费批准后立即受管spawn；每计划至多一次授权spawn尝试，直接Allow也不隐式重放，启动失败不恢复已消费批准。Frontend不能包含此组合根执行头，尚未接Runtime业务Command。
- Windows实际运行`aether_process_gate_test.exe <真实助手路径>`：输出canonical context/copies、actual Unicode marker、once replay rejected；missing/rejected token与changed argv不生成文件，原批准仍可用；新增Deny/越Workspace cwd/能力不足均无文件；expired/revoked approvals无文件，守卫存在时根目录更名失败、释放后成功；direct plan one-shot，已关闭Service导致spawn失败仍消费批准、不重试。追加环境值变更不命中原批准、exe写入句柄被拒绝。助手真实CREATE_NEW标记文件及Unicode正文核对后删除，不用Mock宣称进程执行成功。
- 原先guard销毁循环MSVC C6001经统一有效句柄释放函数明确资源前置后消除；九个源码process_launch/process_spawn/process_io/launch_guard/service/io/control/pump/process_gate在`cl /std:c17 /W4 /WX /analyze /c`实际退出0无诊断，无告警抑制。环境改连续UTF16存储、服务每记录连续分配双流与写描述符、写正文统一dispose的前批修复同步交付。失败注入遍历执行计划/guard/owned字符串全部分配点，输出清空、live allocations=0、父句柄不增长。
- Windows实际全量build和`ctest --test-dir build/msvc --output-on-failure`42/42通过；追加环境/写保护断言后相关gate两组测试2/2通过。质量检查138文件通过。Windows动态消毒器未运行，不套用WSL结果；macOS与非Windows Process仍不安排，父ENG-06/ENG-06-P保留聚合联验，稳定子任务ENG-06-PW仅完成Windows边界。
- 本批代码规模：根CMake489；process_gate.h53、launch_guard.h39、guard410、Backend gate160；process_launch383、service207、io142、private51、process模块CMake74；gate测试448、助手扩展29、gate分配84、child157、服务分配76。guard负责单一实际资源固定职责，gate测试负责授权到真实进程的副作用边界，根CMake只装配target，超过300已审查且均≤500，无100列例外。Backend Windows私有依赖Process，原生句柄仍隔离Platform，不新增第三方依赖；文档/正式接口§27/任务落位同步。

### 2026-11-08 · ENG-07-C · SQLite JSON凭据存储完成

- 记录类型：实现/验证/交接。依据用户明确选择“照OMP存普通SQLite”，ADR-0012及本机Pi 1.5.0、OMP 18.18.0源码；不读取、迁移或测试真实用户凭据。
- 实施范围：新增`include/aether/infrastructure/credentials.h`、`src/infrastructure/credentials/{store.c,json.c,records.c,CMakeLists.txt}`和合成测试；引入原样SQLite 3.54.1/yyjson 0.13.0，依赖来源、许可证、archive/source hashes见`third_party/README.md`。普通SQLite表按provider/type保存受限API key/OAuth JSON，短`BEGIN IMMEDIATE`事务、绑定参数、revision-CAS、关闭重开和独立owned记录；未知schema/损坏/非法JSON拒绝，不自动清空、默认值、旧缓存或ENV回退。代码仅由Infrastructure/受信worker使用，不向Core/Frontend泄漏sqlite3或秘密回显。
- 实际Windows验证：`cmd.exe /c "call scripts\\msvc-env.bat && cmake --build build\\msvc -j 6 && ctest --test-dir build\\msvc --output-on-failure"`，CTest **43/43通过**；`aether_credentials_test`单独覆盖CRUD、OAuth、旧revision冲突、删除冲突/重开、普通SQLite正文可读出的合成秘密、高版本schema拒绝、损坏文件拒绝、损坏payload读取IOError及非法JSON/字段校验。`uv run --no-project python tools/check_code.py`退出0，Checked 144 source files / Code quality checks passed。store.c `cl /std:c17 /W4 /WX /analyze`无诊断；records.c同样无诊断。json.c按项目CMake第三方头隔离构建通过，直接`/analyze /WX`会把yyjson头既有C6297当项目代码警告，未修改第三方原样文件。
- 文件规模：根CMake492（职责为target装配，超过300已审查，未超过500）；credentials.h79、store.c396（SQLite凭据CRUD单一职责，超过300已审查）、json.c100、records.c11、模块CMake30、credentials_test.c167，均低于500且本批代码无>100列。第三方源不按手写上限统计，保留原样来源和独立警告策略。
- 未验证/边界：Linux配置在本Windows shell因无`nmake`/C编译器失败，不能宣称Linux通过；macOS、网络/HTTP、TLS/取消、配置DATA-04整合、Runtime认证和真实凭据均未验证。ENG-07父任务继续进行中，ENG-07-C完成不代表ENG-07、DATA或Runtime完成。明文数据库/WAL/journal/备份可含秘密，删除非取证擦除，OS文件权限不隔离同用户进程；这些是用户批准的ADR-0012风险。
- 交接：后续可在DATA-04中把`secret_ref`与普通配置保存/生效流程接入；在ENG-07剩余范围实现网络/HTTP并单独验证TLS、超时、取消和响应大小边界。

### 2026-11-08 · ENG-07-NW · 认领及测试弹窗修复

- 负责人：当前AI会话。范围为Windows原生WinHTTP GET及有界响应/关闭生命周期，Core/UI不增加网络入口；不新增第三方HTTP/TLS库，不宣称完整ENG-07或三平台网络完成。
- 本轮已发生的失败：初版把WinHttpCrackUrl返回的host视图当NUL字符串交WinHttpConnect，真实请求返回12005；复制host并终止后手动GET通过。旧测试要求argv URL及外部服务，却无参数登记到CTest，触发assert(argc==2)/abort的CRT弹窗；不是MSVC编译模式问题。停止该次全量回归，测试将改为自建loopback临时端口服务，检查失败打印错误/清理并正常非零退出，不关闭检查或用NDEBUG掩盖。
- 构建失败更正：引入network时本会话误替换根CMake的add_subdirectory(third_party)，导致凭据头文件/静态库无法解析；不是既有凭据target传播缺陷。已恢复第三方装配，撤销多余credentials CMake workaround；完整回归待新自包含测试就绪后执行。
- 后端收敛要求：仅阶段间取消和每阶段timeout不能当总截止/在途取消完成；改为受控异步WinHTTP回调、单调截止及最终HANDLE_CLOSING后回收；不透传URL/秘密日志，不自动重定向或认证，TLS不跳过验证。实际结果只在运行后追加。

### 2026-11-08 · ENG-07-NW · 自包含专项及未关闭验收

- 替换旧argv/assert测试后，实际执行`aether_network_test.exe --fixture-fail`输出`intentional fixture initialization failure (10022)`并正常exit1；无参数CTest不再弹CRT错误框。自包含loopback测试已走完精确target/二进制body、响应超限、404/302、延迟头超时、已接收后取消及慢滴流总截止，随后资源回归在handle before193→after202失败，未移除断言或标完成。
- 本地自签TLS测试实际在服务侧因Schannel不支持CertificateRequest ephemeral私钥失败；不是客户端证书校验已通过。继续修复合成证书导入/释放方式，不修改信任库、不降低客户端TLS验证。当前网络专项1/3通过（仅正常非零失败诊断），未跑全量，待修复后再记录真实结果。

### 2026-11-08 · ENG-07-NW · TLS fixture修复验证

- 合成自签证书从CertificateRequest导出内存PFX并以DefaultKeySet重新导入，避开当前Schannel不支持ephemeral私钥；不导入信任库。默认导入可能使用临时原生私钥容器，由证书Dispose清理，内存PFX立即清零，不把临时私钥文件说成从未出现。
- 实际`ctest --test-dir build/msvc -R aether_network_tls_untrusted_test --output-on-failure`1/1通过：本地TLS1.2服务使用不可信自签证书，客户端拒绝并输出清空。runner不通过主动断开已受信HTTP制造IOError，也不跳过客户端验证。句柄累计问题仍待原生session退休修复，不据此标网络完成。

### 2026-11-08 · ENG-07-NW · 原生资源对照与阻塞证据

- session加入官方UNLOAD_NOTIFY_EVENT、关闭global pooling/keepalive并显式退休children后，资源专项仍before195→after204（9次请求新增9）。保留断言；GET/状态/输入复制/精确上限、取消、慢滴流总截止、early destroy及重复wait已在到达资源断言前实际通过。TLS与正常非零诊断2/2通过，网络聚合仍失败，不宣称全量通过。
- 隔离对照（临时独立C程序，均合成loopback且不读取凭据）：只启动/停止fixture60→60；纯Winsock收发60→60；仅WinHttpOpen/Close109→109；WinHTTP connect/open-request不发送110→110；完整裸WinHTTP请求（不链接任何Aether库）185→195，140次预热后再140次320→457；固定同一端口183→192。裸程序等待5/10/15/20/25秒仍196，30秒195，不是每次立即销毁的自有事件。
- 临时NtQuerySystemInformation/NtQueryObject句柄类型快照及本进程导入表事件创建栈诊断，新增Event创建路径为`webio.dll+1bc8e/1bb32/1b974 → winhttp.dll+507d8/4febb/...`；未在产品加入hook或调用私有API。该证据定位本机原生完整请求路径，不能把累计句柄说成已证实有限缓存，也不安全关闭OS内部私有句柄。
- 本机文件版本：winhttp.dll `10.0.26100.1710`，webio.dll `10.0.26100.9949`。解除条件：使用资源验证通过的HTTP后端（需引入固定libcurl/TLS依赖的选型确认），或在已修复系统版本上重新跑同一保留场景；不由AI升级/替换系统DLL。
- 实际其余回归：`cmake --build build/msvc -j 6 && ctest --test-dir build/msvc -E aether_network_test$ --output-on-failure`45/45通过，**这是明确排除已知失败资源套件后的其余回归，不是46/46**。质量检查155手写文件通过。`cl /std:c17 /W4 /WX /analyze`在官方WinHTTP空buffer/0长度DISABLE_GLOBAL_POOLING选项报SDK SAL C6387，未抑制、未称静态分析全通过。
- 当前代码规模：根CMake496（target装配，>300审查）；network.h82、包装100、module CMake27、private HTTP34/state51、native http304（单一异步会话生命周期，>300审查）、URL98、response91、测试264/fixture246/header47/command50/PowerShell166/test CMake27。均≤500、无>100列或压缩排版例外。所有网络改动未提交/推送；任务保持阻塞，不把实验实现写成正式能力完成。

### 2026-11-08 · ENG-07-NW · libcurl替换认领

- 用户在完整资源失败证据后明确选择“引入libcurl C库”，已建立ADR-0013。官方发行页本轮核对curl8.23.0/2026-10-14；引入固定源码、校验与curl许可证，Windows使用Schannel，不新增OpenSSL，不调用curl.exe作业务实现。
- 完整cutover：移除WinHTTP实验源、私有头及target中的winhttp链接，保持现有network公共接口与全部自包含回归不变；Infrastructure独占libcurl easy/multi，Platform仅复用线程/时钟，不保留双后端fallback。并发全局init/cleanup需覆盖全部活请求，新增交错完成/销毁/取消回归，防一个request清理另一个request的依赖。
- 受理与完成、HTTP状态与transport状态、调用者并发预算、取消不撤回远端效果及不回显秘密仍按正式§29；完整HTTP/模型POST/SSE与非Windows真实验证不在本次GET切片完成范围。依赖与移植尚未实测，记录不预报通过。

### 2026-11-08 · ENG-07-NW · libcurl完成验收

- Windows实际构建：`cmake --build build/msvc --target aether_network_test -j 6`成功；`ctest --test-dir build/msvc -R aether_network --output-on-failure` **3/3通过**；`cmake --build build/msvc -j 6 && ctest --test-dir build/msvc --output-on-failure` **46/46通过**，未排除资源套件。
- 真实烟测：`cmd.exe /c "call scripts\msvc-env.bat && build\msvc\src\infrastructure\network\aether_network_test.exe"`退出0，输出`network: resource cycles before=100 after=100`及GET/bounds/status/timeout/cancellation passed，含并发交错完成/销毁/取消。直接从未配置环境的shell启动曾返回0xC0000135；使用项目MSVC环境后成功，Debug CRT运行仍需该环境，不宣称独立发行包可用。
- 质量检查：`uv run --no-project python tools/check_code.py`，Checked 151 source files / Code quality checks passed。直接MSVC `/analyze /W4 /WX`在Windows SDK `ws2tcpip.h`报SAL C6101，未抑制、未宣称静态分析通过；Windows动态消毒器未运行。
- 文件落位/依赖：`aether_network`仅Windows创建，PUBLIC `aether_platform`、PRIVATE `aether_curl`；libcurl与Schannel细节留在Infrastructure/third_party，不向Core/Frontend公开CURL类型；Platform不依赖Infrastructure。正式合同§29、ADR-0013、README和任务状态已同步。
- 手写代码物理行数：根CMake493；third_party CMake29/curl wrapper98；network module CMake26、network.c485、network.h57；测试CMake28、network_test.c267、concurrency74、fixture246/header48、command50、PowerShell166。根CMake仅target装配，network.c仅HTTP传输资源与worker生命周期，超过300已审查；均≤500，C无>100列，未新增行宽例外。上游原样curl源码不按手写规模统计。
- 未完成/未验证：ENG-07父任务仍进行中；完整HTTP、POST/SSE、认证头、Runtime/Backend授权接线及Linux/macOS验证未完成。ENG-07-NW仅完成已定义Windows GET切片，不能写成全项目网络完成。

### 2026-12-19 · INKORA-DUAL · 共享组件与双前端首切片

- 将 `apps/desktop/lvgl/notebook.c/.h`、Win32 文件存储和恢复实现迁移到
  `components/inkora/{document,storage}`，建立 `inkora_document` 与
  `inkora_storage` target；LVGL 直接链接共享 target，不再保留旧实现副本。
- 新增 `apps/desktop/nappgui/inkora.c` 和 `aether_inkora_nappgui` target。
  NAppGUI 入口消费同一 `Note` 文档对象，提供文本编辑、撤销/重做和状态投影；
  未复制 `VerseApp`、菜单或 LVGL 私有头。原 Provider Demo 仍保持独立。
- NAppGUI 源码路径支持 `NAPPGUI_SOURCE`，本机源码为 `E:\workspace\desk-dev\nappgui_src`。
  为 Windows 构建生成 Debug/Release SDK；上游源码使用 UTF-8，配置时分别传入
  `CMAKE_C_FLAGS_<CONFIG>=/utf-8` 和 `CMAKE_CXX_FLAGS_<CONFIG>=/utf-8`。
- 验证：双前端 Debug 配置和构建成功；`verse_document_roundtrip`、
  `verse_palette_matrix` 2/2 通过；两个 EXE 分别启动约 1.2 秒并由脚本按 PID
  关闭。`uv run --no-project python tools/check_code.py` 退出0，保留既有职责/行宽警告。
- 未完成：NAppGUI Inkora 尚未接文件菜单、Win32 文件对话框、标签、纸面/源码/预览、
  保存/冲突和恢复；LVGL 的最大化/紧凑菜单实窗证据仍只适用于 LVGL。

### 2026-11-09 · ENG-07-NW · 交付同步

- 补齐network.h所有权/阻塞/并发说明后重编译网络target成功，专项3/3和质量检查151文件通过；实际loopback烟测资源100→100。根任务ENG-07保持进行中，Windows GET切片ENG-07-NW改为已完成。
- 首次提交因本机未设置Git作者身份失败；沿用仓库最近提交已有身份，仅在该提交命令中指定，不修改全局配置。Git提示vendor的OS400 curl.cmd将被通用CRLF规则改写，故`.gitattributes`增加该固定上游树`-text`，保持源码原始字节。该文件现24行，职责为仓库字节/换行策略，无规模例外。

### 2026-11-09 · UI-01-L · LVGL Windows 构建验证

- LVGL 原样源码在 `third_party/lvgl/`，包装在 `third_party/lvgl_integration/`；v9.6.0 归档 SHA256 为 `b20ee3acc1bba13c62d854f9ebd62e4c51e0b443b1e0225892e86442defa84df`。
- 实际构建：`cmd.exe /c "call scripts\\msvc-env.bat && cmake --build build\\lvgl-msvc --target aether_frontend_lvgl -j 6"`成功，LVGL第三方静态库与`aether_frontend_lvgl.exe`链接成功；`uv run --no-project python tools/check_code.py`退出0，Checked 152 source files / Code quality checks passed。
- 运行尝试：从项目MSVC环境启动预览进程保持前台运行超过20秒，命令因预览窗口持续运行而超时；这证明命令未自行快速退出，但本次工具输出没有独立窗口截图或人工交互记录。桌面窗口、中文IME、DPI、UIA和关闭后资源结果仍未声称通过。
- 当前切片仍不接Backend，不报告检测/同步/保存成功，不读取真实凭据；UI-01-L保持进行中，NAppGUI未修改，UI-01/UI-02正式验收和三平台验证仍未完成。


### 2026-11-09 · UI-01-L · 空白窗口根因修复

- 用户实际截图显示窗口创建成功但客户区全白。根因是LVGL Windows driver在独立窗口线程创建display，应用主线程直接调用LVGL API；v9.6官方Windows用法要求在LV_USE_OS=LV_OS_WINDOWS下用lv_lock/lv_unlock保护共享状态。原实现未锁，导致首帧对象树更新与窗口线程渲染竞争，不能把进程持续运行当作画面通过。
- 创建输入设备、构建页面、首帧 invalidate 和每次 lv_timer_handler 均在 LVGL 全局锁内；关闭旧预览进程后重新链接成功。未修改第三方源码。
- 之前实际全量Windows回归仍为46/46通过；本次空白修复后重新构建目标成功。预览窗口需由调用者手动关闭，单次命令超时不表示渲染成功；截图中未提供修复后画面，中文IME/DPI/UIA/资源关闭仍未验证。


### 2026-12-19 · UI-01-L · LVGL 文件菜单完整对齐

- 对照 `dist/inkora.exe` 文件菜单，补齐 LVGL 文件菜单条目、分组、快捷键和滚动结构：新建窗口、版本历史、编码重开、导入、导出、打印、偏好设置等不再共用无语义的占位命令；导出增加 Markdown/HTML/纯文本二级菜单。
- 真实接入：新窗口启动当前 Verse EXE；版本历史展示共享 Verse application 的内存修订；Markdown 导出通过 LVGL Win32 文件选择器、Verse application 保存快照和 Aether Markdown storage 写入；打印调用当前文件的 Windows `print` 动词；打开文件夹使用 Win32 目录选择器并填充文件树；最近文件继续由现有 session 状态渲染。
- HTML/纯文本导出、持久版本历史、编码转换重开、导入和偏好设置没有对应的解析/存储/配置合同，菜单明确禁用或保留现有主题偏好入口，未伪报成功。NAppGUI 不共享 LVGL 控件，仅可复用 Verse application 公共接口。
- 验证：`cmake --build build/package-verse-lvgl --target verse_application_test verse_lvgl -j 6` 通过；`verse_application_test.exe` 通过；LVGL fixed-size menu baseline `build/gui-evidence-lvgl-menu-export/` 通过。此前 LVGL 打开/编辑/撤销/重做/保存场景保持通过。一次 GUI workflow 失败为前台焦点恢复竞态，不是产品逻辑失败。

### 2026-12-19 · UI-01-L · LVGL application 迁移与欢迎页对照

- 新增 `apps/verse/application/` 与 `verse_application` target。它拥有 Verse 文档对象、打开结果、编辑、撤销/重做和保存快照；LVGL Tab 只借用 application 文档指针，文档最终由 application 清理。NAppGUI 继续保留为暂停中的独立前端，未作为本轮 UI 验收目标。
- 真实验证：`verse_application_test.exe` 直接运行通过；在 MSVC 环境下构建 `build/package-verse-lvgl` 的 `verse_lvgl` 成功；通用 Python GUI 场景 `open_edit_undo_save.py` 在迁移后的 LVGL 上退出码 0，实际打开临时 Markdown、编辑、撤销、重做、保存并核对磁盘字节。
- LVGL 固定客户区实窗截图：`build/gui-evidence-lvgl-welcome-final/baseline-20261219-183345/`，`1240×820`，120 DPI；欢迎页已改为大纸面、居中品牌区和操作列表，删除右侧竖排标语。编辑流程截图位于 `build/gui-evidence-lvgl-workflow-final/`，打开/保存客户区为 `1009×696`，120 DPI。
- 最大化验证受本机可用客户区限制：请求 `1920×1020` 实际只能得到 `1553×881`；后者 baseline 通过。另一次 baseline 因 GUI driver 前台焦点恢复失败退出，属于自动化环境竞态，未改产品代码。
- 未完成：LVGL 文件夹真实打开后的文件树与最近文件视觉状态尚未按参考图完成；编辑页工具栏/状态栏仍需细调；NAppGUI 与参考 UI 差距很大，已暂停，待 LVGL UI 和功能稳定后重做。Process Service 重构仍是独立待办。

### 2026-11-14 · UI-01-L · LVGL归档超GitHub单文件限制

- 首次`git push`被GitHub拒绝：third_party/lvgl-v9.6.0.tar.gz 106.30 MiB 超100 MiB硬限制。已撤回本地提交、从工作树移出归档并加入.gitignore，不启用Git LFS以避免新增配额依赖。
- third_party/README.md改为仅保留SHA256与官方URL，指引通过下载+校验+与本仓lvgl/树逐文件对比实现复现；仍保留原样源码树与项目包装文件。
- 其余LVGL对标切片实现、设计、任务登记和空白窗口修复不变，重新落入一次提交。
- 其余LVGL对标切片实现、设计、任务登记和空白窗口修复不变，重新落入一次提交。

### 2026-12-19 · UI-01-L · 查找、表格和结构化 Markdown 块

- 在 `src/markdown/document.c` 与公开头中加入 UTF-8 查找、表格单元格定位/替换以及 Mermaid、脚注定义、提示块分类 API；Verse application 只包装活动文档，LVGL 不直接拥有这些业务规则。
- LVGL 加入 Ctrl+F 查找栏、下一个/上一个、源码模式结果选择和纸面模式结果定位；表格支持源码模式选择当前单元格并通过共享替换进入撤销历史，插入表格生成标准 Markdown 表头。
- Markdown 预览加入 Mermaid fenced block、脚注定义和 `> [!TIP]` 等提示块的基础卡片渲染。Mermaid 当前显示代码卡片，未实现图形布局；脚注引用关联、表格行列结构化编辑和提示块完整语义仍未完成，不宣称完整 Markdown 扩展支持。
- 修复打开文档后编辑器首帧布局：打开文件默认进入 `SOURCE_MODE`，父级 layout 完成后创建 textarea，并显式填充活动文档文本。通过 `scripts\\package-exe.bat --keep-cache` 重新生成 `dist\\verse.exe`。
- 实际验证：`aether_markdown_document_test.exe`、`verse_application_test.exe`、LVGL target 构建通过；build 目录 LVGL 真实打开/编辑/撤销/重做/保存场景退出0；重新打包后 `dist\\verse.exe` 同一真实场景退出0，after-open 截图显示 `Original`，after-save 截图显示 `Edited`。
- 实际验证：`aether_markdown_document_test.exe`、`verse_application_test.exe`、LVGL target 构建通过；build 目录 LVGL 真实打开/编辑/撤销/重做/保存场景退出0；重新打包后 `dist\\verse.exe` 同一真实场景退出0，after-open 截图显示 `Original`，after-save 截图显示 `Edited`。

### 2026-12-19 · UI-01-L · LVGL 格式与视图菜单

- 格式菜单按参考图扩展：加粗、斜体、下划线、代码、删除线、高亮、内联公式、下标、上标、注释、超链接、链接移除、图像、图片尺寸标记、清除样式。`format.c` 统一通过 Verse application 文档替换提交，保留撤销历史；Markdown 文本语法分别使用 `<u>...</u>`、`$...$`、`<sub>...</sub>`、`<sup>...</sup>`、`<!-- ... -->`、图片链接和 `{width=50%}`。
- 视图菜单按参考图补齐可用状态：侧栏、源码模式、分栏预览、专注模式、只读模式、工具栏显示、状态栏显示、全屏、字数统计、下一个/上一个标签页。只读模式实际禁用 editor、paper 输入和格式修改；工具栏/状态栏开关影响窗口布局；字数统计读取共享 Markdown 文档。
- 大纲、文档列表、文件树独立视图、反向链接、文件夹查找、命令面板、禅模式、代码块折叠、思维导图、演示模式、开发者工具等菜单结构已列出但保持明确禁用，未用空回调伪造成功；图片选择/资源复制和专用图片渲染仍是后续独立能力。
- 验证：`cmake --build build/package-verse-lvgl --target verse_application_test verse_lvgl -j 6` 通过，`verse_application_test.exe` 通过；LVGL build 真实打开/编辑/撤销/重做/保存场景退出0；`scripts\\package-exe.bat --keep-cache` 成功并覆盖 `dist\\verse.exe`；使用最新 `dist\\verse.exe` 的同一真实场景退出0。

### 2026-12-20 · UI-01-L · 公式块实时预览与 C17 数学子集

- 公式编辑器显示在正文占位下方。输入时只更新临时预览，不改变正文或撤销历史；`Ctrl+Enter` 提交原始 LaTeX，`Esc` 保留原正文。
- `aether_markdown_document` 提供纯 C17、调用者缓冲区的 UTF-8 显示转换。支持可映射的上下标、质数符号、部分希腊字母和数学运算符；不支持的语法显示原文。不引入新第三方依赖；不宣称支持分数、根号、矩阵或完整 LaTeX。
- Windows MSVC 构建 `aether_markdown_math_test`、`verse_lvgl`、`verse_test` 和 `verse_palettes` 通过；公式单测、文档往返和主题矩阵 CTest 3/3 通过。
- Windows 144 DPI 实窗：`formula_dialog_workflow.py` 验证参考公式即时显示、提交后保留源码以及取消后保留选区原文；`code_block_workflow.py` 验证代码块源码未回归。证据位于 `build/gui-consumers/math-final-formula_dialog/` 和 `build/gui-consumers/math-final-code_block/`。未重打包或验证其他平台。

### 2026-12-21 · UI-01-L · C17 二维公式排版

- 参考 [KaTeX 的分数基线与间距](https://github.com/KaTeX/KaTeX/blob/main/src/functions/genfrac.ts) 和[数组行列布局](https://github.com/KaTeX/KaTeX/blob/main/src/environments/array.ts)；自主实现 C17 解析和盒式布局，不引入第三方引擎、脚本运行时或联网能力。`aether_markdown_document` 对调用方只输出有界的字形与线条几何；LVGL 自己负责字型度量、显示列表、滚动和预览生命周期。
- 公式块支持嵌套上下标、撇号、分数、二项式、带指数的根号、常见符号和运算符、积分、上下限、伸缩括号、矩阵、多行对齐和分段函数。单式上限 4096 UTF-8 字节、24 层嵌套、每个数组 16 行与 16 列。超限、错误语法或不支持的命令显示诊断并保留原文；不支持任意宏包、完整 `.tex` 文档或所有 TeX 语法。本轮只接入 LVGL 的行间公式。
- `cmake --build build/verify-math --target aether_markdown_math_test verse_lvgl verse_test verse_palettes -j 6` 和公式、文档往返、主题矩阵 CTest 3/3 通过；`scripts\package-exe.bat --keep-cache` 生成 `dist/verse.exe`、`dist/verse-lvgl-x64.zip`，ZIP 内 EXE 与独立文件逐字节一致。
- 实际发布 EXE 在 Windows 144 DPI 跑通 `formula_dialog_workflow.py` 和 `code_block_workflow.py`，覆盖纸面实时排版、源码模式预览、提交源码回读和取消保留原文。复杂公式截图为 `build/gui-consumers/math-release-formula_dialog/structures-typed.png`。其他平台与 NAppGUI 未验证。
- 源码检查覆盖 250 个源文件；失败仍是未修改的 `apps/desktop/lvgl/window.c` 515 行和 `src/markdown/document.c:15` 110 列。改动文件未超过硬限制；超过 300 行的文件分别负责公式解析、公式几何行为测试、工具栏弹框编排、Markdown 块分发、窗口壳层和主循环调度。

### 2026-12-21 · UI-01-L · 超链接弹框与无选区插入

- 编辑文档时，工具栏「插入链接」和 `Ctrl+K` 不再要求先选中文字。选区预填显示文字；空选区在光标处插入。地址为空时禁用插入，显示文字为空时使用地址。关闭或取消不提交变更。
- Windows MSVC 构建通过；文档往返、主题矩阵和数学 CTest 3/3 通过。重新打包 `dist/verse.exe` 与 `dist/verse-lvgl-x64.zip`。发布版 `link_dialog_workflow.py`、`formula_dialog_workflow.py` 通过；链接实窗覆盖空文档点击、地址粘贴、可选标题、中文选区、关闭与取消、撤销/重做及 Markdown 原样回读。截图见 `build/gui-consumers/release-final-link_dialog/empty-open.png`。
- 代码仍位于 Verse LVGL 前端；共享文档替换接口与构建依赖不变。其他前端未运行。