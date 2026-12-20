"""Verify Mermaid flowchart source and rendered graph in a real Verse window."""

from __future__ import annotations

import argparse
from pathlib import Path

from pycore.gui import GenericFrontend, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from editor_workflow import EditorWorkflow
from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


SOURCE = "\n".join(
    (
        "flowchart LR",
        "A[Start] --> B{Decide}",
        "B -->|Yes| C[Do it]",
        "B -->|No| D[Skip]",
    )
)


def run(executable: Path, evidence: Path, factory: GuiSessionFactory) -> None:
    profile = evidence / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    frontend = GenericFrontend(
        name="verse-mermaid",
        main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
    )
    with factory(
        executable,
        frontend,
        evidence_dir=evidence,
        client_size=(1009, 696),
        process_launcher=isolated_verse_launcher(profile, sample=True),
    ) as session:
        dismiss_startup_warnings(session)
        workflow = EditorWorkflow(session, evidence)
        workflow.capture("01-mermaid-sample")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence, GuiSessionFactory())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
