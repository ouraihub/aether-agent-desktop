"""Run the same open/edit/undo/redo/save workflow on a Verse frontend."""

from __future__ import annotations

import argparse
import sys
import tempfile
import time
from pathlib import Path

from gui_testkit import GenericFrontend, GuiSession, WindowSpec
from gui_testkit.errors import ScenarioAssertionError
from gui_testkit.win32_driver import owned_windows


OPEN_TITLES = ("打开", "打开 Markdown", "Open")


def wait_open_dialog(session: GuiSession):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        for title in OPEN_TITLES:
            try:
                return session.wait_window(
                    WindowSpec(class_name="#32770", title=title), timeout=0.2
                )
            except Exception:
                pass
        time.sleep(0.05)
    import win32gui

    windows = [
        (win32gui.GetClassName(hwnd), win32gui.GetWindowText(hwnd))
        for hwnd in owned_windows(session.pid, visible_only=False)
    ]
    raise ScenarioAssertionError(
        f"Open dialog was not found for the owned PID; windows={windows!r}"
    )


def open_document(session: GuiSession, frontend: str, path: Path) -> None:
    assert session.window is not None
    if frontend == "lvgl":
        session.window.send_key(ord("O"), ctrl=True)
    else:
        session.window.click_client(780, 468)
    dialog = wait_open_dialog(session)
    dialog.set_filename(str(path))
    time.sleep(0.5)


def edit_document(session: GuiSession, frontend: str, value: str) -> None:
    assert session.window is not None
    if frontend == "lvgl":
        session.window.click_client(700, 300)
        session.window.type_text(value, replace=True)
    else:
        session.window.click_client(400, 150)
        session.window.type_text(value, replace=True)
    time.sleep(0.3)


def undo_redo(session: GuiSession, frontend: str) -> None:
    assert session.window is not None
    if frontend == "lvgl":
        session.window.send_key(ord("Z"), ctrl=True)
        time.sleep(0.2)
        session.window.send_key(ord("Y"), ctrl=True)
    else:
        session.window.click_control("撤销")
        time.sleep(0.2)
        session.window.click_control("重做")
    time.sleep(0.3)


def save_document(session: GuiSession, frontend: str) -> None:
    assert session.window is not None
    if frontend == "lvgl":
        session.window.send_key(ord("S"), ctrl=True)
    else:
        session.window.click_control("保存")
    time.sleep(0.5)


def run(executable: Path, frontend: str, evidence: Path) -> None:
    if frontend == "lvgl":
        identity = WindowSpec(class_name="LVGL.Window", title="Verse")
    elif frontend == "nappgui":
        identity = WindowSpec(title="Verse NAppGUI")
    else:
        raise ValueError(f"Unsupported frontend: {frontend}")

    with tempfile.TemporaryDirectory(prefix="verse-gui-") as directory:
        source = Path(directory) / "workflow.md"
        source.write_text("Original\n", encoding="utf-8", newline="")
        frontend_identity = GenericFrontend(
            name=f"verse-{frontend}", main_window=identity
        )
        import logging

        with GuiSession(
            executable,
            frontend_identity,
            evidence,
            logging.getLogger(f"verse.gui.{frontend}"),
        ) as session:
            assert session.window is not None
            session.window.focus()
            time.sleep(0.2)
            session.capture("before-open")
            open_document(session, frontend, source)
            session.capture("after-open")
            edit_document(session, frontend, "Edited\n")
            undo_redo(session, frontend)
            save_document(session, frontend)
            session.capture("after-save")
            if source.read_text(encoding="utf-8") != "Edited\n":
                raise ScenarioAssertionError(
                    f"{frontend} did not persist the expected bytes"
                )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--frontend", choices=("lvgl", "nappgui"), required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args(argv)
    args.evidence.mkdir(parents=True, exist_ok=True)
    run(args.exe, args.frontend, args.evidence)
    return 0


if __name__ == "__main__":
    sys.exit(main())
