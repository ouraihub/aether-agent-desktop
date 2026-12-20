"""Generic frontend identity supplied by a product's CLI or adapter."""

from __future__ import annotations

from dataclasses import dataclass

from .contracts import WindowSpec


@dataclass(frozen=True)
class GenericFrontend:
    """Window identity and launch arguments for any desktop application."""

    name: str
    main_window: WindowSpec
    launch_args: tuple[str, ...] = ()
