"""Observe Inkora view, theme, search, outline and help surfaces."""

from __future__ import annotations

import argparse
from pathlib import Path

import win32clipboard
import win32con

from editor_workflow import EditorWorkflow
from reference import reference_session
from reference_surface_evidence import calibrated, capture, record, surface_changed


TOP_CONTROLS = {
    "outline": (174, 24),
    "search": (210, 24),
    "backlinks": (246, 24),
    "sidebar": (304, 24),
    "source": (1645, 24),
    "split": (1675, 24),
    "more": (1710, 24),
}

PANEL_INPUT = (95, 120)  # The outline filter and folder search share this location.
SEARCH_FIELD_REGION = (13, 100, 316, 140)
OUTLINE_ROWS = ((34, 152, 176, 173), (52, 184, 185, 205))
HEADINGS = ("Navigation Fixture", "Reference Section")
TERM = "verseNavNeedle7391"
FIXTURE = (
    f"# {HEADINGS[0]}\n\n{TERM}\n\n## {HEADINGS[1]}\n\n"
    "[Related reference](related-reference.md)"
)


def copy_fresh_selection(workflow: EditorWorkflow) -> str:
    # type_text also uses the clipboard, so an unsuccessful Copy must not pass.
    marker = "Inkora reference: no selection copied"
    win32clipboard.OpenClipboard()
    try:
        win32clipboard.EmptyClipboard()
        win32clipboard.SetClipboardText(marker, win32con.CF_UNICODETEXT)
    finally:
        win32clipboard.CloseClipboard()
    copied = workflow.copy_selection()
    return "" if copied == marker else copied


def run(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document()
        baseline = capture(workflow, "01-new-document")
        if not calibrated(workflow):
            for action in ("fixture", *TOP_CONTROLS, "search-results"):
                record(
                    evidence, action, False, "Requires 1920x1020 at 120 DPI",
                    baseline=baseline,
                )
            return

        workflow.toggle_source(*TOP_CONTROLS["source"])
        workflow.type_text(FIXTURE)
        workflow.select_all()
        seeded = copy_fresh_selection(workflow).replace("\r\n", "\n")
        source = capture(workflow, "02-fixture-source")
        fixture_verified = seeded.rstrip("\n") == FIXTURE
        record(
            evidence, "fixture", fixture_verified,
            "Compared copied Markdown source with the headings, search term, and link fixture",
            baseline=baseline, source=source,
        )
        assert fixture_verified, f"Markdown fixture was not seeded; see {evidence / 'fixture.json'}"
        workflow.window.send_key(win32con.VK_RIGHT)
        workflow.toggle_source(*TOP_CONTROLS["source"])
        capture(workflow, "02-document-ready")

        search_verified = False
        for name, point in TOP_CONTROLS.items():
            before = capture(workflow, f"before-{name}")
            workflow.click_popup(*point)
            workflow.settle(0.8)
            after = capture(workflow, f"03-{name}")
            if name == "outline":
                # Neither heading contains TERM. Filtering on it must clear both
                # calibrated heading rows; clearing the filter must restore them.
                filtered = restored = after
                if surface_changed(before, after, SEARCH_FIELD_REGION, minimum=150):
                    workflow.click_popup(*PANEL_INPUT)
                    workflow.type_text(TERM)
                    filtered = capture(workflow, "04-outline-filtered")
                    workflow.select_all()
                    if copy_fresh_selection(workflow) == TERM:
                        workflow.window.send_key(win32con.VK_BACK)
                        workflow.settle(0.4)
                        restored = capture(workflow, "05-outline-restored")
                visible = all(
                    surface_changed(after, filtered, row, minimum=80)
                    and surface_changed(restored, filtered, row, minimum=80)
                    and not surface_changed(after, restored, row, minimum=80)
                    for row in OUTLINE_ROWS
                )
                record(
                    evidence, name, visible,
                    "Checked that both fixture heading rows disappear and return with the outline filter",
                    before=before, opened=after, filtered=filtered, restored=restored,
                )
            elif name == "search":
                field_changed = surface_changed(before, after, SEARCH_FIELD_REGION, minimum=150)
                queried = after
                if field_changed:
                    workflow.click_popup(*PANEL_INPUT)
                    workflow.type_text(TERM)
                    workflow.window.send_key(win32con.VK_RETURN)
                    workflow.settle(0.8)
                    queried = capture(workflow, "04-search-query")
                    workflow.click_popup(*PANEL_INPUT)
                    workflow.select_all()
                    search_verified = copy_fresh_selection(workflow) == TERM
                detail = (
                    f"Folder search field opened and clipboard confirmed query {TERM}"
                    if search_verified else f"Could not verify the folder search field and query {TERM}"
                )
                record(
                    evidence, name, search_verified, detail,
                    before=before, opened=after, queried=queried,
                )
                record(
                    evidence, "search-results", False,
                    "The unsaved fixture is not an indexed folder file; query entry does not prove a match",
                    queried=queried,
                )
            else:
                detail = (
                    "Unsaved fixture contains an outgoing link; incoming backlinks were not verified"
                    if name == "backlinks" else "Captured without a semantic assertion"
                )
                record(evidence, name, False, detail, before=before, after=after)

        assert search_verified, f"Could not verify the search field and query; see {evidence / 'search.json'}"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
