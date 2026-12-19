# Windows GUI automation toolkit contract

This document belongs to the standalone `windows_gui` project. It defines the
reusable mechanics and evidence rules for black-box Windows desktop testing.
Product-specific scenarios stay in the consuming application's own test
project.

## Toolchain

```powershell
uv sync --extra dev
uv run gui-test --help
uv run pytest
uv run ruff check .
```

The project uses a Windows Python environment with `pywin32` and Pillow. The
locked project dependencies are in `pyproject.toml` and `uv.lock`.

Do not mix PowerShell process commands into Bash. Launch an EXE through the
Python session. Do not attach to an already running user instance.

## Process and window ownership

Each scenario starts one target executable and records the returned PID. The
window must be discovered through `EnumWindows` and
`GetWindowThreadProcessId`, then matched by the consuming application's
verified class, title, or title fragment.

Every operation checks that the HWND still exists, still belongs to the owned
PID, and has foreground focus. Coordinate operations check that the hit-test
ancestor belongs to the target window. Never close processes by process name.

Cleanup closes only top-level windows owned by the recorded PID, waits for the
process, and terminates that same PID only after the bounded wait expires.
Cleanup runs after assertion and automation failures.

## Native dialogs

Native file dialogs are discovered by the owned PID, class and title. Controls
are enumerated by class and visible text. Product scenarios must verify that
the filename edit and action button exist before sending `WM_SETTEXT` or
`BM_CLICK`; they must not guess desktop coordinates.

A dialog failure records the PID, window title, control list and temporary test
directory. A timeout is not silently converted into a product assertion.

## Scenario sequence

1. Start an isolated process and record its PID.
2. Wait for the verified main window.
3. Set DPI awareness and client geometry.
4. Capture the baseline window and its metadata sidecar.
5. Recheck focus and ownership before each input action.
6. Use a unique temporary directory for file workflows.
7. Assert both user-visible results and filesystem results.
8. Always clean up the owned PID and record its exit status.

A screenshot proves visibility only. It does not prove that opening, editing,
saving, cancellation, conflict handling or recovery succeeded.

## Evidence

Each run writes `report.json`, `run.jsonl`, screenshots and screenshot JSON
sidecars under the requested evidence directory. Reports contain the EXE path,
PID, HWND, client rectangle, DPI, operation steps, assertion result and cleanup
status.

Failed automation must not leave a test process, temporary lock or user-file
mutation. Product scenarios own their temporary fixtures and their product
assertions; this toolkit owns process/window mechanics and evidence.
