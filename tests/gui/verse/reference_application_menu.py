"""Probe Inkora's application menu with screenshot-backed outcome evidence."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

from editor_workflow import EditorWorkflow
from reference import reference_session
from reference_surface_evidence import calibrated, capture, record, surface_changed


MORE_BUTTON = (1710, 24)
# Measured in build/inkora-inventory-run/application-menu/03-more-open.png.
MENU_BODY = (1470, 65, 1690, 510)
COMMAND_PALETTE = (1528, 78)
PALETTE_REGION = (560, 80, 1360, 390)
UNPROBED = (
    "quick-open", "focus", "typewriter", "readonly", "zen", "mind-map",
    "presentation", "word-count", "export", "version-history", "preferences", "help-about",
)


def run(executable: Path, evidence: Path) -> None:
    actions = {}
    with reference_session(executable, evidence) as session:
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document(capture="01-new-document")
        workflow.type_text("Inkora application menu fixture")
        before = capture(workflow, "03-menu-before")
        is_calibrated = calibrated(workflow)
        opened = before
        visible = False
        if is_calibrated:
            workflow.click_popup(*MORE_BUTTON)
            workflow.settle(0.8)
            opened = capture(workflow, "04-more-open")
            visible = surface_changed(before, opened, MENU_BODY, minimum=1000)
        detail = "Compared the calibrated menu body" if is_calibrated else "Requires 1920x1020 at 120 DPI"
        actions["more-menu-open"] = record(
            evidence, "more-menu-open", visible, detail, before=before, after=opened
        )
        for action in UNPROBED:
            actions[action] = record(
                evidence, action, False, "No calibrated coordinate and outcome check for this action",
                menu=opened,
            )

        if visible:
            workflow.click_popup(*COMMAND_PALETTE)
            workflow.settle(0.8)
            palette = capture(workflow, "05-command-palette")
            palette_visible = (
                surface_changed(opened, palette, MENU_BODY, minimum=1000)
                and surface_changed(before, palette, PALETTE_REGION, minimum=2000)
            )
            actions["command-palette"] = record(
                evidence, "command-palette", palette_visible,
                "Checked the menu transition and upper-center palette region against the baseline",
                before=before, menu=opened, after=palette,
            )
        else:
            actions["command-palette"] = record(
                evidence, "command-palette", False, "More menu was not verified", capture=opened
            )

    menu = actions.pop("more-menu-open")
    items = list(actions.values())
    report = {
        "menu": menu,
        "items": items,
        "summary": {
            "menu": menu["status"],
            "items": len(items),
            "verified": sum(item["status"] == "passed" for item in items),
            "unverified": sum(item["status"] == "unverified" for item in items),
        },
    }
    (evidence / "application-menu.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    if is_calibrated:
        assert visible, "More menu did not change the calibrated menu region"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args(argv)
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
