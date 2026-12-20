"""Verify the table picker has clean row/column controls."""

from __future__ import annotations

import argparse
from pathlib import Path

from pycore.gui import GenericFrontend, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from editor_workflow import EditorWorkflow
from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path, factory: GuiSessionFactory) -> None:
    profile = evidence / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    frontend = GenericFrontend(
        name="verse-table-dialog",
        main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
    )
    with factory(
        executable,
        frontend,
        evidence_dir=evidence,
        client_size=(1009, 696),
        process_launcher=isolated_verse_launcher(profile),
    ) as session:
        dismiss_startup_warnings(session)
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document(capture="01-new-document")
        session.window.send_key(ord("T"), ctrl=True, alt=True)
        workflow.settle(0.8)
        workflow.capture("02-table-dialog")
        workflow.capture_popup("03-table-dialog-desktop")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence, GuiSessionFactory())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
