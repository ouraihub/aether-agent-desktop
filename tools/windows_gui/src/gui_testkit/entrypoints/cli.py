"""CLI for PID-safe Windows GUI black-box scenarios."""

from __future__ import annotations

import argparse
import re
import sys
import time
from pathlib import Path

from ..core.contracts import WindowSpec
from ..core.errors import (
    CleanupError,
    ConfigurationError,
    ExitCode,
    GuiTestError,
    ScenarioAssertionError,
)
from ..core.frontend import GenericFrontend
from ..diagnostics.logging import create_logger
from ..diagnostics.reports import ScenarioReport
from ..runtime.session import GuiSession
from ..testing.scenarios import create, names


def _safe_name(value: str) -> str:
    cleaned = re.sub(r"[^A-Za-z0-9_.-]+", "_", value).strip("._")
    return cleaned or "scenario"


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="gui-test", description=__doc__)
    parser.add_argument(
        "--exe", required=True, type=Path, help="Application executable"
    )
    parser.add_argument(
        "--app-name", required=True, help="Application name for reports"
    )
    identity = parser.add_argument_group("main window identity")
    identity.add_argument("--window-class", help="Exact Win32 main window class")
    identity.add_argument("--window-title", help="Exact main window title")
    identity.add_argument(
        "--window-title-contains", help="Substring in main window title"
    )
    parser.add_argument(
        "--arg", action="append", default=[], help="Argument passed to the application"
    )
    parser.add_argument("--scenario", required=True, choices=names())
    parser.add_argument("--evidence", type=Path, default=Path("build/gui-evidence"))
    parser.add_argument("--width", type=int, default=1240)
    parser.add_argument("--height", type=int, default=820)
    parser.add_argument("--verbose", action="store_true")
    return parser


def _frontend_from_args(args: argparse.Namespace) -> GenericFrontend:
    if not any((args.window_class, args.window_title, args.window_title_contains)):
        raise ConfigurationError(
            "Specify one main-window identity: --window-class, --window-title, "
            "or --window-title-contains"
        )
    if args.window_title and args.window_title_contains:
        raise ConfigurationError(
            "Use --window-title or --window-title-contains, not both"
        )
    return GenericFrontend(
        name=args.app_name,
        main_window=WindowSpec(
            class_name=args.window_class,
            title=args.window_title,
            title_contains=args.window_title_contains,
        ),
        launch_args=tuple(args.arg),
    )


def _exit_code(error: BaseException) -> ExitCode:
    if isinstance(error, ConfigurationError):
        return ExitCode.CONFIGURATION_ERROR
    if isinstance(error, CleanupError):
        return ExitCode.CLEANUP_ERROR
    if isinstance(error, ScenarioAssertionError):
        return ExitCode.SCENARIO_FAILED
    if isinstance(error, GuiTestError):
        return ExitCode.AUTOMATION_ERROR
    return ExitCode.AUTOMATION_ERROR


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.width <= 0 or args.height <= 0:
        parser.error("--width and --height must be positive")
    if not args.exe.is_file():
        parser.error(f"--exe does not exist: {args.exe}")
    stamp = time.strftime("%Y%m%d-%H%M%S")
    evidence = args.evidence / f"{_safe_name(args.scenario)}-{stamp}"
    evidence.mkdir(parents=True, exist_ok=False)
    logger = create_logger(evidence / "run.jsonl", verbose=args.verbose)
    report = ScenarioReport(
        scenario=args.scenario,
        application=args.app_name,
        executable=str(args.exe.resolve()),
    )
    failure: BaseException | None = None
    try:
        adapter = _frontend_from_args(args)
        scenario = create(args.scenario)
        logger.info(
            "scenario_started",
            extra={"event": "scenario_started", "scenario": args.scenario,
                   "exe": args.exe.resolve()},
        )
        with GuiSession(args.exe, adapter, evidence, logger) as session:
            report.pid = session.pid
            assert session.window is not None
            geometry = session.window.resize_client(args.width, args.height)
            report.step(
                "window_geometry",
                "passed",
                hwnd=geometry.hwnd,
                client_rect=geometry.client_rect,
                dpi=geometry.dpi,
            )
            session.capture("baseline")
            scenario.run(session)
        logger.info(
            "scenario_passed",
            extra={"event": "scenario_passed", "scenario": args.scenario},
        )
        exit_code = ExitCode.OK
    except Exception as error:
        failure = error
        exit_code = _exit_code(error)
        logger.exception(
            "scenario_failed",
            extra={"event": "scenario_failed", "scenario": args.scenario,
                   "result": int(exit_code)},
        )
    finally:
        report.finish(exit_code, failure)
        report.write(evidence / "report.json")
        for handler in logger.handlers[:]:
            handler.close()
            logger.removeHandler(handler)
    return int(exit_code)


if __name__ == "__main__":
    sys.exit(main())
