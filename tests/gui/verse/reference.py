"""Run the shipped reference desktop app through pycore.gui."""

from __future__ import annotations

import logging
import tempfile
from contextlib import contextmanager
from pathlib import Path
from typing import Iterator

from PIL import ImageGrab

import win32gui
from pycore.foundation.process import SubprocessLauncher
from pycore.gui import GenericFrontend, GuiSession, WindowSpec
from pycore.gui.adapters.win32.driver import Win32WindowDriver, _physical_pixels
from pycore.gui.diagnostics.logging import gui_logger


REFERENCE_FRONTEND = GenericFrontend(
    name="inkora-reference",
    main_window=WindowSpec(title="Inkora"),
)


@contextmanager
def reference_session(executable: Path, evidence: Path) -> Iterator[GuiSession]:
    """Start a reference instance, maximize it, and clean only its PID."""
    evidence.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="inkora-reference-profile-") as folder:
        profile = Path(folder)
        with gui_logger(evidence / "run.jsonl") as logger:
            with GuiSession(
                executable.resolve(),
                REFERENCE_FRONTEND,
                evidence,
                logger,
                process_launcher=SubprocessLauncher(
                    env_overrides={
                        "APPDATA": str(profile),
                        "LOCALAPPDATA": str(profile),
                    }
                ),
            ) as session:
                assert isinstance(session.window, Win32WindowDriver)
                session.window.maximize()
                _capture_reference_window(session.window, evidence)
                yield session


def _capture_reference_window(
    window: Win32WindowDriver, evidence: Path
) -> None:
    """Capture the maximized reference without stealing foreground focus."""
    with _physical_pixels():
        snapshot = window.snapshot()
        left, top = win32gui.ClientToScreen(window.hwnd, (0, 0))
        width, height = snapshot.client_rect[2:]
        ImageGrab.grab(
            (left, top, left + width, top + height), all_screens=True
        ).save(evidence / "reference-fullscreen.png")
