"""Edit a temporary Markdown file in the reference application."""

from __future__ import annotations

import argparse
import tempfile
import time
from pathlib import Path

from pycore.gui import WindowSpec

from editor_workflow import EditorWorkflow
from reference import reference_session


def run(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        assert session.window is not None
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document(capture="reference-new-paper")
        workflow.type_text("测试文本", capture="reference-typed-paper")
        workflow.select_all()
        workflow.shortcut("B", capture="reference-bold-paper")
        workflow.toggle_source(1645, 24, capture="reference-bold-source")
        workflow.toggle_source(1645, 24, capture="reference-bold-paper-restored")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
