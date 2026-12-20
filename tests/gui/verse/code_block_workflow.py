"""Verify the LVGL code-block toolbar action and rendered evidence."""

from __future__ import annotations

import argparse
from pathlib import Path

from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from editor_workflow import EditorWorkflow
from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path, session_factory: GuiSessionFactory) -> None:
    profile = evidence / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    frontend = GenericFrontend(
        name="verse-code-block",
        main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
    )
    with session_factory(
        executable,
        frontend,
        evidence_dir=evidence,
        client_size=(1009, 696),
        process_launcher=isolated_verse_launcher(profile),
    ) as session:
        dismiss_startup_warnings(session)
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document(capture="01-new-document")
        workflow.type_text("return 0;", capture="02-source-text")
        workflow.click_code_block(capture="03-code-block-paper")
        workflow.window.send_key(0xBF, ctrl=True)
        workflow.settle()
        workflow.capture("04-code-block-source")
        workflow.window.click_client(420, 150)
        workflow.select_all()
        workflow.capture("05-code-block-source-selected")
        actual = workflow.copy_selection().replace("\r\n", "\n")
        assert actual == "```\nreturn 0;\n```", f"unexpected source: {actual!r}"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence, GuiSessionFactory())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
