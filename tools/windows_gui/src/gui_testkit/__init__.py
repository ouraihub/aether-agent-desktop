"""Reusable, PID-safe Windows GUI black-box testing toolkit."""

from .contracts import FrontendAdapter, WindowDriver, WindowSnapshot, WindowSpec
from .errors import ExitCode, GuiTestError
from .frontend import GenericFrontend
from .session import GuiSession

__all__ = [
    "ExitCode",
    "FrontendAdapter",
    "GenericFrontend",
    "GuiSession",
    "GuiTestError",
    "WindowDriver",
    "WindowSnapshot",
    "WindowSpec",
]
