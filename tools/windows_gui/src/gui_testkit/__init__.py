"""Reusable, PID-safe Windows GUI black-box testing toolkit."""

from .core.contracts import (
    FrontendAdapter,
    ProcessLauncher,
    WindowDriver,
    WindowSnapshot,
    WindowSpec,
)
from .core.errors import ExitCode, GuiTestError
from .core.frontend import GenericFrontend
from .runtime.session import GuiSession, SubprocessLauncher

__all__ = [
    "ExitCode",
    "FrontendAdapter",
    "GenericFrontend",
    "GuiSession",
    "GuiTestError",
    "ProcessLauncher",
    "SubprocessLauncher",
    "WindowDriver",
    "WindowSnapshot",
    "WindowSpec",
]
