"""Embed the generic GUI session in a product-owned scenario package.

Copy this pattern into the consuming application's test project and replace
only the executable, window identity, and product assertions. Keep this toolkit
product-neutral.
"""

from __future__ import annotations

import logging
from pathlib import Path

from gui_testkit import GenericFrontend, GuiSession, WindowSpec


def run_baseline(executable: Path, evidence: Path) -> None:
    frontend = GenericFrontend(
        name="consumer-application",
        main_window=WindowSpec(
            class_name="ConsumerWindowClass",
            title="Consumer Application",
        ),
        launch_args=(),
    )
    logger = logging.getLogger("consumer.gui")
    with GuiSession(executable, frontend, evidence, logger) as session:
        session.capture("baseline")
        # Product-owned steps and assertions belong here, not in gui_testkit.
