"""Typed failures and stable process exit codes for GUI scenarios."""

from __future__ import annotations

from enum import IntEnum


class ExitCode(IntEnum):
    OK = 0
    SCENARIO_FAILED = 1
    CONFIGURATION_ERROR = 2
    AUTOMATION_ERROR = 3
    CLEANUP_ERROR = 4


class GuiTestError(Exception):
    """Base class for expected GUI automation failures."""


class ConfigurationError(GuiTestError):
    """Invalid executable, adapter, or scenario configuration."""


class ProcessStartError(GuiTestError):
    """The target process could not be started."""


class ProcessExitedError(GuiTestError):
    """The owned process exited before the expected UI state appeared."""


class WindowNotFoundError(GuiTestError):
    """No PID-owned window matched the requested identity."""


class AmbiguousWindowError(GuiTestError):
    """More than one PID-owned window matched the requested identity."""


class WindowOwnershipError(GuiTestError):
    """An HWND does not belong to the process created by this test run."""


class FocusError(GuiTestError):
    """The owned window did not receive foreground focus."""


class ControlNotFoundError(GuiTestError):
    """A native dialog control was not found by its class and label."""


class InteractionError(GuiTestError):
    """An input action did not target the owned window."""


class ScenarioAssertionError(GuiTestError):
    """A consumer-visible or filesystem assertion failed."""


class CleanupError(GuiTestError):
    """The process owned by this run could not be shut down."""
