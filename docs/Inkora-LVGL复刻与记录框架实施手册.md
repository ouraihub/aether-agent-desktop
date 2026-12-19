# 用 Aether + LVGL 实现 Inkora 式记录应用：给实施模型的操作手册

**结论：Windows 上值得做，先验证文字输入与布局，再决定是否把 LVGL 用于生产编辑器。** 目标是提炼可用于笔记、日记、会议记录的文档能力，Inkora 是第一个行为和视觉对标。不是把 Aether 的 Agent 会话改成笔记，也不是把 Zig Ink 嵌进 C 程序。

**状态：工程建议，不是已接受的 ADR。** 本文配套的是 Inkora 复刻基准和当前实施记录，不把其中的规划内容当作已完成能力。以下章节按执行顺序排列。第一次交给模型时，直接复制末尾的任务书，并提供本目录的三个附件。

- [1. 先核实项目和入口](#baseline) · [2. 重建对标基线](#evidence) · [3. 先验证三项风险](#gates)
- [4. 记录框架的边界](#architecture) · [5. 分轮实施](#steps) · [6. 实窗验收](#verify) · [7. 交给另一个模型](#prompt)

<a id="baseline"></a>
## 1. 先核实项目和入口

### 1.1 哪些已有，哪些还要做

| 仓库证据 | 能复用什么 | 不能据此宣称什么 |
|---|---|---|
| [根 CMake](../CMakeLists.txt)、[LVGL 目标](../apps/desktop/lvgl/CMakeLists.txt)、[Inkora 入口](../apps/desktop/lvgl/verse.c) | ISO C17、Windows 窗口、指针/键盘、Flex、中文标签、定时循环 | `aether_inkora_lvgl` 是独立记录实验，源码编辑与排版预览共用文档，不是所见即所得或正式业务 Backend |
| [LVGL 版本](../third_party/lvgl/include/lvgl/lv_version.h)、[包装](../third_party/lvgl_integration/CMakeLists.txt)、[配置](../third_party/lvgl_config/lv_conf.h) | 内置 9.6.0、`aether_lvgl`、Windows driver、软件绘制、标签、文本框、表格、菜单、TabView、TinyTTF | 不保证桌面富文本、系统输入法、读屏、跨平台或高性能长文档。FreeType、SVG 在当前配置中关闭；TinyTTF 已开启，但当前只验证 Windows 系统字体路径 |
| [Backend Client](../include/aether/backend/client.h)、[视图契约](../include/aether/backend/view.h)、[执行器](../include/aether/infrastructure/executor.h) | 生命周期、请求交接、执行边界可参照 | 当前 Client 不是文档的打开、编辑、保存 API。不得把请求受理当保存成功 |
| [桌面任务](tasks/04-desktop.md)、[LVGL 记录应用设计](design/ui/lvgl-frontend.md) | Inkora LVGL 记录应用为独立 Windows 技术切片 | 不得把技术切片、静态截图或单次构建宣布为完整 Frontend、文档内核或 UI-01/UI-02 完成 |

选择**独立、默认关闭的 Verse Inkora 记录应用入口**。`aether_inkora_lvgl` 是 Verse 的 LVGL 前端 target；当前实现位于 `apps/desktop/lvgl/`，与 NAppGUI 前端共同组成 Verse App。它复用 LVGL Windows 驱动和字体初始化，保持单独入口，避免同一可执行文件链接两个 `wWinMain`。不要改 `third_party/lvgl/`，不要把 HTML 或 WebView 截图当 LVGL，也不要复制原版程序的资源、标识或实现。新增文档内核、公开契约、依赖、字体授权和平台桥接按仓库流程评审。最终目录、所有权和实施顺序以[仓库目录与产品边界](design/REPOSITORY_LAYOUT.md)为准。

### 1.2 Windows 构建：先跑现有目标

先读 [AGENTS.md](../AGENTS.md)、[项目总览](design/README.md)、[落位矩阵](design/CODE_LAYOUT.md)、[任务看板](tasks/README.md)、[执行记录](tasks/EXECUTION_LOG.md)。核对 [预览说明](../apps/desktop/lvgl/README.md) 和 [环境脚本](../scripts/msvc-env.bat)。在仓库根目录的 **cmd.exe** 逐行执行；每行失败就停。需要 CMake ≥3.25、Ninja、MSVC、uv。脚本在缺少 portable MSVC 时会尝试安装；无安装授权时改用已配置好的 x64 MSVC 开发者命令行，跳过 `call`。

```bat
call scripts\msvc-env.bat
where cl
where ninja
cmake --version
cmake -S . -B build\inkora-lvgl -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug ^
  -DAETHER_BUILD_FRAMEWORK=ON -DAETHER_BUILD_VERSE=ON -DVERSE_BUILD_LVGL=ON
cmake --build build\inkora-lvgl --target aether_inkora_lvgl -j 6
build\inkora-lvgl\apps\desktop\lvgl\aether_inkora_lvgl.exe
```

最后一行按 Ninja 默认输出布局写；若设置过输出目录，用 `where /r build\inkora-lvgl aether_inkora_lvgl.exe` 找实际文件。不要在 `build\default` 的 Clang 缓存上切编译器。分别记录窗口非空、中文是否缺字、输入焦点、拖动缩放、关闭退出；只看到进程存活或命令超时不算通过。现有记录曾出现白屏：Windows 窗口线程和主线程共享 LVGL 状态，遵循 `verse.c` 中 `lv_lock()` / `lv_unlock()`、首帧失效、`lv_timer_handler()` 和锁外休眠的顺序。不要在持锁时等磁盘、网络或工作线程。

### 1.3 正确启动与调试 `dist/inkora.exe`

仓库内的 Inkora 原版位于 `dist/inkora.exe`，是 Windows GUI 程序。推荐从仓库根目录使用 PowerShell，明确传入**绝对可执行文件路径**和**工作目录**：

```powershell
$root = (Resolve-Path .).Path
Start-Process -FilePath "$root\dist\inkora.exe" `
  -WorkingDirectory "$root\dist"
Get-Process -Name inkora -ErrorAction SilentlyContinue
```

不要使用不完整的 `cmd start` 命令；它的第一个引号参数是窗口标题，不是路径，工作目录不明确时还可能导致相对资源加载失败。`Start-Process` 返回成功只代表进程已创建，`Get-Process` 只能证明进程存在；视觉验收仍需窗口截图。

仓库提供可重复的窗口调试/截图脚本：

```powershell
powershell.exe -NoProfile -Sta -ExecutionPolicy Bypass `
  -File .\scripts\inspect-inkora.ps1 -Start
```

脚本按 EXE 完整路径启动或复用实例，枚举可见窗口，跳过 15×15 的辅助窗口，截取最大客户区到 `build\inkora-window.png`。只看 `MainWindowHandle` 可能拿到辅助窗口。`-StopAfterCapture` 只请求关闭同次命令启动的实例，不会关闭已经打开的用户窗口。对照运行：

```powershell
powershell.exe -NoProfile -Sta -ExecutionPolicy Bypass `
  -File .\scripts\inspect-inkora.ps1 -Start -StopAfterCapture -ClientWidth 1240 -ClientHeight 820
powershell.exe -NoProfile -Sta -ExecutionPolicy Bypass `
  -File .\scripts\capture-lvgl-window.ps1 -Start -StopAfterCapture -ClientWidth 1240 -ClientHeight 820
```

复刻端脚本默认指向 Debug 目录，发布版可传 `-Executable .\dist\verse.exe`。启动程序加 `--sample` 直接进样本；已运行时不传 `-Start` 即可截图。Bash 调用 PowerShell 用 `-File scripts/inspect-inkora.ps1`，不要让反斜杠或 `$变量` 被外层 shell 吃掉。先看 `TITLE`、`CLIENT_SIZE`、`DPI` 和图像内容；物理像素相同不代表 DPI 相同。若 Debug 版无窗口，先检查 `dumpbin /dependents` 是否依赖仅开发环境提供的 `VCRUNTIME140D.dll` 或 `ucrtbased.dll`。本目标与 LVGL 一起静态链接 MSVC 运行库。

参考样本必须复制到临时目录，不改原文件：

```powershell
New-Item -ItemType Directory -Force .\build\inkora-sample | Out-Null
Copy-Item .\docs\inkora-reference\雨后手记.md .\build\inkora-sample\雨后手记.md -Force
```

<a id="evidence"></a>
## 2. 重建对标基线，不让模型凭印象画界面

### 2.1 可随模型迁移的材料

| 文件 | 用途 |
|---|---|
| [雨后手记.md](inkora-reference/雨后手记.md) | UTF-8 样本；复制两份到临时目录，原版与候选各用一份。含中文、两级标题、加粗、引用、列表、行内代码、围栏和表格 |
| [inkora-xuan.png](inkora-reference/inkora-xuan.png) | 原版 Inkora 的 1240×820 的参考图，状态栏本机路径已遮盖；只作比对，不打包入应用 |
| [themes.json](inkora-reference/themes.json) | `schema: 1`，两套命名空间、菜单顺序、默认 ID 与来源。作为本实验导入基准，不覆盖 Aether 全局 token |

![Inkora 宣纸主题，固定文档与窗口基准](inkora-reference/inkora-xuan.png)

### 2.2 采证、建模、回归

1. **固定版本。** 用仓库内 `dist/inkora.exe`，执行 `certutil -hashfile .\dist\inkora.exe SHA256`；有 `Get-FileHash` 命令时也可在 PowerShell 执行 `Get-FileHash -Algorithm SHA256 -LiteralPath .\dist\inkora.exe`。与 `themes.json` 中的 `source.sha256` 核对。不要带入真实笔记、模型配置、密钥或历史会话。
2. **用同一组动作采样。** 新建、单栏、源码、分栏、主题与代码主题、段落聚焦、拖选、IME、保存冲突、重启。每个状态记录动作、输入、输出、截图、磁盘差异与证据来源。原版未观察的功能单列为产品建议。例如多标签会话恢复策略不能只由欢迎页推断。
3. **数据与截图分开取证。** 本版本使用仓库内 `dist/inkora.exe` 作为实际对标程序；主题数据已随仓库提供。若需要分析程序资源，先找已提供的资源清单；若需重新提取且有权读取，只读定位包内 `/assets/index-*.css` 和 `/assets/index-*.js`，按打包资源表取得各资源的实际边界，识别压缩后单独解码（此版本为 Brotli）。只解析主题声明、字段和顺序，不执行脚本。CSS 的 `:root` 与 `[data-theme=…]` 对应界面色，JS 的 `id/name/zh/light/dark` 对应代码色。文件名哈希会变，不固定二进制偏移。拿不到资源时使用附件并报告版本差异；截图估色必须标为估算。无需 AutoCraft、MCP、模型密钥或运行时依赖 Zig Ink。
4. **每轮只改变一类可观察行为。** 先定测量点，再实现一个纵向场景，再同条件运行两边。一次只修大差异：客户区和内容宽度 → 字体及行高 → 块间距 → 颜色与透明度 → 悬停、焦点和键盘。修完同条件复测，防止为了一个截图硬编码段落坐标。
5. **验证方法能否交给另一模型。** 若测独立发现，另开干净会话，只给原版与任务，不给本手册、调色板或 Zig 源码；若给本手册则标为“有参考实施”。两者用同一验收矩阵，不把后者的命中率当成前者能力。

### 2.3 将主题导入 LVGL

- 界面按 `uiOrder`，取 `ui[id].colors`：14 套、每套 34 项，共 476 个界面颜色字段。当前数据中的 `kind` 标明浅色或深色，不能按“7 浅 + 7 深”理解为每个主题同时有两套颜色。`paper` 正文，`chrome` 窗框/侧栏，`paper-raised` 浮层，`ink*` 文字，`accent` 与 `accent-ink` 成对，`hairline*` 分隔，`seal` 未保存提示，`selection` 选区。`code-bg` 是行内代码，不跟独立代码块主题走。
- 代码菜单按 `codeOrder`。`follow` 是策略，不是第 16 套配色：从界面色取 `code-block-bg/ink/ink-faint/selection` 和 `syn-*`；未提供的角色按明确的适配表映射，不冒充原值。独立主题用 `code[id][ui[uiId].kind]`，缺失时取该主题另一种明暗。实际为 12 个主题各有浅/深变体、Nord/Dracula/Monokai 仅深色，共 27 × 22 = 594 个独立代码颜色字段。`func`、`type`、`className` 等是角色，不是 C 字段命名要求。语法识别与配色分开验收。
- 在构建期离线转换为只读 C 数据表或经批准的配置管线；不要让 UI 在运行时直接打开 `docs`。`#RRGGBB` 传给 `lv_color_hex`；`#RRGGBBAA` 拆成 RGB 和 AA，`rgba()` 的 alpha 转为 `round(255*a)`。`shadow` 是三整数数组，投影透明度由组件定义。不要把 RGBA 当 ARGB 或对半透明色重复混合。配置分开持久化 `uiId` 与 `codeId`，未知 ID 显式提示并使用约定默认值，旧版仅有界面 ID 时补 `follow`。
- 原版菜单：圆角 11、边框 1、内边距 5、行高 27、行圆角 6；活动行从 90% 强调色 + 10% 白渐变至强调色，前景 `accent-ink`。无背景模糊时用不透明浮层。宣纸 `paper=#fcfcfb`、`accent=#1e7f6b`；墨夜 `paper=#1d2025`。宣纸配 Dracula 时正文仍浅，代码底应为 `#282a36`。主题切换只更新样式、测量缓存和必要重绘，不清空编辑器。

<a id="gates"></a>
## 3. 先验证三项会影响技术路线的风险

| 探针 | 操作 | 通过条件与失败处理 |
|---|---|---|
| 中文字形与排版 | 同屏显示中文正文、31.5/24 px 标题、14 px 等宽代码、标点与生僻字，拖动改变宽度 | 记录实际字体、回退、缺字和换行。现有思源 16px 字库不等于任意字号/字重。先评估有授权的多字号字库；新增字体引擎须评审，不能靠放大位图声称还原 |
| 系统 IME 与选择 | 中文拼音真实输入，滚动后再输入；第二次输入按 Esc；跨两段拖选、替换，DPI 100%/150% 各一次 | 候选窗跟光标，无双写、误换行、越界。失败先定位在输入事件、字节映射还是坐标换算，再评审 Windows 平台适配；不要直接改第三方源码 |
| 持续更新与长文 | 样本复制成 1、100、1000 组；记录窗口宽度、可见块数、首次显示、输入到重绘 P95、连续滚动后内存、关闭资源 | 建议首轮门槛：基准机连续 100 次输入 P95 ≤ 50 ms；多次开关后对象数无单调增长。未达标先做可见区复用/增量失效，保留测量，不虚报指标 |

[Windows 输入驱动](../third_party/lvgl/src/drivers/windows/lv_windows_input.c) 可见 `WM_CHAR`、`WM_IME_SETCONTEXT`、`WM_IME_STARTCOMPOSITION`，启动定位会查默认焦点组中的 textarea/keyboard。`LV_USE_IME_PINYIN` 是 LVGL 组件开关，不证明系统 IME 全流程。先用真实 `lv_textarea` 验证焦点组、光标和候选框；若自绘正文，明确由谁提供输入焦点、合成文本、候选框位置及提交去重。跨线程只交接有界、拥有内存的消息。

**决策点**：仅要求阅读、记录、源码与预览时，可先交付 LVGL 壳和真实纯文本编辑。若要求 Inkora 级所见即所得，三项探针都要做。未通过时明确标注“源码＋预览”，不要把双击跳到源码称为就地编辑；若需更换文字输入实现，只在适配器内提出备选方案并取得确认。

<a id="architecture"></a>
## 4. 怎样把一个应用做成可复用的记录框架

**复用的单位是文档、编辑事务、存储和视图投影，不是某个页面。** 用同一个编辑器完成空白笔记与会议纪要：两者仅模板、默认标题和可选元数据不同。第二种记录如果需要复制保存、撤销或主题代码，说明边界不对。不要先建插件系统、独立服务器、第二套事件总线或数据库。

以下为**评审草案**，不是当前头文件中的新接口。按 [架构](ARCHITECTURE.md)、[接口契约](INTERFACE_CONTRACTS.md)、[详细设计](design/detail/README.md) 和 [落位规划](design/CODE_LAYOUT.md) 落实，按首个用例增量建文件。

| 所有者 | 放什么 | 不放什么 |
|---|---|---|
| Desktop 组合根、LVGL 适配器 | `apps/desktop/lvgl/` 组织窗口、绘制、焦点、输入映射、资源释放 | 文件读写、权限裁决、独立文档真相 |
| Frontend 页面与 VM | `src/frontend/` 的页签顺序、滚动锚点、选区、预编辑覆盖、主题语义和只读投影；经 Backend Client 提交意图 | Core 私有结构、SQL、直接业务 IO、阻塞等待 |
| Backend | `include/aether/backend/` 与 `src/backend/` 的受理、版本校验、任务、权限协调和错误映射；发回快照/增量 | `lv_obj_t *`、HWND、消息回调闭包越界借用 |
| 记录领域（拟新增） | `src/core/` 内受批准的独立文档模块：稳定记录 ID、UTF-8 原文、revision、编辑和逆操作、解析语义 | 把 Markdown 塞入现有 Agent Message，或把笔记标签等同 Runtime Session |
| Infrastructure / Platform | 授权目录访问、原子替换、恢复副本、文件标识、锁与 OS 差异；注入给使用方 | UI 状态、业务策略、绕过工作区授权 |

### 最小交接协议

1. 打开返回稳定 `document_id`、原文快照、`revision` 和保存基线。路径可变，标题和数组下标不是身份。每个打开的视图有 `generation`，关闭重开必须换代。
2. 统一意图 `Replace(document_id, base_revision, [from,to), utf8)`：半开区间，UTF-8 边界合法、长度有界。输入、删除、粘贴、格式化和 IME 确认走同一个操作；记录一次逆操作和前后选区。VM 只保留有界待确认编辑，提交失败按新快照重同步，不静默丢输入。
3. 保存冻结 `revision=N` 和预期磁盘基线。收到成功事件只更新 `saved_revision=N`；若用户已写到 N+1，仍显示未保存。`accepted`、完成、清理、取消是不同事实。每文档写入串行化，不能让旧保存晚到覆盖新版本。
4. 回调按文档 ID、视图代次、请求关联、序号投递到有界 UI 队列。过期结果释放，不改当前标签；遇序号缺口就重同步。关闭先停止新输入，处理待保存项，取消或收尾，退订，收到关闭完成且引用归零再释放控件；不在 UI 线程 join。路径、正文和输入法组合串不进日志。
5. Markdown 文件是可交换的正文；工作区元数据和恢复副本分开存。未获批准不要改现有 SQLite Schema。持久化格式、容量、恢复授权、冲突错误码及回调寿命先按 [评审要求](design/06-delivery.md) 确认。

<a id="steps"></a>
## 5. 按这个顺序实施，每轮都有可观察结果

### 第 0 轮：宿主和输入探针

执行第 1 节，保留现有预览回归图。新切片获准后，用 [Windows display 接口](../third_party/lvgl/include/lvgl/drivers/windows/lv_windows_display.h) 和现有初始化流程创建可缩放窗口。先做第 3 节，验证焦点与销毁，再铺页面。UI 线程只更新 LVGL 对象；不要像一次性预览一样每次敲键都 `lv_obj_clean` 整屏。

### 第 1 轮：固定外观和可交互主题

使用 Flex 组织顶栏、侧栏、纸面和状态栏。首轮只做宣纸和墨夜，切换时保持光标和滚动位置，再扩至全量。以下是**同一张原版图的量尺和复刻起点**，不是每个分辨率的固定坐标：

| 区域 | 1240×820、100% 比对起点 |
|---|---|
| 外框 | 顶栏 46，侧栏 264，纸面右/下间隙约 8，圆角约 12，状态栏约 28 |
| 正文 | 左边约 x=353，内容宽约 780；缩窄时减少边距再折行；分栏约各半、中间 1px 分隔 |
| 字体 | 一级约 31.5/42，二级 24/32，正文 16/28，代码 14/23；斜线后为行高。LVGL 取可用字形实测，不用坐标假造字号 |
| 纵向定位 | 标题字顶 y=107，正文 159，二级 224，引用区域 261，列表 314/347，代码行 403/427，表头 491，数据行 534/577 |

先定容器，再用局部差图修正。一行偏差固定通常查内边距；越往下误差越大先查行高和段间距；只在混合文本出错查字形宽度、粗体和符号映射。验证 680×530 下菜单不截断，窄屏放不下则改成可滚动或翻向另一侧。

### 第 2 轮：先保证原文可逆，再做所见即所得

- 先实现一条真实链：打开样本副本 → 源码修改 → 分栏反映变更 → 另存 → 关闭 → 重开。样本可作内存夹具验证布局，但不能代替文件链。文件访问未接通时只报告夹具结果。
- 原文建立行首索引，解析块保留 `[start,end)`、类型、标记区、内容区和子行。围栏先识别，内部不解析标题和表格；表格必须有列数匹配的分隔行。未支持内容保留原文。只重解析受影响的范围，围栏边界变化时扩展到下一个稳定位置。
- LVGL 是保留式对象树：可见块及少量相邻块用标签、表格或自绘，活动段/单元格复用一个输入控件。`lv_textarea` 不是整篇富文本模型。切块时先结束组合态，再提交当前操作、移动焦点、还原旧块。控件持有的字符串不跨帧借给后台任务。
- 每段排版时生成 `可见字符边界 ↔ 原文 UTF-8 字节偏移 ↔ 行/字形矩形`。由解析器给出范围，不在原文搜索显示串。`**雨**雨` 中两个“雨”的源字节起点分别是 2 和 7。左右靠边时约定光标亲和性，绘制、命中和选择共用同一测量结果。[textarea 头文件](../third_party/lvgl/include/lvgl/widgets/lv_textarea.h) 的光标参数是字符索引；不能直接传 UTF-8 字节数。Windows UTF-16 位置还需独立转换，不能拆代理对。
- 文档级选择保存 anchor、focus 和首选 x。跨段拖选按可见行投影，滚动后重算；上下移动保留首选 x，左右移动清除。单次删除不截断汉字或 CRLF；组合字符和 ZWJ 序列须单测。段首退格先处理列表/引用前缀，段末 Delete 不破坏围栏、表格分隔符。
- 系统预编辑只进临时覆盖，不写正文、历史或恢复文件。确认时用原选区提交一次，取消不改变原文；防止结果串和 `WM_CHAR` 双写。候选窗依据实际光标矩形，应用滚动和 DPI 变换一次。中文输入中不让 Enter 同时换行。
- 非空选区松开鼠标后浮出工具栏；按钮不抢选区。粗体、斜体、删除线、行内代码、高亮、链接均转为范围替换；再次点击成对撤销包裹。跨结构不支持时明确禁用。代码主题只消费词法分类结果，配色完整不等于解析器完整。

### 第 3 轮：可靠保存、标签与文件树

- `Ctrl+S`：有路径保存原件，无路径选择位置。`Ctrl+Shift+S`：另存新文件，成功后才更新路径。取消、只读、空间不足、外部修改、目标已存在均不清 dirty。临时文件置于目标目录，写入并同步，复核基线和文件身份后原子发布；失败清理临时文件。不要声称内容摘要能消除所有并发写入竞争。
- 自动保存只写独立恢复副本，约 1.5 秒作为试验起点；多实例隔离。恢复未保存内容为未绑定副本，原件从磁盘重新打开，避免覆盖新内容。无有效授权不恢复路径。损坏保留原副本并显式提示。恢复文件含正文，按私有数据处理。
- 每标签独立撤销、选区、滚动、模式和保存状态；同一文件重复打开聚焦已有标签。关闭多个脏标签依次询问，取消停止关闭链。动态标签条选用按钮和溢出导航，不必为每一页常驻整棵 LVGL 编辑器对象树。
- 文件树按展开层级读取，先目录再文件。新建、重命名、移动、删除在执行层检查作用域、目标冲突和链接/重解析点，不能只做字符串前缀检查。移动目录成功后同步所有子文件路径，失败保持原绑定。删除需确认；打开文件与非空目录禁止直接删除。用临时目录测试，不操作用户真实笔记。

### 第 4 轮：证明它是记录框架

让同一程序创建空白笔记与会议纪要，打开相同的 Markdown 再切换两次主题。两个入口必须共用原文事务、选区、撤销、保存冲突、恢复和主题映射。新增会议纪要只允许新增模板/配置与必要的入口，不复制编辑器。可再以只读消息正文检验块渲染的复用，但不能让记录应用依赖 Agent Runtime 才可离线写作。

<a id="verify"></a>
## 6. 如何验收：画面对比和行为回读分开做

### 6.1 截图操作

同机、同缩放、同主题、同一文件字节，窗口前置无遮挡，鼠标移出测量区。记录客户区实际尺寸和 DPI；Windows 可用 `GetClientRect` 与 `ClientToScreen` 定位，按物理像素抓取，不截桌面其他窗口。不缩放候选图来凑尺寸。遮罩本机路径、光标闪烁和动态时间，分别保存原图、候选图、同位置裁切及差图。

首轮建议看正文色块、标题字顶、换行点、引文竖线、表格列线和状态栏。先以布局锚点误差不超过 3 个逻辑像素作为调试目标；字体不同要单列。RGB 平均绝对误差可用于同一裁切前后比较：`sum(abs(A-B))/(有效像素数×3)`，减法前转有符号数。大面积空白会稀释误差，不能换算成“整体还原百分比”。

### 6.2 给下一模型的固定回归用例

| 用例 | 必做动作 | 可观察断言 |
|---|---|---|
| V1 外观 | 100% 和 150% DPI 下打开样本；再缩到窄窗口 | 记录客户区、字体和锚点偏差；不白屏、不遮挡；关闭后无残留 |
| V2 主题 | 宣纸 → Dracula → 墨夜 → 跟随主题 → 重启 | 独立选择不改正文，跟随随界面变化，偏好与正文分离；另跑 14 + 30 组取色 |
| E1 选区 | `甲乙\r\n\r\n中间\r\n丙丁`，从甲后拖至丙后，替换为“替换”并撤销；反向再做 | 结果 `甲替换丁`；撤销逐字节还原。反向和 Shift 扩选一致 |
| E2 连删 | `甲乙\r\n\r\n丙丁`，丙前退格三次，再 Delete 一次 | 每次分别得 `甲乙\r\n丙丁`、`甲乙丙丁`、`甲丙丁`、`甲丁` |
| E3 光标 | `甲乙丙丁\n短\n一二三四`，从乙后向下两次插入“中”，改变窗口宽度后重测折行 | 第三行 `一二中三四`，不因中间短行丢失目标列；记录映射断言 |
| E4 中文 | 系统拼音输入 `zhongwen` 选“中文”，再输 `quxiao` 按 Esc；测试替换选区、组合中切页 | 仅保存“中文”，无拼音、无额外换行；一次撤销还原；事件模拟和真机结论分列 |
| E5 格式 | 给“甲乙丙丁”中间两字加粗、再次点击；编辑表格、代码块，切换源码 | 中间结果 `甲**乙丙**丁`，再次点击还原；表格列数、代码围栏和换行不丢失 |
| S1 存储 | 打开临时 A，外部改写 A，再保存；取消另存，然后另存 B，再编辑并保存 | A 保持外部版本，取消后仍脏，后续仅 B 改变；强制结束测试实例后检查恢复 |
| S2 多标签 | 打开同名不同目录文件，重复打开其中一个，再同时编辑两个草稿；移动父目录、重启 | 不重复建标签，撤销不串，路径跟随，按原顺序恢复，逐个确认；旧请求不得改新标签 |
| F1 框架 | 空白、日记、会议纪要各跑同一组 E/S 用例 | 同一文档操作与存储合同，自动化报告显示三个入口的独立结果 |

代码阶段按 [工程规范](CODING_STANDARDS.md) §9 选择适用检查。只构建一个预览目标不会生成所有测试程序；需要全工程回归时先构建对应目录，再执行 CTest。以下命令用于后续实施，不表示本文已运行过构建：

```bat
cmake --build build\inkora-lvgl -j 6
ctest --test-dir build\inkora-lvgl --output-on-failure
uv run --no-project python tools\check_code.py
```

另验证 LVGL 关闭时原工程未变，检查手写文件超过 300 行的职责、500 行硬上限、C 行宽、资源释放与失败回滚。GUI、中文 IME、剪贴板、焦点、UIA、跨平台和 Backend 接线分别记结果；没有运行的写“未验证”。不要把项目历史记录、Zig Ink 的结果或本手册当作今天的 Aether 验收。

<a id="prompt"></a>
## 7. 可直接交给另一个模型的任务书

```text
你在 aether-agent-desktop 仓库工作。先读 AGENTS.md，再按其索引读适用规范，
以及 docs/Inkora-LVGL复刻与记录框架实施手册.md 和 docs/inkora-reference/。
目标：用仓库自带 LVGL 9.6.0、ISO C17 和 Aether 接口边界建设可复用的记录应用。
Inkora 是交互与视觉基准。记录应用使用独立 LVGL target，不改上游 LVGL，也不把未实现的编辑或保存路径写成已完成。
先列已存在/未存在的 target、契约与风险，确认本轮获准改动范围。未批准的公共契约、
新依赖或正式前端替换不得自行决定。已授权范围内先跑第 0 轮，给出真实窗口与输入证据。
优先验证中文、跨段选择、折行和长文。通过后按第 5 节逐轮落地，每轮交付一条可操作链。
使用附件固定文档与主题，按第 6 节给出可复现输入、预期、实际、差异、回读与失败路径。
每次交接注明：改动文件/职责、目标与依赖、实际命令、实窗证据、测试结果、未验证项、
下一步唯一阻塞点。不用截图贴图、空按钮、模拟保存或后台进程存活冒充功能。
最终用空白笔记与会议纪要证明同一记录框架可复用，不要求用户已有任何模型密钥。
```
