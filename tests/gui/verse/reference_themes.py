"""Record Inkora theme coverage until the theme picker is calibrated."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
from typing import Any

from editor_workflow import EditorWorkflow
from reference import reference_session


CODE_REGION = (430, 100, 1500, 260)


def _assert_geometry(workflow: EditorWorkflow) -> None:
    snapshot = workflow.window.snapshot()
    if snapshot.client_rect[2:] != (1920, 1020) or snapshot.dpi != 120:
        raise AssertionError(
            "Theme matrix requires the calibrated 1920x1020 @ 120 DPI window; "
            f"got {snapshot.client_rect[2:]} @ {snapshot.dpi} DPI"
        )


def run(executable: Path, evidence: Path, catalog: Path) -> None:
    themes = json.loads(catalog.read_text(encoding="utf-8"))
    ui_order = list(themes.get("uiOrder", []))
    code_order = list(themes.get("codeOrder", []))
    if not ui_order:
        raise AssertionError("Theme catalog has no uiOrder")

    evidence.mkdir(parents=True, exist_ok=True)
    report: dict[str, Any] = {"catalog": str(catalog), "ui": [], "code": []}
    with reference_session(executable, evidence) as session:
        workflow = EditorWorkflow(session, evidence)
        _assert_geometry(workflow)
        workflow.new_document(capture="00-document")
        workflow.type_text(
            "Inkora theme fixture: paper, chrome, and code 123", capture="01-baseline"
        )

        # The current application menu has no visible UI-theme rows; UI themes
        # are therefore recorded as unverified until Preferences exposes them.
        for key in ui_order:
            item = themes.get("ui", {}).get(key, {})
            report["ui"].append({
                "key": key,
                "name": item.get("name", item.get("zh", key)),
                "display_name": item.get("zh", key),
                "status": "unverified",
                "reason": "Theme picker path is not visible in the observed More menu",
            })
        for key in code_order:
            item = themes.get("code", {}).get(key, {})
            report["code"].append({
                "key": key,
                "name": item.get("name", key),
                "status": "unverified",
                "reason": "No reliable code-theme menu/preferences path was observed",
                "code_region": list(CODE_REGION),
            })
    (evidence / "theme-matrix.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8"
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--catalog", type=Path, required=True)
    args = parser.parse_args(argv)
    run(args.exe, args.evidence, args.catalog)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
