"""Exercise the Verse link toolbar on an empty document and a selection."""

from __future__ import annotations

import argparse
import time
from pathlib import Path

import win32clipboard
import win32con
from pywintypes import error as Win32Error

from pycore.gui import GenericFrontend, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from editor_workflow import EditorWorkflow
from modal_toolbar import (
    CLIENT_SIZE, LINK_ACTION_Y, LINK_CANCEL_X, LINK_INSERT_X, LINK_X, TOOLBAR_Y,
    capture, close_modal, scrim_changed,
)
from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


INSERT = (LINK_INSERT_X, LINK_ACTION_Y)
CANCEL = (LINK_CANCEL_X, LINK_ACTION_Y)
CLOSE = (707, 251)


def open_link(workflow: EditorWorkflow, step: str):
    window, evidence = workflow.window, workflow.evidence
    before = capture(window, evidence / f"{step}-before.png")
    window.click_client(LINK_X, TOOLBAR_Y)
    opened = capture(window, evidence / f"{step}-open.png")
    assert scrim_changed(before, opened), f"{step}: link toolbar did not open"
    return before


def read_source(workflow: EditorWorkflow, expected: str) -> None:
    workflow.window.send_key(0xBF, ctrl=True)
    workflow.settle()
    workflow.select_all()
    marker = "not copied yet"
    deadline = time.monotonic() + 2
    while True:
        try:
            win32clipboard.OpenClipboard()
            break
        except Win32Error as exc:
            if exc.winerror != 5 or time.monotonic() >= deadline:
                raise
            time.sleep(0.025)
    try:
        win32clipboard.EmptyClipboard()
        win32clipboard.SetClipboardText(marker, win32con.CF_UNICODETEXT)
    finally:
        win32clipboard.CloseClipboard()
    workflow.window.send_key(ord("C"), ctrl=True)
    workflow.settle()
    win32clipboard.OpenClipboard()
    try:
        actual = win32clipboard.GetClipboardData(win32con.CF_UNICODETEXT)
    finally:
        win32clipboard.CloseClipboard()
    assert actual.rstrip("\x00") == expected, (
        f"expected {expected!r}, got {actual!r}"
    )
    workflow.window.send_key(0xBF, ctrl=True)
    workflow.settle()


def run(executable: Path, evidence: Path) -> None:
    profile = evidence / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    frontend = GenericFrontend(
        name="verse-link-dialog",
        main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
    )
    with GuiSessionFactory()(
        executable, frontend, evidence_dir=evidence, client_size=CLIENT_SIZE,
        process_launcher=isolated_verse_launcher(profile),
    ) as session:
        dismiss_startup_warnings(session)
        workflow = EditorWorkflow(session, evidence)
        window = workflow.window
        workflow.new_document()
        before = open_link(workflow, "empty")
        window.click_client(*INSERT)
        disabled = capture(window, evidence / "empty-disabled.png")
        assert scrim_changed(before, disabled), "empty address closed the dialog"
        workflow.type_text("https://example.test/docs")
        window.send_key(0x09)
        window.type_ascii("Docs")
        window.send_key(0x09)
        window.type_ascii("Reference")
        workflow.capture("empty-filled")
        window.click_client(*INSERT)
        read_source(workflow, '[Docs](https://example.test/docs "Reference")')

        workflow.new_document()
        workflow.type_text("你好")
        workflow.select_all()
        before = open_link(workflow, "selected-cancel")
        window.type_ascii("#discard")
        close_modal(window, evidence, "selected-cancel", before, *CANCEL)
        read_source(workflow, "你好")
        before = open_link(workflow, "selected-close")
        close_modal(window, evidence, "selected-close", before, *CLOSE)
        read_source(workflow, "你好")

        workflow.select_all()
        open_link(workflow, "selected-insert")
        window.type_ascii("#heading")
        workflow.capture("selected-filled")
        window.click_client(*INSERT)
        read_source(workflow, "[你好](#heading)")
        workflow.shortcut("Z")
        read_source(workflow, "你好")
        workflow.shortcut("Y")
        read_source(workflow, "[你好](#heading)")

        workflow.new_document()
        open_link(workflow, "address-only")
        window.type_ascii("./notes.md")
        window.send_key(0x0D, ctrl=True)
        read_source(workflow, "[./notes.md](./notes.md)")

        workflow.window.send_key(ord("K"), ctrl=True)
        window.type_ascii("#discard")
        window.send_key(0x1B)
        read_source(workflow, "[./notes.md](./notes.md)")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)


if __name__ == "__main__":
    main()
