# 仓库目录与产品边界

## 1. 目的

本文件是本仓库的唯一目录规划。它定义 Aether 框架、独立 App、App 组件、前端、测试和构建入口的所有权与依赖方向。

当前项目处于起步阶段：Aether 框架和第一个独立 App Verse 在同一个仓库共同开发。共仓是当前开发方式，不表示 Verse 是 Aether 的前端产品，也不表示未来必须拆成多个仓库。目录先按所有权划分，是否拆仓以后由真实消费者和独立构建证据决定。

本文件不定义业务行为。模块职责与依赖规则见 [ARCHITECTURE.md](../ARCHITECTURE.md)，公共接口见 [INTERFACE_CONTRACTS.md](../INTERFACE_CONTRACTS.md)，C17 规则见 [CODING_STANDARDS.md](../CODING_STANDARDS.md)，应用复用顺序见 [DESKTOP_APP_REUSE_ROADMAP.md](DESKTOP_APP_REUSE_ROADMAP.md)。

## 2. 采用的共仓结构

```text
repo/
├── CMakeLists.txt                 # 共仓组合入口
├── include/aether/                # Aether 框架公开 C 接口
│   └── markdown/                 # 可选公共 Markdown 接口
├── src/                           # Aether 框架实现
│   ├── markdown/                 # 可选公共 Markdown 实现
│   ├── foundation/
│   ├── platform/
│   ├── infrastructure/
│   ├── core/
│   └── backend/
├── tests/                         # Aether 框架测试
│   ├── markdown/                 # Markdown 模块测试
│   ├── foundation/
│   ├── platform/
│   ├── infrastructure/
│   ├── core/
│   └── backend/
├── apps/
│   ├── verse/                    # 第一个独立 C App
│   │   ├── CMakeLists.txt        # Verse 产品组合入口
│   │   ├── application/          # 标签、最近文件、保存全部、文件命令、草稿恢复
│   │   ├── product/              # Inkora 菜单组合、纸面、主题和产品策略
│   │   ├── frontends/
│   │   │   ├── lvgl/             # LVGL 控件、输入、Win32 对话框适配
│   │   │   └── nappgui/          # NAppGUI 控件、输入和文件对话框适配
│   │   ├── tests/                # application、前端和产品集成测试
│   │   ├── resources/            # Verse 产品资源和内置样例
│   │   └── scripts/              # Verse 构建、打包和实窗验证脚本
│   ├── c-desk/                   # c-desk 开始开发时创建
│   └── c-autocode/               # c-autocode 开始开发时创建
├── third_party/                  # 受控第三方源码和集成 target
├── tools/                         # 开发检查、生成和验证工具
└── docs/                          # 规范、设计、任务和 ADR
```

### 2.1 Aether 框架

Aether 是面向 C17 应用的可组合应用框架。它不仅提供底层库，还提供应用生命周期、模块装配、配置、后台任务、错误诊断、资源关闭、可选存储/网络/进程能力，以及统一的构建和测试约定。新 App 通过选择 Aether 模块、注入具体实现并实现自己的产品模块，快速形成可运行的应用。

Aether 只拥有框架公共能力和框架测试，不拥有 Verse、c-desk 或 c-autocode 的产品规则、页面、数据模型、数据目录、主题或发布流程。框架不强制 App 使用某个 UI，也不要求 App 链接整套 Agent 能力。Markdown 是 Aether 的一个可选公共模块；对话、工作台、知识库、翻译等产品模块由各 App 自己组合。

框架 target 使用 `aether_` 前缀，例如：

- `aether_foundation`
- `aether_platform`
- `aether_executor`
- `aether_network`
- `aether_core`
- `aether_backend`

框架 target 不依赖 Verse、Inkora、LVGL 或 NAppGUI。框架默认构建和测试可以在没有任何 App 源码的情况下完成。

### 2.2 Verse App

Verse 是第一个独立 App，也是 Inkora 复刻的产品载体。Verse 自己拥有：

- 产品入口和窗口生命周期；
- Markdown 文档、文件和标签相关组件；
- LVGL 与 NAppGUI 两套前端；
- 产品测试、内置样例、构建、打包和实窗验证；
- Verse 的菜单组合、主题、纸面呈现和产品限制。

Verse 可以依赖 Aether 的公开 target，但只有在真实功能需要时才依赖。Verse 不依赖 Aether 的桌面入口，也不把自己的产品状态放进 `src/`。

### 2.3 Markdown 能力的提炼边界

Inkora 复刻是 Aether Markdown 能力的第一条产品验证路径，LVGL 与 NAppGUI 是同一产品的两个真实前端。当前先不冻结 `src/markdown/` 的函数表、target 拆分、Platform 文件端口或解析器范围；这些结论要由双前端复刻中的相同行为和测试证据产生。

当某项文档/文件行为在两套前端中被真实实现并通过同一场景验证后，才按 Aether 框架规范设计公共接口和 target，落位到 `include/aether/markdown/`、`src/markdown/`、必要的 Platform/Infrastructure 实现及 `tests/markdown/`。Markdown 是可选框架能力，不属于 Agent Core，也不要求所有 App 链接。

Aether 只接收验证后确认不依赖 App/UI 的共同行为。Inkora 菜单、纸面、主题属于 Verse `product/`；标签、最近文件、保存全部、关闭确认和草稿恢复属于 Verse `application/`；文件选择器、Win32/NAppGUI 消息框、焦点、IME 和控件行为属于相应 frontend。c-desk、c-autocode 后续直接使用已验证的 Aether 公共能力，不通过 Verse 复用。

### 2.4 `src/` 的边界

`src/` 只放 Aether 框架实现。判断一个功能能否进入 `src/`，必须同时满足：

1. 它服务于至少一个明确的框架公共能力，而不是某个 App 的页面或产品流程；
2. 它不依赖 Verse、c-desk、c-autocode、具体 UI 框架、窗口句柄或产品数据目录；
3. 它的状态所有者、所有权、线程、错误和生命周期可以用公开接口说明；
4. 它能由框架测试或模块测试独立验证。

| 可以放入 `src/` 的类别 | 示例位置 | 不能带入的内容 |
| --- | --- | --- |
| Foundation | `src/foundation/` | 产品字段、UI 状态 |
| Platform | `src/platform/` | Workspace/Session 业务策略 |
| Infrastructure | `src/infrastructure/` | 某个 App 的保存流程和重试策略 |
| Aether Core | `src/core/` | Markdown 页面、Provider 产品页、App 路由 |
| Aether Backend | `src/backend/` | UI 控件、产品数据库表、具体 App 用例 |
| 经双前端验证后接受的共享模块 | `src/<module>/`，公开头在 `include/aether/<module>/` | 未验证的 Inkora/UI 细节或单 App 产品策略 |

Markdown 是 `src/` 的一个候选模块，因为 Verse、c-desk、c-autocode 都预计需要文档编辑；是否形成哪些 target、公开头和 Platform 端口，必须先完成 LVGL/NAppGUI 行为对照和无 UI 测试，不在本规划中预定函数表或 target 名。

通过对照和测试后，所有 C App 通过 Aether 接受的公开 target 直接复用；Verse 的 Inkora 菜单、纸面、主题和产品限制放在 Verse `product/`，c-desk 和 c-autocode 各自拥有路由、标签、工作区、LSP/Git/终端和保存编排。App 不通过 Verse 间接复用，也不复制共享实现。

### 2.4 Inkora 复刻对照与能力提炼流程

Inkora 复刻是 Aether 应用框架与 Markdown 能力的第一条真实构建路径，不是框架完成后的示例。先分别在 LVGL 和 NAppGUI 前端实现并观察产品行为，再根据证据提炼 `src/` 的公共模块。不能先猜接口、target 或“通用组件清单”，再要求两个前端适配未经验证的抽象。

每个复刻切片维护一条对照记录，至少包含：

| 记录项 | 内容 |
| --- | --- |
| 用户场景 | 起始文档/磁盘状态、窗口尺寸/DPI、当前标签和焦点 |
| 用户动作 | 打开、编辑、撤销、保存、冲突、重命名、关闭等具体操作顺序 |
| 可观察结果 | 文本、选择/光标、dirty、磁盘字节、错误类别和资源终态 |
| LVGL 实现 | 调用链、状态所有者、平台/UI 适配和实窗证据 |
| NAppGUI 实现 | 同一场景的调用链、状态所有者、平台/UI 适配和实窗证据 |
| 差异判断 | 两端共同的业务不变量、Toolkit 差异、Verse 产品策略、尚未查明差异 |

提炼规则：

1. 同一输入和动作在 LVGL/NAppGUI 中都实现并得到相同业务结果，才列为共同行为候选；
2. 候选行为先写成独立行为测试，覆盖正常、取消、冲突、失败、关闭和资源释放等适用路径；
3. 只有测试不依赖任何 UI/App 私有类型，且能指出唯一状态所有者和错误/所有权合同，才评审放入 Aether `src/`；
4. 颜色、布局、控件、焦点、IME、文件选择器、菜单组合和 Inkora 专属策略始终留在 Verse frontend/product/application；
5. 两端行为不同时，先判断是 UI 适配、Verse 产品规则还是实现缺陷，不为“看起来通用”强行统一；
6. 经过双端场景验证后，才确定公共头、target、Platform 端口和目录，不保留猜测型接口或长期兼容别名。

### 2.5 Verse 应用层与前端

`apps/verse/application/` 拥有 Verse 产品编排：标签集合、活动标签、最近文件、最后关闭文档、保存全部顺序与停止规则、关闭确认和草稿恢复策略。恢复草稿的数据格式、租约、生命周期和数据目录均归 Verse application；它调用 Aether Markdown 文档 API，不把恢复产品策略移入框架，也不依赖 LVGL/NAppGUI 控件、窗口句柄或原生文件对话框。

`apps/verse/frontends/lvgl/` 和 `apps/verse/frontends/nappgui/` 是同一 Verse App 的两套 UI 实现。它们共同调用 Verse application 和 Aether Markdown 模块，各自拥有：

- 窗口和生命周期；
- 菜单、子菜单、快捷键、布局、主题和滚动；
- 文本控件、光标、选择、IME、焦点和剪贴板适配；
- 文件选择器、消息框、资源管理器定位等平台 UI；Windows 原生文件对话框适配归使用它的前端；
- 纸面渲染、源码/预览分栏和前端 ViewModel。

LVGL 和 NAppGUI 不共享控件代码，不创建跨框架万能 Widget API。两套前端共享的是应用行为和测试结果，不是控件实现。

## 3. CMake 依赖方向

```text
Aether framework
    aether_foundation
        ↓
    aether_platform / aether_infrastructure / aether_core / aether_backend

Aether optional Markdown modules
    aether_markdown_document
        ↓
    aether_markdown_storage
        ↓
    Aether Platform/Infrastructure file backend
        ↓
    ┌───────────────────────┬────────────────────┬─────────────────────┐
    Verse application       c-desk notes/workbench   c-autocode editor
        ↓
    ┌───────────────────────┴───────────────────────┐
    LVGL frontend                           NAppGUI frontend
    (each owns its controls, input, native dialogs and UI lifecycle)

Verse application owns tabs, recent files, save-all and recovery policy.
```

实际依赖规则：

- 根 CMake 只负责装配框架和显式选择的 App；不把 App 源码无条件编入框架。
- `apps/verse/CMakeLists.txt` 负责装配 `verse_application`、Aether Markdown、Aether file backend、两个 Verse 前端、产品测试和打包入口。
- `verse_application` 依赖 Aether Markdown document/storage，并拥有标签、最近文件、保存全部和草稿恢复策略；它不持有控件、窗口句柄或原生对话框。
- `frontends/lvgl` 依赖 LVGL、Verse application 和 Aether Markdown；Win32 文件选择器、焦点、输入和控件适配属于 LVGL 前端。
- `frontends/nappgui` 依赖 NAppGUI、Verse application 和 Aether Markdown；NAppGUI 文件选择器、焦点、输入和控件适配属于 NAppGUI 前端。
- Aether 框架不反向依赖任何 Verse target。
- `c-desk`、`c-autocode` 只依赖 Aether 公开 target 或已经达到独立组件门槛的产品组件。

建议的构建选项：

```text
AETHER_BUILD_FRAMEWORK       # 框架库和框架测试
AETHER_BUILD_VERSE           # Verse 产品
VERSE_BUILD_LVGL             # Verse LVGL 前端
VERSE_BUILD_NAPPGUI          # Verse NAppGUI 前端
```

选项名称可以按实际 CMake 实现调整，但所有权和依赖关系不能改变。

## 4. 测试和脚本归属

| 内容 | 位置 | 说明 |
| --- | --- | --- |
| Aether 框架单元/集成测试 | `tests/` 对应框架模块 | 不依赖 Verse 或 UI |
| Aether Markdown 文档/存储测试 | `tests/markdown/` | 无 UI，验证文档不变量、文件语义、错误和所有权 |
| Verse application 测试 | `apps/verse/tests/application/` | 标签、最近文件、保存全部和草稿恢复编排 |
| Verse 产品集成测试 | `apps/verse/tests/` | 组合 Aether Markdown、Verse application 和产品流程 |
| LVGL 实窗测试 | `apps/verse/tests/`，驱动代码位于 `frontends/lvgl/` | LVGL 表面、LVGL 前端的 Win32 文件选择器和真实窗口 |
| NAppGUI 实窗测试 | `apps/verse/tests/`，驱动代码位于 `frontends/nappgui/` | NAppGUI 表面、NAppGUI 文件选择器和真实窗口 |
| Verse 打包 | `apps/verse/scripts/` | 只生成 Verse 产物 |
| 框架质量检查 | `tools/` 和根构建入口 | 不包含产品专用假设 |

同一行为必须优先在 Inkora 组件测试中验证。前端测试只证明命令是否正确接线、界面是否正确呈现和窗口生命周期是否安全。

## 5. c-desk 与 c-autocode

这两个目录目前不创建空文件。开始第一个真实任务时分别创建：

```text
apps/c-desk/
├── CMakeLists.txt
├── components/
├── frontends/
├── tests/
├── resources/
└── scripts/

apps/c-autocode/
├── CMakeLists.txt
├── components/
├── frontends/
├── tests/
├── resources/
└── scripts/
```

每个 App 自己拥有产品组件项目。只有两个 App 实际需要完全相同的能力，并且公开契约稳定，才把该能力提升到共享项目；不能通过复制 Verse 源文件完成复用。

## 6. 实施顺序

当前代码仍处于迁移中：Aether Markdown target 已起草，但 Verse 还未完整接线；标签、最近文件、保存全部仍在 LVGL 编排代码中；恢复草稿仍由 LVGL 目录实现；LVGL/NAppGUI 文件选择器仍未按本规划各自落位。以下是唯一目标实施顺序，不表示这些阶段已经完成。

1. 建立 `include/aether/markdown/`、`src/markdown/`、Platform 文件端口和 `tests/markdown/`；实现 `aether_markdown_document`、`aether_markdown_storage` 及真实文件后端。
2. 将 Verse LVGL/NAppGUI 和测试直接切换到 Aether Markdown 公共 API；删除 `Note`、`note_*`、`NOTE_*` 兼容头和 `components/inkora` 重复文档/存储实现。
3. 建立 `apps/verse/application/`，从前端抽出标签、最近文件、保存全部、关闭确认编排和草稿恢复策略；application 不依赖 UI toolkit。
4. 将 Win32 文件选择器、目录浏览、消息框、焦点、输入和控件逻辑分别放进 LVGL/NAppGUI frontend adapter；不得保留混合业务与 UI 的 `dialogs.c`。
5. 用同一组文档/storage 行为测试和 Verse application 用例验证；再分别做 LVGL/NAppGUI 最大化、紧凑窗口和原生文件对话框实窗场景。
6. 只有上述边界稳定后，才把 Verse 前端、application、产品资源和脚本整体整理到 `apps/verse/`；不得提前建立另一套目录或兼容层。
7. c-desk/c-autocode 开始真实任务时直接依赖 Aether Markdown，并只实现各自产品编排；真实共同标签语义成立后再评估 `aether_markdown_workspace`。

这是一条实施顺序，不是并行维护多套目录。每完成一步，文档只保留采用后的结构和剩余工作，不再保留“旧/新/兼容”三种目录称呼。
