"""Run the modular Inkora reference inventory sequentially.

Each product area remains an independent scenario.  This runner only composes
those scenarios and writes one machine-readable summary; it does not contain
Inkora selectors or business assertions.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Scenario:
    name: str
    script: str
    needs_catalog: bool = False


SCENARIOS = (
    Scenario("file", "reference_file.py"),
    Scenario("format", "reference_format.py"),
    Scenario("paragraph", "reference_paragraph.py"),
    Scenario("insert", "reference_insert.py"),
    Scenario("navigation", "reference_navigation.py"),
    Scenario("application-menu", "reference_application_menu.py"),
    Scenario("themes", "reference_themes.py", needs_catalog=True),
)


def run_scenario(
    scenario: Scenario,
    executable: Path,
    evidence_root: Path,
    catalog: Path | None,
) -> dict[str, object]:
    evidence = evidence_root / scenario.name
    command = [
        sys.executable,
        scenario.script,
        "--exe",
        str(executable),
        "--evidence",
        str(evidence),
    ]
    if scenario.needs_catalog:
        if catalog is None:
            raise ValueError("--catalog is required for the themes scenario")
        command.extend(("--catalog", str(catalog)))
    started = time.monotonic()
    result = subprocess.run(command, check=False)
    return {
        "name": scenario.name,
        "script": scenario.script,
        "exit_code": result.returncode,
        "duration_seconds": round(time.monotonic() - started, 3),
        "evidence": str(evidence),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--catalog", type=Path)
    parser.add_argument(
        "--only",
        action="append",
        choices=[scenario.name for scenario in SCENARIOS],
        help="Run only the selected scenario; repeat for several modules",
    )
    args = parser.parse_args()
    selected = set(args.only or [scenario.name for scenario in SCENARIOS])
    scenarios = [scenario for scenario in SCENARIOS if scenario.name in selected]
    args.evidence.mkdir(parents=True, exist_ok=True)
    results = [
        run_scenario(scenario, args.exe.resolve(), args.evidence.resolve(), args.catalog)
        for scenario in scenarios
    ]
    report = {
        "executable": str(args.exe.resolve()),
        "scenarios": results,
        "passed": all(item["exit_code"] == 0 for item in results),
    }
    (args.evidence / "suite-report.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
