"""Scenario protocol and registry."""

from __future__ import annotations

from typing import Protocol

from ..runtime.session import GuiSession


class Scenario(Protocol):
    name: str

    def run(self, session: GuiSession) -> None: ...


_REGISTRY: dict[str, type[Scenario]] = {}


def register(scenario: type[Scenario]) -> type[Scenario]:
    if scenario.name in _REGISTRY:
        raise ValueError(f"Duplicate GUI scenario: {scenario.name}")
    _REGISTRY[scenario.name] = scenario
    return scenario


def names() -> tuple[str, ...]:
    return tuple(sorted(_REGISTRY))


@register
class BaselineScenario:
    name = "baseline"

    def run(self, session: GuiSession) -> None:
        session.capture("scenario-baseline")


def create(name: str) -> Scenario:
    try:
        scenario = _REGISTRY[name]
    except KeyError as exc:
        message = f"Unknown scenario {name!r}; available: {', '.join(names())}"
        raise KeyError(message) from exc
    return scenario()
