"""Reference file and tab actions from a clean Inkora session."""

from __future__ import annotations

import argparse
import tempfile
import time
from pathlib import Path

from pycore.gui import WindowSpec

from editor_workflow import EditorWorkflow
from reference import reference_session


def close_dirty_tab(workflow: EditorWorkflow, evidence_name: str) -> None:
    workflow.window.send_key(ord("W"), ctrl=True)
    workflow.settle(0.4)
    dialog = workflow.session.wait_window(
        WindowSpec(class_name="#32770"), timeout=3.0
    )
    workflow.session.logger.info(
        "reference_business_assertion",
        extra={
            "event": "reference_business_assertion",
            "step": evidence_name,
            "details": {"dialog_controls": [c.text for c in dialog.controls()]},
        },
    )
    buttons = {control.text for control in dialog.controls()}
    if not ({"不保存", "不要保存", "Don't Save", "Discard"} & buttons):
        raise AssertionError(f"{evidence_name}: dirty close dialog lacks discard action")
    discard = next(
        value for value in ("不保存", "不要保存", "Don't Save", "Discard")
        if value in buttons
    )
    dialog.click_control(discard)
    workflow.settle(0.5)


def selected_text(workflow: EditorWorkflow, expected: str, step: str) -> None:
    workflow.select_all()
    workflow.assert_selection_text(expected, step)


def save_current(workflow: EditorWorkflow, path: Path, expected: bytes,
                 step: str) -> None:
    workflow.window.send_key(ord("S"), ctrl=True)
    dialog = workflow.session.wait_window(
        WindowSpec(class_name="#32770"), timeout=5.0
    )
    dialog.set_filename(str(path))
    deadline = time.monotonic() + 5.0
    candidates = (path, path.with_suffix(path.suffix + ".md"))
    while time.monotonic() < deadline:
        published = next((candidate for candidate in candidates if candidate.exists()), None)
        if published is not None:
            actual = published.read_bytes()
            if actual != expected:
                raise AssertionError(
                    f"{step}: expected {expected!r}, got {actual!r} from {published!r}"
                )
            workflow.session.logger.info(
                "reference_business_assertion",
                extra={
                    "event": "reference_business_assertion",
                    "step": step,
                    "details": {
                        "saved_bytes": len(actual),
                        "path": str(published),
                    },
                },
            )
            return
        time.sleep(0.1)
    raise AssertionError(
        f"{step}: save did not publish {path} or {path.with_suffix(path.suffix + '.md')}"
    )


def run(executable: Path, evidence: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="inkora-file-") as directory:
        root = Path(directory)
        first_path = root / "first.md"
        second_path = root / "second.md"
        with reference_session(executable, evidence) as session:
            workflow = EditorWorkflow(session, evidence)
            workflow.capture("01-welcome")
            workflow.new_document(capture="02-new-document")
            workflow.type_text("文件与标签流程", capture="03-first-tab-edited")
            selected_text(workflow, "文件与标签流程", "first tab content")
            save_current(workflow, first_path, "文件与标签流程\n".encode(), "save first tab")
            workflow.new_document(capture="04-second-tab")
            workflow.type_text("第二篇文档", capture="05-second-tab-edited")
            selected_text(workflow, "第二篇文档", "second tab content")
            save_current(workflow, second_path, "第二篇文档\n".encode(), "save second tab")
            workflow.type_text("*", capture="06-second-tab-dirty")
            workflow.window.send_key(0x09, ctrl=True)
            workflow.settle(0.4)
            selected_text(workflow, "文件与标签流程", "Ctrl+Tab returns first tab")
            workflow.capture("07-first-tab-restored")
            workflow.window.send_key(0x09, ctrl=True)
            workflow.settle(0.4)
            selected_text(workflow, "第二篇文档*", "Ctrl+Tab returns second tab")
            close_dirty_tab(workflow, "close second dirty tab")
            workflow.capture("08-after-close-tab")
            selected_text(workflow, "文件与标签流程", "first tab survives close")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
