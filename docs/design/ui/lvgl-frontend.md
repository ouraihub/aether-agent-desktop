# Verse LVGL frontend design

## 1. 状态与边界

状态：Verse Markdown frontend implementation；单栏支持正文就地编辑，分栏为源码与预览。表格编辑仍须使用源码。恢复的草稿不绑定原件。

目标是使用仓库内 LVGL 9.6.0、ISO C17 和 Windows driver 实现独立 Markdown 记录应用，视觉与交互基准为 Verse 的产品界面契约和已记录的交互验收。实施顺序、真实窗口验收和数据边界见 [Inkora-LVGL 复刻与记录框架实施手册](../../Inkora-LVGL复刻与记录框架实施手册.md)。

Frontend 只负责窗口、绘制、输入和视图投影。文档原文、编辑事务、撤销、Markdown 解析、保存和冲突保护必须由独立文档层及后续 Backend/Infrastructure 契约负责；不得用 LVGL 控件内容充当唯一文档模型。

## 2. 目标

- 独立、默认关闭的 Windows LVGL 记录应用入口。
- 1240×820 客户区基准下的欢迎页、侧栏、标签栏、阅读纸面、状态栏和主题菜单。
- 使用《雨后手记.md》完成真实 Markdown 解析排版：标题、段落、强调、引用、列表、任务、代码块、表格和链接。
- UTF-8 中文、英文、标点、换行、滚动和活动编辑段验证。
- 主题数据以 `docs/inkora-reference/themes.json` 为参考；先实现宣纸/墨夜，再扩展实际主题菜单。
- 空白笔记与会议纪要共享同一文档模型、编辑器、保存和主题能力。

## 3. 非目标

- 不复制或扩展与 Verse Markdown 编辑无关的产品页面、聊天布局或权限卡片。
- 不修改 `third_party/lvgl`，不引入 WebView、Electron、Chromium、HTML/CSS/JavaScript 运行时。
- 不把 `lv_textarea` 用作整篇富文本的文档模型；它只能作为活动段落或单元格的输入适配器。
- 不在 LVGL 页面中直接读取数据库、业务文件、Runtime 或 Backend 私有对象。
- 不宣称系统 IME、剪贴板、DPI、UIA、保存冲突、长文性能或三平台支持已完成，除非有真实证据。

## 4. 模块与依赖

| 能力 | 责任边界 |
| --- | --- |
| LVGL Adapter | 窗口、绘制、焦点、命中测试、滚动、输入控件和资源释放 |
| 文档内核 | UTF-8 原文、字节范围、编辑事务、撤销/重做、dirty/revision、选择映射 |
| Markdown 排版 | 块识别、行内标记、测量、换行、代码/表格布局和源文映射 |
| Backend/Infrastructure | 打开、保存、另存、冲突、恢复副本、权限和文件身份 |
| Platform Windows | Win32 窗口、字体、IME、剪贴板、DPI 和文件对话框 |

各层通过有界、拥有明确生命周期的 DTO/事件交接。后台结果按 document ID、view generation、request ID 和序号关联；关闭时先停止输入、退订和处理晚到载荷，再释放 LVGL 对象。

## 5. 构建与入口

```bat
call scripts\msvc-env.bat
cmake -S . -B build\verse-lvgl -G Ninja ^
  -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug ^
  -DAETHER_BUILD_FRAMEWORK=ON -DAETHER_BUILD_VERSE=ON -DVERSE_BUILD_LVGL=ON
cmake --build build\verse-lvgl --target verse_lvgl -j 6
```

`VERSE_BUILD_LVGL` 默认关闭。`verse_lvgl` 提供 Verse 的 LVGL frontend，不代表正式 Backend 接线、完整富文本编辑或工作区恢复。实现继续在 `apps/desktop/lvgl/` 内隔离，保持独立 `wWinMain` 和默认构建边界。

## 6. 首轮验收

1. 使用 Verse 内置 sample 或临时 Markdown 文件，不修改用户原件。
2. 运行 1240×820 客户区窗口，观察中文字体、标题/正文/代码字号、换行、滚动和关闭。
3. 用真实 Windows 中文输入法验证预编辑、候选提交、Esc 取消和候选窗位置。
4. 验证跨段选择、替换、连续退格、撤销/重做和 UTF-8 边界。
5. 记录原版与候选的真实截图、客户区矩形、布局锚点、未验证项和剩余差异。

构建通过、进程存活或静态截图均不能代替真实窗口和编辑行为验收。
