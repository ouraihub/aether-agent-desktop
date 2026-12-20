# Aether Markdown 模块详细设计

## 1. 范围与来源

本设计把 Verse/Inkora 当前已存在的文档与 Win32 Markdown 存储能力提炼为 Aether 可选模块。来源为：

- `components/inkora/document/notebook.c/.h`；
- `components/inkora/storage/files_win32.c`；
- `tests/e2e/verse_test.c` 的编辑、保存、冲突、重命名和恢复场景。

当前状态：本文件描述目标设计，尚未按此结构完成源码迁移。现有 Inkora/Verse 实现仅作为行为来源和回归依据，不构成目标目录或旧 API 兼容要求。

第一阶段实现 UI 无关的 `document` 与文件路径 storage contract。具体文件 I/O 由 Aether Platform/Infrastructure file backend 执行；文件选择器、目录枚举、Win32/NAppGUI 对话框和消息框由 Verse 各自前端适配。Inkora 菜单、标签、最近文件、保存全部、纸面渲染和草稿恢复策略不进入 Aether Markdown。

## 2. Target 与所有权落位

```text
include/aether/markdown/document.h
include/aether/markdown/storage.h
src/markdown/document.c
src/markdown/storage.c
src/platform/windows/markdown_file.c       # Windows 文件系统后端
apps/verse/application/                    # 标签、最近、保存全部、恢复策略
apps/verse/frontends/lvgl/                 # LVGL 输入和 Win32 文件对话框
apps/verse/frontends/nappgui/              # NAppGUI 控件和文件对话框适配
 tests/markdown/                           # 无 UI 行为测试
```

Target：

- `aether_markdown_document`：纯文档状态、编辑、选择和撤销/重做；
- `aether_markdown_storage`：具体文件请求、编码/换行和冲突合同；不枚举目录、不创建线程、不显示 UI；
- `aether_platform` 的 Windows 文件后端提供具体路径的原子读写/重命名；未实现平台显式返回 NOT_SUPPORTED。

Win32 文件选择器、目录浏览和资源管理器定位是窗口交互，分别放在 LVGL/NAppGUI frontend adapter。它们先由用户选出路径，再提交 Aether Markdown storage 请求。

Verse 的 `application/` 拥有标签、最近文件、保存全部顺序/停止规则、最后关闭文档和恢复草稿策略。恢复记录格式和产品数据位置不属于 Aether Markdown；恢复过程用 `AetherMarkdownDocument` 的公共 API。

## 3. 文档对象

第一阶段允许文档对象保持可分配的公开结构，以便无 UI 调用方在栈上创建并支持现有 Verse 迁移。结构字段不作为稳定 ABI；公开函数是稳定边界。后续在两个消费者完成迁移后再改成不透明对象。

```c
typedef struct AetherMarkdownRevision {
    char *text;
    int32_t cursor;
    int32_t anchor;
} AetherMarkdownRevision;

typedef struct AetherMarkdownDocument {
    wchar_t path[AETHER_MARKDOWN_PATH];
    char baseline[AETHER_MARKDOWN_BYTES];
    AetherMarkdownRevision history[AETHER_MARKDOWN_HISTORY];
    int index;
    int last;
    bool crlf;
    bool bom;
    uint64_t change;
    bool recovered;
} AetherMarkdownDocument;
```

不变量：

- 对象零初始化后可以传给 `aether_markdown_document_start`；
- `history[0..last]` 的 `text` 都是拥有的 NUL 结尾 UTF-8 文本；
- `index` 在 `[0,last]`；
- 文本使用 LF 归一化存于对象，原始 BOM/换行属性单独保留；
- `baseline` 保存最近一次成功磁盘快照的原始 UTF-8 字节；
- `dirty` 由当前文本与 baseline 比较得到；recovered 文档始终 dirty；
- 调用方拥有对象，调用方负责最终 clear；对象不创建线程。

当前行为上限保留：正文小于 `AETHER_MARKDOWN_BYTES`，历史最多
`AETHER_MARKDOWN_HISTORY` 条，Windows 路径最多 `AETHER_MARKDOWN_PATH` 个宽字符。

## 4. 文档 API

```c
void aether_markdown_document_clear(AetherMarkdownDocument *document);
bool aether_markdown_document_start(
    AetherMarkdownDocument *document, const char *source, bool template_document);
const char *aether_markdown_document_text(
    const AetherMarkdownDocument *document);
bool aether_markdown_document_edit(
    AetherMarkdownDocument *document, const char *text, int32_t cursor);
bool aether_markdown_document_replace(
    AetherMarkdownDocument *document, int32_t first, int32_t last,
    const char *value);
bool aether_markdown_document_step(
    AetherMarkdownDocument *document, int direction);
bool aether_markdown_document_dirty(
    const AetherMarkdownDocument *document);
size_t aether_markdown_document_offset(const char *text, int32_t position);
int32_t aether_markdown_document_length(const char *text);
uint32_t aether_markdown_document_word_count(const char *text);
```

字符串合同：输入为调用期间借用的 UTF-8、NUL 结尾字符串；函数不保存输入指针。输出 `document_text` 借用文档对象，直到下一次改变对象或 clear。位置单位为 Unicode scalar，不是 UTF-8 字节。

编辑失败时不改变正文、历史或 dirty。撤销/重做只改变当前历史索引和 change 计数，不复制历史文本。新编辑会丢弃当前索引之后的 redo 分支。

### 4.1 行内格式与选择区

`include/aether/markdown/inline.h` 提供同步、无 UI 的行内格式分析和编辑计划。源文档借用至模型销毁；半开范围使用 UTF-8 字节偏移，调用方负责将文档的 Unicode scalar 选区转换。编辑输出写入调用方缓冲区，提交到文档历史后才改变内容；失败不提交。模型只读，可并行读取，创建、销毁由调用方协调。

Verse 内联工具栏使用 CommonMark 的星号、下划线强调及等长反引号，GFM 删除线，以及显式扩展 `<u>…</u>` 和 `==…==`。允许组合显示；代码内部不解析格式。工具栏不向代码正文叠加其他格式，不将已有富文本隐式转成代码。仅支持单行选区；表格、代码块、公式正文与部分覆盖的样式定界符不得被编辑命令破坏。清除仅处理已解析的六类样式；必要时转义被解除代码样式的字面符号。编辑计划会重新解析结果，若原可见文字或未操作的样式发生变化则拒绝提交。没有宣称整份文档通过 CommonMark/GFM 一致性测试。

解析、状态和编辑计划位于 `src/markdown/`，借鉴定界符配对和索引流程，不引入 MD4C 代码、库或构建依赖。相同长度的反引号运行通过源码索引配对，不逐一反复扫到行尾。生成的 `inline_unicode.inc` 仅含 Unicode `P`/`S` 连续区间数据，可由 Bun 从 Unicode 属性正则 `/[\p{P}\p{S}]/u` 枚举 Unicode 标量重新生成。LVGL 只映射绘制属性并用 Verse application 提交一笔可撤销事务。

## 5. 存储请求与文件端口

```c
typedef enum AetherMarkdownStorageOperation {
    AETHER_MARKDOWN_LOAD,
    AETHER_MARKDOWN_SAVE,
    AETHER_MARKDOWN_RENAME
} AetherMarkdownStorageOperation;

typedef enum AetherMarkdownStorageResult {
    AETHER_MARKDOWN_DONE,
    AETHER_MARKDOWN_CONFLICT,
    AETHER_MARKDOWN_IO_ERROR,
    AETHER_MARKDOWN_INVALID_TEXT,
    AETHER_MARKDOWN_LIMIT,
    AETHER_MARKDOWN_NOT_SUPPORTED
} AetherMarkdownStorageResult;

typedef struct AetherMarkdownStorageRequest {
    AetherMarkdownStorageOperation operation;
    wchar_t path[AETHER_MARKDOWN_PATH];
    wchar_t destination[AETHER_MARKDOWN_PATH];
    char bytes[AETHER_MARKDOWN_BYTES];
    char expected[AETHER_MARKDOWN_BYTES];
    bool replace;
    AetherMarkdownStorageResult result;
} AetherMarkdownStorageRequest;
```

API：

```c
bool aether_markdown_document_prepare_save(
    const AetherMarkdownDocument *document,
    AetherMarkdownStorageRequest *request);
AetherMarkdownStorageResult aether_markdown_document_finish_storage(
    AetherMarkdownDocument *document,
    const AetherMarkdownStorageRequest *request);
AetherMarkdownStorageResult aether_markdown_storage_execute(
    AetherMarkdownStorageRequest *request);
```

`prepare_save` 复制当前文档快照到 request；调用方可把 request 转移给自己的执行域。`storage_execute` 对 request 指定的单个路径执行读/写/重命名，不枚举目录、不创建线程、不访问 UI、不保存 request 指针。`finish_storage` 由文档状态 owner 调用：失败不改变文档；成功保存更新 baseline/path/recovered；成功加载替换文本和 baseline；成功重命名只更新 path。

request 在操作期间由调用方拥有，执行完成后才能释放。Aether storage 不规定执行线程；UI 线程不得等待长时间 IO。具体文件系统端口及 Windows 实现由 Platform/Infrastructure target 提供。

## 6. 文件语义

- storage 接受调用方已经选择并验证格式的具体路径；
- 平台文件后端拒绝备用数据流、重解析点和超长路径；
- 读取必须是 UTF-8，可带 BOM；混合换行拒绝；
- 文档内部使用 LF，保存按原文件 BOM/CRLF 属性恢复；
- 保存先写同目录临时文件、Flush，再原子替换或移动；
- 替换保存前重新读取路径并比较 expected baseline；不同则返回 CONFLICT；
- 另存为不覆盖已有文件；目标存在返回 CONFLICT；
- 重命名只允许同目录、Markdown 扩展名、无路径遍历字符和不覆盖；重命名前比较 expected baseline；
- 任何失败都保留原文件和文档 dirty 状态。

## 7. 线程、关闭与错误

文档对象不是线程安全对象。一个状态 owner 串行调用 document API。存储 request 可以在线程中执行，但完成结果必须复制/转移回 owner，再调用 finish。UI 线程不能等待 IO；关闭先停止新请求，取消/等待由 App 的执行域处理，最后释放 request 和 document。

错误只通过返回值表达。UI 文案由 App 映射，不写入共享模块。共享模块不得记录重复业务日志；需要诊断时由 App 在边界建立 operation。

## 8. Verse 落位与实施顺序

### 当前代码状态

当前实现尚未完成结构迁移：文档 API 已部分命名为 `aether_markdown_*`，但 Verse 调用方仍有旧 `Note`/`note_*` 名称；Aether Markdown target 已起草，存储请求/Platform 文件端口仍未收敛；恢复草稿仍在 `apps/desktop/lvgl/recovery.c`；标签、最近文件、保存全部仍在 `dialogs.c`/`shell.h`；前端源文件仍未落入本规划的 `apps/verse/frontends/`。

### 分阶段实施

1. **框架文档核心**：完成 `document.h/.c`，纯 C 测试覆盖 UTF-8、Unicode scalar、撤销/重做、dirty 和容量边界。
2. **框架存储合同与平台后端**：明确 Markdown storage 与 Platform 文件端口的接口；具体路径读写、原子替换、冲突及重命名由 Platform/Infrastructure 后端实现。禁止让公开 API 和实际所有者分离。
3. **Verse application**：建立 `apps/verse/application/`，抽离标签、最近文件、最后关闭、保存全部、关闭确认和草稿恢复策略；该层只依赖 Markdown/平台接口，不持有 UI 对象。
4. **两个前端适配**：LVGL 和 NAppGUI 分别接入 Verse application；各自拥有控件、输入、焦点、窗口和原生文件选择器。两端不得调用对方或直接操作共享私有状态。
5. **移除重复实现**：删除旧 notebook/files/recovery 混合目录、旧 `Note`/`note_*` 命名、重复 target 和旧构建路径；不留兼容头或宏。
6. **统一验收**：同一无 UI 用例在 Framework/Markdown 层通过；同一临时文件矩阵在 Verse application 层通过；两个 UI 分别实测最大化、紧凑布局、文件对话框、输入和关闭。
7. **消费验证**：c-desk 与 c-autocode 开始真实 Markdown 编辑用例时直接依赖同一 Aether Markdown target；它们各自保留标签/工作区策略。共同 workspace 规则出现后再评审新接口。

```text
apps/verse/application/
├── document_tabs.c       # 标签、活动项、关闭顺序
├── file_commands.c       # 最近文件、重开、保存全部编排
└── recovery.c            # Verse 草稿目录、租约、恢复和清理策略

apps/verse/frontends/lvgl/
├── file_dialogs.c        # Win32 打开/另存/重命名/目录选择器
└── ...                   # LVGL 控件、IME、焦点和绘制

apps/verse/frontends/nappgui/
├── file_dialogs.c        # NAppGUI 文件选择器适配
└── ...                   # NAppGUI 控件、输入和绘制
```

按顺序实施：

1. 建立 Aether `document`/`storage` 公共头和 targets；所有调用方直接使用 `AetherMarkdown*` 类型与 `aether_markdown_*` 函数，不定义旧类型或宏别名；
2. 将 UTF-8 文档、编辑历史和保存快照实现迁入 `src/markdown/`；
3. 将 Markdown 请求协调留在 `src/markdown/storage.c`，具体文件 I/O 通过 Aether Platform/Infrastructure 端口实现；
4. 把 Verse 标签、活动项、最近文件、保存全部、最后关闭和草稿恢复策略放入 `apps/verse/application/`；
5. 把 LVGL 控件/IME/焦点/Win32 对话框放入 `apps/verse/frontends/lvgl/`，NAppGUI 控件/输入/文件选择器放入 `apps/verse/frontends/nappgui/`；
6. 删除 `components/inkora` 文档/存储实现及所有 `Note`、`note_*` 旧公共命名；
7. 以同一文档/存储测试和 Verse application 用例验证两个前端，并分别做最大化/紧凑实窗回归。

共享 Markdown 模块不拥有 Verse 标签或恢复策略。只有 c-desk/c-autocode 接入后发现相同标签/保存语义，才单独设计 `aether_markdown_workspace`。

## 9. 验收

必须覆盖：空文档、中文和非 BMP、范围替换、撤销/重做分支、历史上限、BOM、LF/CRLF、无效 UTF-8、混合换行、超限文本、保存成功、保存失败、外部修改冲突、另存目标冲突、同目录重命名成功/冲突、部分初始化 clear。
