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

## Architecture

- `contracts.py`: replaceable `ProcessLauncher`, `WindowDriver` and
  `FrontendAdapter` protocols plus immutable observations.
- `frontend.py`: generic application identity supplied by a caller.
- `session.py`: owns one spawned PID, waits for its matching main window and
  closes only that PID's top-level windows in `finally`.
- `win32_driver.py`: concrete Win32 mechanics; HWND ownership and focus checks
  happen here.
- `logging.py` and `reports.py`: structured JSONL diagnostics and results.
- `scenarios.py`: generic scenario registry; the package ships only a baseline
  lifecycle/screenshot smoke.

The reuse boundary is deliberate: the toolkit standardizes mechanics and
failure handling; each product owns its selectors, user workflow and assertions
under its own `tests/gui/<product>/` directory. A screenshot is evidence, not a
pass by itself. Scenarios must also assert user-visible and filesystem results.
