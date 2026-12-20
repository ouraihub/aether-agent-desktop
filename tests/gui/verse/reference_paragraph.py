"""Observe Inkora paragraph, quote and list actions."""

from __future__ import annotations

import argparse
from pathlib import Path

from editor_workflow import EditorWorkflow
from reference import reference_session


EXPECTED_MARKERS = {
    "heading": "#",
    "bullet-list": "- ",
    "ordered-list": "1. ",
    "task-list": "- [ ]",
    "quote": "> ",
}


PARAGRAPH_CONTROLS = {
    "heading": (448, 90),
    "bullet-list": (636, 90),
    "ordered-list": (666, 90),
    "task-list": (697, 90),
    "quote": (724, 90),
}


def run(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document(capture="01-new-document")
        workflow.type_text("段落样本", capture="02-paragraph")
        workflow.select_all()
        for name, point in PARAGRAPH_CONTROLS.items():
            if name == "heading":
                workflow.click_popup(*point)
                workflow.settle(0.3)
                workflow.capture_popup("03-heading-menu")
                workflow.click_popup(410, 134)
            else:
                workflow.click_popup(*point)
            workflow.settle(0.6)
            workflow.capture(f"03-{name}")
            workflow.toggle_source(1645, 24, capture=f"04-{name}-source")
            workflow.select_all()
            source = workflow.copy_selection()
            marker = EXPECTED_MARKERS[name]
            if marker not in source:
                raise AssertionError(
                    f"{name}: expected Markdown marker {marker!r}, got {source!r}"
                )
            workflow.toggle_source(1645, 24)
            workflow.new_document()
            workflow.type_text("段落样本")
            workflow.select_all()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
