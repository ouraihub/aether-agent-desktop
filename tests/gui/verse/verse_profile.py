"""Verse-specific environment for an isolated test process."""

from __future__ import annotations

from pathlib import Path
import shutil

from pycore.gui import SubprocessLauncher


def isolated_verse_launcher(profile: Path) -> SubprocessLauncher:
    recovery = profile / "Aether" / "Verse" / "recovery"
    if recovery.exists():
        shutil.rmtree(recovery)
    return SubprocessLauncher(
        env_overrides={"APPDATA": str(profile), "LOCALAPPDATA": str(profile)},
    )
