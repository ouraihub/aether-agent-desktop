"""Public protocols and immutable values used by GUI test scenarios."""

from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import Protocol, runtime_checkable


@dataclass(frozen=True)
class WindowSpec:
    class_name: str | None = None
    title: str | None = None
    title_contains: str | None = None


@dataclass(frozen=True)
class WindowSnapshot:
    pid: int
    hwnd: int
    title: str
    class_name: str
    window_rect: tuple[int, int, int, int]
    client_rect: tuple[int, int, int, int]
    dpi: int


@dataclass(frozen=True)
class DialogControl:
    hwnd: int
    class_name: str
    text: str


@runtime_checkable
class ProcessLauncher(Protocol):
    def start(self, command: Sequence[str], cwd: Path) -> SpawnedProcess: ...


@runtime_checkable
class SpawnedProcess(Protocol):
    @property
    def pid(self) -> int: ...

    def poll(self) -> int | None: ...
    def wait(self, timeout: float | None = None) -> int: ...
    def terminate(self) -> None: ...
    def kill(self) -> None: ...

@runtime_checkable
class WindowDriver(Protocol):
    """Operations a scenario may perform on one verified owned window."""

    def snapshot(self) -> WindowSnapshot: ...
    def focus(self) -> None: ...
    def maximize(self) -> None: ...
    def resize_client(self, width: int, height: int) -> WindowSnapshot: ...
    def click_client(self, x: int, y: int) -> None: ...
    def hover_client(self, x: int, y: int) -> None: ...
    def send_key(
        self,
        virtual_key: int,
        *,
        ctrl: bool = False,
        shift: bool = False,
        alt: bool = False,
    ) -> None: ...
    def type_text(self, text: str, *, replace: bool = False) -> None: ...
    def type_ascii(self, text: str) -> None: ...
    def screenshot(self, path: Path) -> WindowSnapshot: ...
    def controls(self) -> list[DialogControl]: ...
    def click_control(self, text: str, *, class_name: str | None = None) -> None: ...
    def focus_control(self, text: str, *, class_name: str | None = None) -> None: ...
    def set_filename(self, filename: str, *, cancel: bool = False) -> None: ...


@runtime_checkable
class FrontendAdapter(Protocol):
    """Frontend identity used to bind a scenario to its owned main window."""

    name: str
    main_window: WindowSpec
    launch_args: tuple[str, ...]
