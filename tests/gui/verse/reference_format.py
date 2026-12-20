"""Reference inline and block formatting actions in Inkora."""

from __future__ import annotations

import argparse
from pathlib import Path

from editor_workflow import EditorWorkflow
from reference import reference_session


FORMAT_ACTIONS = (
    ((555, 90), "bold", "**"),
    ((592, 90), "italic", "*"),
    ((629, 90), "underline", "<u>"),
    ((665, 90), "strikethrough", "~~"),
)


def assert_source(workflow: EditorWorkflow, marker: str, name: str) -> str:
    workflow.select_all()
    source = workflow.copy_selection()
    if marker not in source:
        raise AssertionError(
            f"{name}: source mode did not contain marker {marker!r}: {source!r}"
        )
    workflow.session.logger.info(
        "reference_business_assertion",
        extra={
            "event": "reference_business_assertion",
            "step": name,
            "details": {"marker": marker, "source": source},
        },
    )
    return source


def run(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        workflow = EditorWorkflow(session, evidence)
        for index, (point, name, marker) in enumerate(FORMAT_ACTIONS, start=1):
            workflow.new_document(capture=f"{index:02d}-{name}-paper")
            workflow.type_text("Inkora Markdown 样本")
            workflow.select_all()
            workflow.window.click_client(*point)
            workflow.settle(0.8)
            workflow.capture(f"{index:02d}-{name}-formatted")
            workflow.toggle_source(1645, 24, capture=f"{index:02d}-{name}-source")
            assert_source(workflow, marker, name)
        workflow.new_document(capture="05-highlight-paper")
        workflow.type_text("Inkora Markdown 样本")
        workflow.select_all()
        workflow.window.click_client(736, 90)
        workflow.settle(0.8)
        workflow.capture("05-highlight-formatted")
        workflow.toggle_source(1645, 24, capture="05-highlight-source")
        assert_source(workflow, "==", "highlight")

        workflow.new_document(capture="06-inline-code-paper")
        workflow.type_text("Inkora Markdown 样本")
        workflow.select_all()
        workflow.window.click_client(700, 90)
        workflow.settle(0.8)
        workflow.capture("06-inline-code-formatted")
        workflow.toggle_source(1645, 24, capture="06-inline-code-source")
        assert_source(workflow, "`", "inline code")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
