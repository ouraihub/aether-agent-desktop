# Windows GUI 测试框架接入指南

本文面向使用 `aether-windows-gui-tests` 的应用开发者、测试开发者和 AI 开发助手。
目标是让产品测试只描述业务流程，让框架统一负责桌面测试的生命周期、窗口所有权、输入、证据和清理。

## 1. 核心边界

框架负责通用测试流程：

```text
准备环境
→ 启动被测进程
→ 记录并接管 PID
→ 定位唯一主窗口
→ 设置 DPI、焦点和客户区尺寸
→ 采集基线证据
→ 执行业务步骤
→ 执行业务断言
→ 清理进程
→ 输出日志和报告
```

产品测试负责：

- 应用 EXE 和启动参数；
- 主窗口的已验证身份；
- 测试数据和临时工作区；
- 业务操作顺序；
- 用户可见结果断言；
- 文件、数据库或协议结果断言。

产品测试不应重复实现进程清理、窗口查找、焦点重试、DPI 截图、坐标边界检查或 PID 所有权校验。

## 2. 安装和运行

在 `tools/windows_gui` 目录执行：

```powershell
uv sync --extra dev
uv run pytest
uv run ruff check .
```

命令行 smoke 场景：

```powershell
uv run gui-test `
  --exe ..\..\build\table-ops\apps\desktop\lvgl\verse-lvgl.exe `
  --app-name verse `
  --window-class LVGL.Window `
  --window-title Verse `
  --scenario baseline `
  --evidence ..\..\build\gui-baseline
```

CLI 入口是：

```text
gui_testkit.entrypoints.cli:main
```

## 3. 推荐产品目录

在产品项目中建立自己的 GUI 测试目录：

```text
tests/gui/<product>/
├── conftest.py              # 产品 fixture 和 EXE 配置
├── README.md                # 产品场景说明
├── open_document.py         # 产品复用动作
├── editor_workflow.py       # 编辑业务场景
├── save_workflow.py         # 保存业务场景
└── evidence/                # 运行时输出，不提交生成物
```

`windows_gui` 保持独立，不放产品业务模块：

```text
tools/windows_gui/src/gui_testkit/
├── core/                    # 公共契约、错误、应用身份
├── runtime/                 # 进程和窗口生命周期编排
├── adapters/win32/          # Win32 平台实现
├── testing/                 # pytest 和场景注册
├── diagnostics/             # 日志和报告
└── entrypoints/             # CLI
```

## 4. pytest 接入模板

在产品测试的 `conftest.py` 加载框架 fixture：

```python
pytest_plugins = ["gui_testkit.testing.pytest_plugin"]
```

产品测试提供 EXE 和窗口身份。窗口类名和标题必须来自当前产品实窗验证，不得凭框架猜测。

```python
from pathlib import Path

import pytest

from gui_testkit import GenericFrontend, WindowSpec


@pytest.fixture
def executable() -> Path:
    return Path("build/verse-lvgl.exe").resolve()


@pytest.fixture
def frontend() -> GenericFrontend:
    return GenericFrontend(
        name="verse-lvgl",
        main_window=WindowSpec(
            class_name="LVGL.Window",
            title="Verse",
        ),
        launch_args=(),
    )
```

业务测试只保留动作和断言：

```python
def test_save_document(gui_session_factory, executable, frontend, tmp_path):
    source = tmp_path / "note.md"
    source.write_text("Before\n", encoding="utf-8")

    with gui_session_factory(
        executable,
        frontend,
        evidence_dir=tmp_path / "evidence",
        client_size=(1009, 696),
    ) as session:
        open_document(session, source)
        session.window.type_text("After", replace=True)
        session.window.send_key(ord("S"), ctrl=True)

        assert source.read_text(encoding="utf-8") == "After\n"
```

fixture 自动完成：

- 启动独立进程；
- 等待唯一匹配窗口；
- 检查窗口属于本次测试 PID；
- 设置焦点；
- 设置客户区尺寸；
- 写入 `baseline.png` 和 JSON sidecar；
- 记录交互 JSONL；
- 测试结束后关闭并回收本次进程。

应用需要隔离启动时，传入 `process_launcher=SubprocessLauncher(env_overrides=...)`。
`SubprocessLauncher` 从根包导入；覆盖项只传给被测子进程，不修改测试进程环境。
产品仍负责隔离 EXE 同目录配置和测试数据。初始化或业务失败时保留原错误；
若清理也失败，诊断附在原错误并写入 `run.jsonl`。pytest 不生成 CLI 的 `report.json`。

## 5. 公共接口契约

稳定公共入口：

```python
from gui_testkit import (
    FrontendAdapter,
    GenericFrontend,
    GuiSession,
    GuiTestError,
    ProcessLauncher,
    SubprocessLauncher,
    WindowDriver,
    WindowSnapshot,
    WindowSpec,
)
```

### 5.1 `WindowSpec`

```python
WindowSpec(
    class_name="LVGL.Window",
    title="Verse",
)
```

支持：

- `class_name`：精确窗口类名；
- `title`：精确窗口标题；
- `title_contains`：标题片段匹配。

至少提供一种身份条件。多个 PID 所属窗口同时匹配时框架抛出 `AmbiguousWindowError`，不会静默选择第一个。

### 5.2 `GenericFrontend`

```python
GenericFrontend(
    name="consumer-app",
    main_window=WindowSpec(title="Consumer"),
    launch_args=("--test-mode",),
)
```

它描述产品身份和启动参数，不包含业务动作。

### 5.3 `GuiSession`

框架 session 提供：

```python
session.window
session.pid
session.capture("after-save")
session.wait_window(WindowSpec(title="Open"))
session.wait_dialog("Open")
```

业务测试通过 `session.window` 执行通用桌面动作：

```python
session.window.focus()
session.window.resize_client(1000, 700)
session.window.click_client(400, 300)
session.window.hover_client(400, 300)
session.window.send_key(ord("S"), ctrl=True)
session.window.type_text("中文")
session.window.type_ascii("https://example.test/a")
session.window.screenshot(evidence / "state.png")
```

`type_ascii()` 用于 ASCII 数据，会绕过当前输入法。`type_text()` 使用剪贴板粘贴，
可输入中文，但也不能用于证明真实 IME 的候选、组合和提交行为。

### 5.4 `WindowDriver`

`WindowDriver` 是可替换抽象。Win32 实现位于：

```text
gui_testkit.adapters.win32.driver.Win32WindowDriver
```

未来其他平台或 UI 技术应实现同一协议，不应让产品业务依赖 Win32 专有函数。

## 6. 标准业务流程写法

推荐把重复动作提取成产品测试自己的业务组件：

```python
def open_document(session: GuiSession, path: Path) -> None:
    session.window.click_client(120, 68)
    session.window.type_text(str(path))
    session.window.send_key(13)
```

场景只编排业务：

```python
def test_link_insert(session, note):
    open_document(session, note)
    select_text(session, "example")
    click_insert_link(session)
    fill_link_dialog(session)
    assert note.read_text(encoding="utf-8") == expected_markdown
```

不要把以下内容复制到每个产品场景：

```python
subprocess.Popen(...)
EnumWindows(...)
SetForegroundWindow(...)
PostMessage(WM_CLOSE, ...)
ImageGrab.grab(...)
```

这些都属于框架层。

## 7. 证据、日志和断言

每个场景应同时验证：

1. 用户可见状态；
2. 产品持久化结果；
3. 失败时可定位的证据。

框架自动生成：

```text
run.jsonl
baseline.png
baseline.png.json
其他场景截图及 sidecar
```

交互日志包含：

- `focus` / `focus_failed`；
- `resize_client`；
- `click_client`；
- `hover_client`；
- `send_key`；
- `type_text` / `type_ascii`；
- `click_control`；
- `enumerate_controls`；
- `screenshot`；
- `pointer_rejected`。

截图只能证明画面出现，不能单独证明保存、撤销、取消、恢复或文件写入成功。业务测试必须断言真实结果。

## 8. 原生对话框规则

原生文件对话框通过本次 PID、窗口类名和标题定位。控件通过类名和可见文字定位：

```python
dialog = session.wait_dialog("打开")
dialog.set_filename(str(source))
```

规则：

- 不使用桌面绝对坐标点击原生对话框；
- 先确认 Edit 和 Button 控件存在；
- 取消和提交都必须有独立断言；
- 对话框超时应报告控件列表和临时目录；
- 不把对话框未打开转换成业务断言失败。

## 9. AI 开发助手接入规则

AI 修改或新增产品 GUI 测试时必须遵守：

1. 先读取本指南和 `docs/GUI_AUTOMATION.md`；
2. 先确认产品 EXE、窗口类名、窗口标题和启动参数；
3. 复用 `gui_session_factory`，不要重新实现进程和窗口生命周期；
4. 产品业务动作放在 `tests/gui/<product>/`；
5. URL、路径、Markdown 标记使用 `type_ascii()`；
6. 每个独立业务流程使用独立测试入口；
7. 不要重复运行已经通过的独立场景；
8. 失败时区分测试工具失败、窗口焦点失败、产品交互失败和业务断言失败；
9. GUI 测试必须清理自己启动的进程；
10. 交付前运行 pytest、ruff，并检查证据和文件结果。

## 10. 反模式

### 反模式：连接到用户已经打开的应用

```python
# 禁止：按进程名查找并操作用户实例
```

必须由框架启动独立进程并按 PID 接管。

### 反模式：按进程名结束程序

```python
# 禁止：taskkill /IM verse.exe
```

只能关闭当前测试记录的 PID 所属窗口和进程。

### 反模式：依赖固定桌面坐标定位原生对话框

必须按窗口和控件身份定位，桌面坐标只用于产品自绘客户区中已验证的业务控件。

### 反模式：用截图作为唯一断言

截图是证据，不是业务成功证明。必须同时断言文件内容、应用状态或公开结果。

### 反模式：把平台实现泄漏给业务场景

业务场景依赖 `WindowDriver`；Win32 特殊能力只能放在适配层或框架扩展中。

## 11. 接入完成清单

- [ ] 产品测试目录位于 `tests/gui/<product>/`；
- [ ] 产品提供 `FrontendAdapter` 或 `GenericFrontend`；
- [ ] 主窗口类名和标题已通过实窗验证；
- [ ] 使用 `gui_session_factory`；
- [ ] 业务动作和断言留在产品测试；
- [ ] 文件和用户可见结果都有断言；
- [ ] 使用临时目录，不污染用户数据；
- [ ] 原生对话框按控件身份操作；
- [ ] GUI 进程由框架启动和清理；
- [ ] `uv run pytest` 通过；
- [ ] `uv run ruff check .` 通过；
- [ ] 失败证据包含截图、sidecar 和 `run.jsonl`。
