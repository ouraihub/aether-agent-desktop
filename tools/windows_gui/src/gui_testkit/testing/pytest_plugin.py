"""Pytest fixtures for consistently initialized owned GUI sessions."""

from __future__ import annotations

from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

import pytest

from ..core.contracts import FrontendAdapter, ProcessLauncher
from ..diagnostics.logging import create_logger
from ..runtime.session import GuiSession


class GuiSessionFactory:
    """Create isolated sessions with standard focus and baseline evidence."""

    @contextmanager
    def __call__(
        self,
        executable: Path,
        adapter: FrontendAdapter,
        *,
        evidence_dir: Path,
        client_size: tuple[int, int] | None = None,
        args: tuple[str, ...] = (),
        cwd: Path | None = None,
        window_timeout: float = 12.0,
        process_launcher: ProcessLauncher | None = None,
    ) -> Iterator[GuiSession]:
        logger = create_logger(evidence_dir / "run.jsonl")
        try:
            with GuiSession(
                executable,
                adapter,
                evidence_dir,
                logger,
                args=args,
                cwd=cwd,
                window_timeout=window_timeout,
                process_launcher=process_launcher,
            ) as session:
                assert session.window is not None
                if client_size is not None:
                    session.window.resize_client(*client_size)
                else:
                    session.window.focus()
                session.capture("baseline")
                yield session
        finally:
            for handler in logger.handlers[:]:
                logger.removeHandler(handler)
                handler.close()


@pytest.fixture
def gui_session_factory() -> GuiSessionFactory:
    """Factory fixture; product tests provide executable and frontend identity."""
    return GuiSessionFactory()
