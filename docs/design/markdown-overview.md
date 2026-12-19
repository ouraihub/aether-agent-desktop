# Aether Markdown 模块概要设计

## 1. 目标

Aether Markdown 是 Aether 应用框架的可选 C17 模块，为 Verse、c-desk、c-autocode 及其他需要 Markdown 编辑的 App 提供无 UI 文档和文件能力。

第一阶段交付两个可独立测试的 target：

- `aether_markdown_document`：文本、编辑、Unicode 光标、撤销/重做、dirty 和保存快照；
- `aether_markdown_storage`：UTF-8 Markdown 文件读取、BOM/换行保持、原子保存、外部修改冲突和同目录重命名。

模块不提供窗口、控件、菜单、主题、文件选择器、纸面渲染、标签路由、知识库索引、翻译任务或工作区权限策略。

## 2. 框架边界

```text
Aether Foundation / Platform / Infrastructure
                       ↑
        aether_markdown_document
                       ↑
        aether_markdown_storage
                       ↑
       Verse / c-desk / c-autocode
```

Aether Markdown 不属于 Aether Agent Core，不要求所有 App 链接。每个 App 直接依赖公开 target，并保留自己的产品编排和 UI。

## 3. 状态所有者

| 状态 | 所有者 | 线程 |
| --- | --- | --- |
| 文档正文、修订、光标和 dirty | `AetherMarkdownDocument` 调用方 | 调用方状态线程；对象不自行创建线程 |
| 磁盘基线、编码和换行属性 | 文档对象 | 与文档对象相同 |
| 文件读取/写入请求缓冲 | 调用方或应用工作线程 | 请求在提交前复制；存储函数不保留调用方临时指针 |
| UI 光标、布局、主题和对话框 | 各 App 前端 | UI 线程 |
| 标签、最近文件、保存全部、工作区权限 | 各 App 应用层 | 各 App 状态所有者 |

## 4. 第一阶段用户流程

1. App 创建零初始化文档对象并加载 UTF-8 文本。
2. App 提交完整文本或范围替换；文档对象更新修订和 dirty 状态。
3. App 请求保存快照；对象把当前文档编码到有界请求结构。
4. App 调用存储执行函数；存储使用临时文件和原子替换，检查预期磁盘基线。
5. App 将成功结果提交回文档对象；冲突或 IO 失败不清除 dirty 和原文件。

## 5. 明确未实现

- Markdown AST、标题/链接/表格解析；
- 通用多标签和保存全部；
- 持久最近文件和版本历史；
- 知识库索引、翻译任务和工作区树；
- 跨语言 ABI；
- UI 适配层。

这些功能按真实共同需求另行设计，不通过空 target 或占位 API 预建。

## 6. 验收出口

第一阶段完成必须证明：

- 框架默认构建不依赖 Markdown 或任何 UI；
- Markdown target 可独立构建和测试；
- Verse 使用 Aether target，不再编译第二份文档/存储实现；
- 编辑、撤销/重做、UTF-8、BOM/换行、原子保存、冲突和重命名行为回归通过；
- 文档对象和存储不包含 UI 类型、窗口句柄或 App 私有头。
