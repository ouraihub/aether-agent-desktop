from __future__ import annotations

import argparse

import pytest

from gui_testkit.core.errors import ConfigurationError
from gui_testkit.entrypoints.cli import _frontend_from_args


def arguments(**values: object) -> argparse.Namespace:
    defaults = {
        "app_name": "consumer",
        "window_class": None,
        "window_title": None,
        "window_title_contains": None,
        "arg": [],
    }
    defaults.update(values)
    return argparse.Namespace(**defaults)


def test_frontend_identity_and_launch_arguments_are_preserved() -> None:
    frontend = _frontend_from_args(
        arguments(
            window_class="ConsumerWindow",
            window_title="Consumer",
            arg=["--safe-mode", "--fixture", "one"],
        )
    )

    assert frontend.name == "consumer"
    assert frontend.main_window.class_name == "ConsumerWindow"
    assert frontend.main_window.title == "Consumer"
    assert frontend.launch_args == ("--safe-mode", "--fixture", "one")


def test_frontend_requires_a_verified_window_identity() -> None:
    with pytest.raises(ConfigurationError, match="main-window identity"):
        _frontend_from_args(arguments())


def test_frontend_rejects_two_title_match_modes() -> None:
    with pytest.raises(ConfigurationError, match="not both"):
        _frontend_from_args(
            arguments(window_title="Consumer", window_title_contains="Consumer")
        )
