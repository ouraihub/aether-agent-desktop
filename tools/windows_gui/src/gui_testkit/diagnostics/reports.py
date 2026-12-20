"""Scenario result records and stable JSON report output."""

from __future__ import annotations

import json
from dataclasses import asdict, dataclass, field
from datetime import UTC, datetime
from pathlib import Path

from ..core.errors import ExitCode


@dataclass
class ScenarioReport:
    scenario: str
    application: str
    executable: str
    started_at: str = field(
        default_factory=lambda: datetime.now(UTC).isoformat()
    )
    finished_at: str | None = None
    pid: int | None = None
    exit_code: int = int(ExitCode.AUTOMATION_ERROR)
    outcome: str = "running"
    steps: list[dict[str, object]] = field(default_factory=list)
    error_type: str | None = None
    error_message: str | None = None

    def step(self, name: str, outcome: str, **details: object) -> None:
        self.steps.append({"name": name, "outcome": outcome, **details})

    def finish(self, exit_code: ExitCode, error: BaseException | None = None) -> None:
        self.finished_at = datetime.now(UTC).isoformat()
        self.exit_code = int(exit_code)
        self.outcome = "passed" if exit_code == ExitCode.OK else "failed"
        if error is not None:
            self.error_type = type(error).__name__
            self.error_message = str(error)

    def write(self, path: Path) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(
            json.dumps(asdict(self), ensure_ascii=False, indent=2), encoding="utf-8"
        )
