"""Verse executable and evidence options for its GUI regression."""

from pathlib import Path

import pytest

pytest_plugins = ["gui_testkit.testing.pytest_plugin"]


def pytest_addoption(parser: pytest.Parser) -> None:
    group = parser.getgroup("Verse GUI")
    group.addoption("--verse-exe", type=Path, help="Path to the Windows Verse EXE")
    group.addoption("--evidence-dir", type=Path, help="Directory for screenshots and logs")


@pytest.fixture
def executable(request: pytest.FixtureRequest) -> Path:
    path = request.config.getoption("--verse-exe")
    if path is None or not path.is_file():
        raise pytest.UsageError("Provide an existing Verse executable with --verse-exe")
    return path


@pytest.fixture
def evidence(request: pytest.FixtureRequest, tmp_path: Path) -> Path:
    root = request.config.getoption("--evidence-dir")
    return root / request.node.name if root is not None else tmp_path / "evidence"
