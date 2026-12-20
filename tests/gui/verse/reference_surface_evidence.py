"""Region comparisons and action evidence for calibrated reference scenarios."""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image, ImageChops

from editor_workflow import EditorWorkflow


def calibrated(workflow: EditorWorkflow) -> bool:
    snapshot = workflow.window.snapshot()
    return snapshot.client_rect[2:] == (1920, 1020) and snapshot.dpi == 120


def capture(workflow: EditorWorkflow, name: str) -> Path:
    workflow.capture_popup(name)
    return workflow.evidence / f"{name}.png"


def surface_changed(
    before: Path, after: Path, region: tuple[int, int, int, int], *, minimum: int
) -> bool:
    with Image.open(before) as first, Image.open(after) as second:
        if first.size != second.size or region[2] > first.width or region[3] > first.height:
            return False
        difference = ImageChops.difference(
            first.crop(region).convert("RGB"), second.crop(region).convert("RGB")
        )
    # Ignore minor capture noise and require more than a caret or hover pixel.
    mask = difference.convert("L").point(lambda value: 255 if value >= 16 else 0)
    return mask.histogram()[255] >= minimum


def record(
    evidence: Path, action: str, passed: bool, detail: str, **images: Path
) -> dict[str, str | dict[str, str]]:
    payload: dict[str, str | dict[str, str]] = {
        "action": action,
        "status": "passed" if passed else "unverified",
        "detail": detail,
        "evidence": {name: path.relative_to(evidence).as_posix() for name, path in images.items()},
    }
    (evidence / f"{action}.json").write_text(
        json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    return payload
