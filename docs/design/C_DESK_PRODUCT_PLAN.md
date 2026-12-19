# c-desk 产品规划

## 1. 定位与规划依据

c-desk 是 Aether 仓库中的第一个 AI 工作台类 C App 规划，不是 Aether 框架入口，也不是 Verse 的第二个前端。Aether 提供可按需依赖的 C17 技术与基础能力；c-desk 拥有自己的产品路由、数据目录、业务规则、设置、权限呈现和发布入口。

用户提供的启动台包含五个应用入口：

```text
对话 · 工作 · 笔记 · 知识库 · 翻译
```

这五个入口代表五类产品能力，不代表当前已有五个完整模块。当前 Zig Desk 源码已经实现了启动台路由、模型/Provider 设置、AI 对话、搜索设置、外观设置、日志入口和关闭链；“工作、笔记、知识库、翻译”仍是占位入口或规划能力。特别是笔记：Zig Desk 目前只是产品壳，尚未接入笔记核心；后续会从 Zig Ink 的纯逻辑中抽取 `zig-kit/note`，再由 Zig Desk 负责路由、标签、数据目录、保存协调和 AI 联动。规划按真实代码和产品边界制定，不把卡片截图当成已完成实现。

## 2. c-desk 的最终产品结构

```text
c-desk
├── launcher                 # 启动台、应用路由、标签和窗口级生命周期
├── conversation             # AI 对话、会话历史、流式结果、附件和取消
├── workbench                # 工作区、文件树、任务、终端和后台任务
├── notes                    # 笔记产品适配，依赖共享 Markdown 组件
├── knowledge                # 文档集合、索引、检索、来源和引用
├── translation              # 翻译任务、批处理、术语表和结果审查
├── settings                 # 模型服务、搜索、外观、日志和产品偏好
├── data                     # c-desk 数据目录、数据库和迁移
├── frontends                # c-desk UI 实现；UI 工具包可独立替换
├── tests                    # 无 UI、集成和实窗测试
└── scripts                  # c-desk 构建、验证和打包
```

`c-desk` 的产品模块共享一个应用组合根、一个受控数据目录和一个关闭协调器，但每个模块拥有自己的权威状态和用例接口。不能把所有模块状态塞进一个 Launcher 或 Manager。

## 3. 五类应用的职责边界

| 应用 | 用户目标 | 权威状态 | 首要依赖 | 不负责 |
| --- | --- | --- | --- | --- |
| **对话** | 与模型服务进行可取消、可恢复诊断的对话 | Conversation、Turn、Message、流式请求、附件引用 | Aether Runtime/Process/Network/Credentials；模型服务组件 | 工作区文件树、知识库索引、翻译批处理 |
| **工作** | 在项目工作区中打开文件、运行任务和观察结果 | Workspace、FileSnapshot、Task、Terminal、Watcher、结果代次 | Aether Path/Process/Executor；共享 Markdown 可选 | AI 会话历史和知识库文档关系 |
| **笔记** | 编辑和组织 Markdown 笔记，并可把内容交给对话/知识库 | NoteDocument、NoteCollection、标签/路由、保存状态 | `aether_markdown_document`、`aether_markdown_storage`、应用目录策略 | Inkora UI、Verse 菜单、Verse 纸面渲染 |
| **知识库** | 管理可检索的文档集合，并返回带来源的结果 | Collection、Source、IngestionJob、Index、Citation | Markdown/文本读取、索引存储、后台任务、权限 | 把所有工作区文件自动当作已授权知识 |
| **翻译** | 对文本或文档执行可审查的翻译任务 | TranslationJob、Segment、Glossary、Candidate、ReviewState | 文本片段、对话/Provider 能力、任务队列、保存 | 直接覆盖原文、无审核地批量替换文件 |

### 3.1 对话

Zig Desk 已有可复用的真实设计：主线程拥有 `State`，worker 只拥有不可变请求和 mailbox；请求输入在交给 worker 前复制；结果带有任务/会话代次；取消、终态、保存失败和关闭分别处理。c-desk 的 C 版本应复用这一行为原则，不能在 UI 回调中等待模型或直接操作网络。

第一阶段只承诺：模型选择、文本消息、流式输出、取消、失败提示、会话保存和关闭时停止后台工作。图片、联网搜索、复杂附件、上下文压缩和多 Runtime 只有真实协议与权限边界成立后再加入。

### 3.2 工作

工作是工作台能力，包含：

- 选择并校验工作区目录；
- 受限异步文件树加载；
- 打开 UTF-8 文本文件；
- 文件编辑和保存冲突保护；
- 任务、终端和后台结果；
- 关闭时停止 watcher、任务和进程，并丢弃过期结果。

文件树、目录监听、终端和进程不能放入共享 Markdown 组件。工作区文件可选择使用共享文档核心，但工作区权限、信任、Git、LSP、终端和任务策略由 c-desk 自己拥有。

### 3.3 笔记

笔记是五类应用中的文档入口，当前不等于已经实现的模块。Zig Desk 只提供启动台和产品组合壳；它未来会接入从 Zig Ink 抽取到 `zig-kit/note` 的无 UI 笔记核心，并由 Zig Desk 自己负责路由、标签、数据目录、保存协调、笔记与对话的关联和页面布局。Zig Desk 不直接依赖 Zig Ink 的 `App`、页面或窗口源码。

c-desk 的笔记模块沿用同一分层：c-desk 自己负责路由、标签、数据目录、保存协调、笔记与对话/知识库的关联和 UI；C 侧共享 Markdown 组件负责无 UI 文档状态和文件语义。C 与 Zig 不直接共享源代码或 ABI，先共享 UTF-8、编辑、撤销、保存、冲突和恢复等行为契约及测试场景。

笔记不得依赖 Verse、`VerseApp`、Inkora 菜单、Inkora 主题、LVGL/NAppGUI 私有头，也不得依赖 Zig Ink 的应用源码。Verse、c-desk 和 c-autocode 以后各自通过公开 Markdown 组件使用文档能力。

### 3.4 知识库

知识库不是笔记目录的别名。它要回答“哪些来源被纳入、何时索引、结果来自哪里、用户是否有权查看来源”。最小数据模型包括：

- `collection`：知识库集合和策略；
- `source`：文件、目录、URL 或手工内容的来源身份与版本；
- `ingestion_job`：读取、解析、分块、索引的任务状态；
- `document_chunk`：带来源版本和范围的索引单元；
- `citation`：向对话或用户结果返回的来源定位。

第一阶段只做本地 Markdown 文件集合和可重建索引，不接远程网页抓取，不把工作区全量自动纳入，不宣称语义搜索，直到索引算法、权限和结果排序有明确合同。

### 3.5 翻译

翻译不是“向对话发送一句提示词”。它需要可恢复的任务模型：输入文本被拆成有序 segment，保存原文摘要，记录翻译候选、模型/Provider、失败和审核状态。默认输出到新文档或结果面板，不覆盖原文件。

第一阶段只做单文档、有限文本、人工提交、逐段结果和显式保存；批量目录、术语表、并行任务和自动替换后置。模型不可用、取消、超时和部分完成必须保留可见状态。

## 4. C / Zig 应用资产关系

这套规划同时覆盖 C 版和 Zig 版应用，但 C 与 Zig 不直接共享源文件或 ABI。共享的是功能边界、行为契约、错误场景和可重复的测试样例。

| 应用 | 已有或计划能力 | 可复用资产 | 不直接复用 |
| --- | --- | --- | --- |
| **Zig Ink** | Markdown 笔记、编辑器、标签、工作区、恢复、搜索和大纲 | 从纯逻辑中抽取 `zig-kit/note` 的候选来源；UTF-8、选择、撤销、保存、恢复行为样例 | Zig Ink 的窗口、页面、菜单、NanoUI 控件和 `App` |
| **Zig Desk** | 启动台壳、Provider/模型设置、对话、搜索、外观；笔记入口尚未接入 | 组合根、后台 owner、取消/关闭规则；未来依赖 `zig-kit/note` | Zig Ink 页面和编辑器源码；笔记功能不能由占位卡片冒充完成 |
| **Zig AutoCode** | 工作台、项目文件、编辑器缓冲、Markdown 预览/导航、对话和后台任务 | 已有 `zigui_markdown`、工作台分层、文件/编辑/后台结果契约；与 C 侧共享行为样例 | AutoCode 宿主、`ui.EditBuffer`、项目树、LSP、Git、终端和 ZigUI 页面 |
| **Verse** | Inkora Markdown 产品和 LVGL/NAppGUI 双前端 | C 侧 `aether_markdown_document`/`aether_markdown_storage` 的首个真实消费者 | Inkora 菜单、纸面、主题成为共享组件 |
| **c-desk** | 五类应用工作台规划 | C 侧 Markdown 组件、Aether 后台/文件/进程技术能力 | Zig Desk 的源码、数据目录、UI 或 Zig 依赖 |
| **c-autocode** | C 版工作台规划 | C 侧 Markdown 组件的后续消费者；工作区保存行为可参考 AutoCode 契约 | Zig AutoCode 源码、ZigUI 控件和产品宿主 |

Zig AutoCode 的当前事实是：`zigui_markdown` 已有独立消费者和 Markdown 渲染/导航合同，但 `ui.EditBuffer` 仍属于 AutoCode 编辑器链路。这证明 Markdown 解析/渲染和编辑/保存/恢复不是同一个可直接搬运的组件。C 侧由 Aether 提供 `aether_markdown_document`、`aether_markdown_storage`，共同需求成立后再提供 `aether_markdown_parser`；各 App 自己实现工作区适配。Zig 侧继续按 `zig-kit/note`、`zigui_markdown` 和 AutoCode 宿主的实际边界演进。

C/Zig 共用资产的优先级：

1. 先共用 UTF-8、选择、撤销、保存、冲突、恢复和关闭场景的行为规格；
2. 再共用固定输入/输出 fixture，验证两种实现的结果一致；
3. 只有两种语言都确实需要稳定跨语言调用时，才单独评审窄 C ABI；不为提前复用建立 ABI。

## 5. 共享资产分层

```mermaid
flowchart TD
    A[Aether C framework]
    M[Shared Markdown components]
    D[c-desk]
    V[Verse]
    C[c-autocode]
    U[c-desk UI frontend]
    A --> M
    A --> D
    A --> V
    A --> C
    M --> D
    M --> V
    M --> C
    D --> U
```

### 4.1 Aether 框架

Aether 提供通用技术能力和可选应用模块：Foundation、Platform、路径、文件/进程端口、Executor、网络、凭据、日志以及 Markdown 文档模块。Aether 不拥有笔记、对话、知识库、翻译或 c-desk 的产品表结构和产品流程；这些由各 App 组合。

### 4.2 共享 Markdown 组件

Aether Markdown 模块放在 `include/aether/markdown/`、`src/markdown/` 和 `tests/markdown/`，是框架提供的可选公共能力。它不属于 Verse、c-desk 或 c-autocode，也不依赖任何 App：

```text
include/aether/markdown/
├── document.h      # 文档编辑、选择、撤销/重做、快照
├── storage.h       # 文件保存、冲突和恢复接口
└── parser.h        # 共同需求成立后加入
src/markdown/
├── document.c
├── storage.c
└── parser.c        # 共同需求成立后加入

tests/markdown/     # 无 UI 行为测试
```

第一阶段先实现 `aether_markdown_document` 和 `aether_markdown_storage`。标签、最近文件、保存全部、恢复副本和产品自动保存策略只有在 Verse、c-desk、c-autocode 的共同语义确认后才进入 `aether_markdown_workspace`。Inkora 菜单、纸面布局、主题、文件对话框、c-desk 路由和 c-autocode 工作区策略不进入 Markdown 模块。

共享组件可以依赖 Aether 公开技术 target，但不依赖任何 App、UI 框架、窗口句柄、数据库连接、秘密或产品数据目录。Verse、c-desk、c-autocode 都只能依赖公开 target，不能复制 Verse 源码。

## 6. c-desk 数据与存储规划

c-desk 拥有自己的数据根和数据库 schema，不复用 zig-desk、Verse 或其他 App 的真实数据目录。建议按职责分库或分 schema：

| 数据 | 初始所有者 | 说明 |
| --- | --- | --- |
| 产品设置 | `settings` | UI 外观、默认入口、行为偏好；保存失败保留草稿 |
| Provider/模型目录 | `conversation`/`settings` | 密钥只通过凭据端口访问，UI 不持有秘密 |
| 对话 | `conversation` | 会话、消息、附件引用、流式终态和诊断 ID |
| 工作区 | `workbench` | 工作区身份、最近项目、信任和文件视图状态 |
| 笔记 | `notes` | 笔记路径、标题、收藏/标签和产品元数据；正文由 Markdown 组件管理 |
| 知识库 | `knowledge` | 集合、来源版本、索引任务、分块和引用 |
| 翻译 | `translation` | 任务、segment、候选、审核状态和输出关系 |
| 日志 | Aether 日志基础设施 | 结构化诊断，不作为业务状态来源 |

迁移必须有 schema version、失败回滚和重启读回测试。秘密不进入普通 DTO、日志、索引或翻译任务文本的诊断字段。

## 6. 后台、权限和关闭边界

### 后台任务

每个长任务由其业务模块拥有：

- 对话拥有模型请求 worker；
- 工作拥有文件扫描、watcher、任务和终端 worker；
- 知识库拥有 ingestion/index worker；
- 翻译拥有 segment job；
- 笔记编辑本身保持 UI 线程轻量，保存交给应用/IO 执行域。

worker 只能持有复制后的输入和自己的结果邮箱。结果必须带 owner generation、request ID 和终态；页面关闭、切换标签或任务取消后，过期结果释放并丢弃，不能写入新页面。

### 权限

- 工作区路径和文件访问先通过 c-desk 的工作区策略，再交给 Aether 文件/进程能力；字符串前缀不构成安全隔离。
- 知识库只有明确加入的来源才可索引；查询结果必须保留来源和权限检查。
- 翻译写回文件必须是显式用户动作；默认新建结果，不覆盖原文。
- 对话 Provider/凭据使用 Aether 的凭据接口和 c-desk 的模型服务策略；UI 不读取秘密。
- 知识库、工作和翻译不能因为“后台任务”绕过工作区和文件权限。

### 关闭

关闭顺序固定为：停止接受新 intent → 标记关闭 → 请求取消对话/翻译/索引/工作任务 → 停止 watcher 和进程输入 → 排空或丢弃过期结果 → 关闭数据库和日志 → 销毁 UI。UI 线程不能无界等待 worker；每个 worker 都必须定义有限关闭行为和资源释放顺序。

## 7. 依赖关系

```text
Aether foundation/platform/infrastructure
                 ↑
shared Markdown components
                 ↑
        c-desk product modules
                 ↑
        c-desk UI frontend
```

c-desk 模块之间通过应用命令、快照和事件接口交互：

- `launcher` 只路由和管理标签，不拥有对话、工作、笔记内容；
- 页面只产生 intent 和读取 snapshot；
- 模块 owner 执行存储、后台任务和状态转换；
- UI 不直接访问 SQLite、文件、网络、进程或凭据；
- `settings` 提供设置用例，不成为所有模块的全局状态桶。

## 8. 分阶段实施

### C0：组合根和设置闭环

交付：c-desk 独立入口、数据根、启动台、设置页、模型服务列表、无秘密配置保存/重启读回、日志和关闭链。

验收：空数据根可创建；错误路径不创建错误数据库；保存失败保留草稿；重启读回正确配置；窗口关闭无遗留 worker/进程。

### C1：对话真实闭环

交付：一个真实或受控 Runtime Adapter、模型选择、文本消息、流式结果、取消、失败、重试和会话保存。

验收：UI 不等待 worker；旧 generation 结果丢弃；取消和关闭释放资源；不访问真实开发者密钥；loopback/隔离 Runtime 证据单独记录。

### C2：工作区单文件闭环

交付：选择工作区、异步文件树、打开 UTF-8 Markdown、编辑/撤销/保存、外部修改冲突和关闭清理。

验收：复用 `markdown_document`/`markdown_storage`；路径超范围拒绝；后台扫描结果带 generation；原文件冲突不覆盖。

### C3：笔记入口

交付：笔记列表、标签、多个 Markdown 文档、保存全部和笔记与对话引用。产品路由/元数据留在 c-desk，正文能力来自共享组件。

验收：笔记与工作区文件身份不混淆；两个前端或两个消费者的共同行为进入共享测试；失败不清除草稿。

### C4：知识库最小闭环

交付：本地 Markdown 集合、显式加入来源、可重建索引、检索结果和引用定位。

验收：来源版本可追踪；索引任务可取消/重建；结果包含来源；删除或撤销来源后不继续展示过期结果。

### C5：翻译最小闭环

交付：单文档分段翻译、任务进度、部分失败、逐段审查和另存结果。

验收：不覆盖原文；取消保留已完成 segment；Provider 失败有稳定错误；输出能重启恢复或明确丢弃。

### C6：工作台扩展

交付：任务/终端、搜索、Git/LSP 等按真实需求逐项加入。每项独立定义权限、后台 owner、关闭链和测试，不把所有工作台能力一次性塞入 c-desk 核心。

## 9. 当前明确不做的决策

以下内容不能从截图或现有 Zig Desk 代码推断，实施前需要独立设计和验证：

- 统一全文索引算法和数据库实现；
- 知识库是否支持网页/远程来源；
- 翻译 Provider 协议、批量并发和术语库格式；
- 工作区是否接 Git、LSP、终端及其权限范围；
- c-desk 最终 UI 工具包；
- Verse/c-desk 是否共享标签、最近文件和保存全部组件的完整合同；
- C 与 Zig 是否共享 ABI。

## 10. 规划结论

c-desk 的第一条实现顺序是：

```text
独立启动台
→ 设置与模型服务闭环
→ 对话闭环
→ 工作区单文件闭环
→ 笔记接入共享 Markdown
→ 知识库本地集合
→ 翻译单文档任务
→ 工作台扩展
```

这条顺序先验证产品组合、后台任务、数据目录、权限和关闭链，再扩展五个入口。共享资产从真实共同需求提取：Markdown 文档和保存语义可以由 Verse、c-desk、c-autocode 共同消费；知识库、翻译、工作台策略属于 c-desk，不能因为未来可能复用就提前塞进 Aether。
