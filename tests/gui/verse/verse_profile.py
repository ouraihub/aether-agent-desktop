"""Verse-specific environment for an isolated test process."""

from __future__ import annotations

from pathlib import Path
import shutil

from pycore.gui import SubprocessLauncher


def isolated_verse_launcher(profile: Path, *, sample: bool = False) -> SubprocessLauncher:
    recovery = profile / "Aether" / "Verse" / "recovery"
    if recovery.exists():
        shutil.rmtree(recovery)
    environment = {
        "APPDATA": str(profile),
        "LOCALAPPDATA": str(profile),
    }
    if sample:
        environment["VERSE_START_SAMPLE"] = "1"
    return SubprocessLauncher(env_overrides=environment)
