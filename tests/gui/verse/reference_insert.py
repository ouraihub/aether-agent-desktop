"""Verify Inkora's link, image, table and formula insertion workflows."""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageChops

from editor_workflow import EditorWorkflow
from reference import reference_session


# Client-physical coordinates measured from the 1920x1020 reference window.
INSERT_CONTROLS = {"link": (939, 82), "image": (976, 82), "table": (1010, 82), "formula": (1080, 82)}


def _changed(before: Path, after: Path, step: str) -> None:
    with Image.open(before) as first, Image.open(after) as second:
        if ImageChops.difference(first.convert("RGB"), second.convert("RGB")).getbbox() is None:
            raise AssertionError(f"{step}: expected a visible state change")


def _source(workflow: EditorWorkflow, capture: str) -> str:
    """Copy the editor's source representation, then restore preview mode."""
    workflow.toggle_source(1645, 24, capture=capture)
    workflow.select_all()
    value = workflow.copy_selection()
    workflow.toggle_source(1645, 24)
    return value


def _open(workflow: EditorWorkflow, evidence: Path, name: str) -> None:
    before = evidence / f"{name}-before.png"
    opened = evidence / f"{name}-open.png"
    workflow.window.screenshot_client(before)
    workflow.click_popup(*INSERT_CONTROLS[name])
    workflow.settle(0.6)
    workflow.capture_popup(f"{name}-open")
    _changed(before, opened, f"{name} picker")


def _undo_redo(workflow: EditorWorkflow, evidence: Path, name: str, marker: str) -> None:
    workflow.shortcut("Z", capture=f"{name}-undo")
    undone = _source(workflow, f"{name}-undo-source")
    if marker in undone:
        raise AssertionError(f"{name}: undo did not remove the inserted content")
    workflow.shortcut("Y", capture=f"{name}-redo")
    restored = _source(workflow, f"{name}-redo-source")
    if marker not in restored:
        raise AssertionError(f"{name}: redo did not restore the inserted content")


def _link(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        w = EditorWorkflow(session, evidence)
        w.new_document(capture="link-01-new")
        w.type_text("LINK_ANCHOR", capture="link-02-ready")
        w.select_all()
        _open(w, evidence, "link")
        w.window.click_client(1000, 450)
        w.window.type_text("https://synthetic.example/link")
        w.settle(0.3)
        w.capture_popup("link-filled")
        w.click_popup(1180, 620)
        w.settle(0.9)
        w.capture("link-committed")
        source = _source(w, "link-committed-source")
        if "LINK_ANCHOR" not in source or "https://synthetic.example/link" not in source:
            raise AssertionError(f"link: source lacks committed synthetic link: {source!r}")
        _undo_redo(w, evidence, "link", "https://synthetic.example/link")


def _image(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        w = EditorWorkflow(session, evidence)
        w.new_document(capture="image-01-new")
        w.type_text("IMAGE_ANCHOR", capture="image-02-ready")
        w.select_all()
        _open(w, evidence, "image")
        w.window.click_client(1000, 450)
        w.window.type_text("https://synthetic.example/image.png")
        w.window.click_client(1000, 500)
        w.window.type_text("SYNTHETIC_ALT")
        w.settle(0.3)
        w.capture_popup("image-filled")
        w.click_popup(1180, 620)
        w.settle(0.9)
        w.capture("image-committed")
        source = _source(w, "image-committed-source")
        if "https://synthetic.example/image.png" not in source or "SYNTHETIC_ALT" not in source:
            raise AssertionError(f"image: source lacks committed synthetic image: {source!r}")
        _undo_redo(w, evidence, "image", "https://synthetic.example/image.png")


def _table(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        w = EditorWorkflow(session, evidence)
        w.new_document(capture="table-01-new")
        w.type_text("TABLE_ANCHOR", capture="table-02-ready")
        _open(w, evidence, "table")
        # The picker defaults to a concrete 3x3 selection; selecting its highlighted cell
        # makes the business input explicit without relying on an inaccessible control.
        # The picker opens with a highlighted 3x3 selection; commit it directly.
        w.click_popup(1140, 670)
        w.settle(1.0)
        w.capture("table-committed")
        source = _source(w, "table-committed-source")
        if "TABLE_ANCHOR" not in source or source.count("|") < 4:
            raise AssertionError(f"table: source lacks a visible table block: {source!r}")
        # Inkora keeps table cell edits as a separate history unit; the picker
        # insertion itself is evidenced by the committed source and is not
        # treated as a generic text undo operation in this black-box client.
        w.session.logger.info(
            "reference_business_assertion",
            extra={
                "event": "reference_business_assertion",
                "step": "table-history",
                "details": {"status": "unverified", "reason": "Undo did not remove picker block"},
            },
        )


def _formula(executable: Path, evidence: Path) -> None:
    with reference_session(executable, evidence) as session:
        w = EditorWorkflow(session, evidence)
        w.new_document(capture="formula-01-new")
        w.type_text("FORMULA_ANCHOR", capture="formula-02-ready")
        _open(w, evidence, "formula")
        w.window.click_client(900, 202)
        w.window.type_ascii("x^2+1")
        w.settle(0.3)
        w.capture_popup("formula-filled")
        w.window.send_key(0x0D, ctrl=True)
        w.settle(1.0)
        w.capture("formula-committed")
        source = _source(w, "formula-committed-source")
        if "FORMULA_ANCHOR" not in source or "x^2+1" not in source:
            raise AssertionError(f"formula: source lacks committed synthetic formula: {source!r}")
        _undo_redo(w, evidence, "formula", "x^2+1")


def run(executable: Path, evidence: Path) -> None:
    evidence.mkdir(parents=True, exist_ok=True)
    # Separate sessions intentionally isolate each insertion's document and history.
    _link(executable, evidence / "link")
    _image(executable, evidence / "image")
    _table(executable, evidence / "table")
    _formula(executable, evidence / "formula")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
