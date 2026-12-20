# Windows GUI test toolkit

`aether-windows-gui-tests` is a reusable black-box GUI toolkit for all Aether
and related desktop applications. It standardizes the simple mechanics that
otherwise get reimplemented in every project:

- process launch and PID ownership;
- Win32 window discovery and ownership checks;
- focus, DPI, geometry, pointer and keyboard operations;
- native dialog and control discovery;
- screenshots with geometry sidecars;
- JSONL diagnostics, machine-readable reports and guaranteed cleanup.

The toolkit contains no application-specific business behavior. Product-specific
scenarios compose the public protocols from their own project.

## Integration guide

完整接入规范、目录布局、公共契约、pytest 模板、AI 集成规则和反模式见：

[docs/INTEGRATION_GUIDE.md](docs/INTEGRATION_GUIDE.md)

## uv workflow

Run commands from this directory:

```powershell
uv sync --extra dev
uv run gui-test --help
uv run pytest
uv run ruff check .
```

The project pins Python 3.13, `pywin32`, Pillow, pytest and ruff in
`pyproject.toml`/`uv.lock`.

## Generic CLI contract

The same command works for every application. The product supplies its EXE,
application name and verified main-window identity:

```powershell
uv run gui-test `
  --exe <application.exe> `
  --app-name <application-name> `
  --window-class <verified-window-class> `
  --window-title <verified-window-title> `
  --scenario baseline `
  --evidence build\gui-evidence
```

Use `--window-title-contains` instead of `--window-title` when the title has a
variable document name. `--arg value` may be repeated for application launch
arguments. Do not provide both title forms. The class and title must come from
the current application build or an explicit product contract; do not guess
from another framework.

Exit codes are stable: `0` passed, `1` scenario assertion failed, `2`
configuration error, `3` GUI automation error, and `4` cleanup error. Every run
writes `report.json`, `run.jsonl`, a window screenshot and its JSON sidecar.

## Package architecture

源码按职责分层，产品只依赖根包的稳定公共入口：

```text
src/gui_testkit/
├── core/                 # 契约、错误、应用身份
├── runtime/              # 生命周期编排
├── adapters/win32/       # Win32 具体实现
├── testing/              # pytest 和场景注册
├── diagnostics/          # 日志和报告
└── entrypoints/          # CLI
```

详细接入规则见 [docs/INTEGRATION_GUIDE.md](docs/INTEGRATION_GUIDE.md)。

The framework standardizes mechanics and failure handling; each product owns
its selectors, user workflow and assertions under its own
`tests/gui/<product>/` directory. A screenshot is evidence, not a pass by
itself. Scenarios must also assert user-visible and filesystem results.

## Pytest integration

Load `gui_testkit.testing.pytest_plugin` from the product test `conftest.py`. Product
tests provide executable identity, launch arguments and business actions; the
fixture owns process startup, unique window discovery, focus, optional client
sizing, baseline evidence and guaranteed cleanup:

```python
pytest_plugins = ["gui_testkit.testing.pytest_plugin"]


def test_document_flow(gui_session_factory, executable, frontend, tmp_path):
    with gui_session_factory(
        executable,
        frontend,
        evidence_dir=tmp_path / "evidence",
        client_size=(1000, 700),
    ) as session:
        # Product-specific actions and assertions start here.
        session.window.click_client(400, 300)
```

Every driver operation writes a structured `interaction` event to the session
JSONL log. Focus errors include target and foreground HWND/PID/title, thread,
visibility and minimized state. Window discovery fails explicitly when more
than one PID-owned HWND matches a selector; narrow the product's `WindowSpec`
instead of depending on EnumWindows order. Product tests provide the business
workflow and assertions inside the session context; they do not repeat process,
focus, sizing, baseline capture, or cleanup steps.
