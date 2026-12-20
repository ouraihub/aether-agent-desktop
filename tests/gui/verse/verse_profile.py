"""Verse-specific environment for an isolated test process."""

from __future__ import annotations

from pathlib import Path

from pycore.gui import SubprocessLauncher


def isolated_verse_launcher(profile: Path) -> SubprocessLauncher:
    return SubprocessLauncher(
        env_overrides={"APPDATA": str(profile), "LOCALAPPDATA": str(profile)},
    )
