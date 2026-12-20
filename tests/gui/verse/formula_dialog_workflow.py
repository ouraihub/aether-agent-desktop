"""Verify the reference-style formula block dialog on a new document."""

from __future__ import annotations

import argparse
import logging
from pathlib import Path

from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


def run(executable: Path, evidence: Path, factory: GuiSessionFactory) -> None:
    profile = evidence / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    frontend = GenericFrontend(
        name="verse-formula-dialog",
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
        assert session.window is not None
        session.window.send_key(ord("N"), ctrl=True)
        session.window.send_key(ord("B"), ctrl=True, alt=True)
        session.capture("formula-dialog-open")
        session.window.type_ascii("x+y")
        session.capture("formula-dialog-typed")
        session.window.send_key(0x0D, ctrl=True)
        session.capture("formula-dialog-committed")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence, GuiSessionFactory())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
