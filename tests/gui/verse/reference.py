"""Run the shipped reference desktop app through pycore.gui."""

from __future__ import annotations

import logging
from contextlib import contextmanager
from pathlib import Path
from typing import Iterator

from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver
from pycore.gui.diagnostics.logging import gui_logger


REFERENCE_FRONTEND = GenericFrontend(
    name="inkora-reference",
    main_window=WindowSpec(title="Inkora"),
)


@contextmanager
def reference_session(executable: Path, evidence: Path) -> Iterator[GuiSession]:
    """Start a reference instance, maximize it, and clean only its PID."""
    evidence.mkdir(parents=True, exist_ok=True)
    with gui_logger(evidence / "run.jsonl") as logger:
        with GuiSession(
            executable.resolve(),
            REFERENCE_FRONTEND,
            evidence,
            logger,
        ) as session:
            assert isinstance(session.window, Win32WindowDriver)
            session.window.maximize()
            session.window.screenshot(
                evidence / "reference-fullscreen.png"
            )
            yield session
