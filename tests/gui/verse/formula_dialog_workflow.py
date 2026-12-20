"""Verify the reference-style formula block dialog on a new document."""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageChops
from pycore.gui import GenericFrontend, WindowSpec
from pycore.gui.testing.pytest_plugin import GuiSessionFactory

from editor_workflow import EditorWorkflow
from startup import dismiss_startup_warnings
from verse_profile import isolated_verse_launcher


FORMULA = "a_{ij}^{2} + b^3_{2}=x^{t} + y' + x''_{12}"
STRUCTURES = "\n".join(
    (
        r"\begin{aligned}",
        r"F(x)&=\left(\frac{1}{\sqrt[3]{1+x^2}}\right)"
        r"+\lim_{n\to\infty}\sum_{k=1}^{n}\frac{1}{k^2}"
        r"+\int_0^1 x^2\,dx\\",
        r"M&=\begin{pmatrix}a & b \\ c & d\end{pmatrix}\\",
        r"g(x)&=\begin{cases}x^2 & x\geq 0 \\ -x & x<0\end{cases}",
        r"\end{aligned}",
    )
)


def assert_preview_changed(
    evidence: Path, prefix: str, row: tuple[int, int, int, int] = (290, 143, 970, 181)
) -> None:
    # Only compare the preview, not the input or its caret.
    with Image.open(evidence / f"{prefix}-open.png") as before:
        with Image.open(evidence / f"{prefix}-typed.png") as after:
            difference = ImageChops.difference(
                before.convert("RGB").crop(row), after.convert("RGB").crop(row)
            )
    assert difference.getbbox(), "typing did not update the paper preview"


def assert_source(workflow: EditorWorkflow, expected: str, *, toggle=True) -> None:
    if toggle:
        workflow.window.send_key(0xBF, ctrl=True)
        workflow.settle()
    workflow.select_all()
    source = workflow.copy_selection().replace("\r\n", "\n")
    assert source == expected, f"expected {expected!r}, got {source!r}"
    if toggle:
        workflow.window.send_key(0xBF, ctrl=True)
        workflow.settle()


def run(executable: Path, evidence: Path, factory: GuiSessionFactory) -> None:
    profile = evidence / "profile"
    profile.mkdir(parents=True, exist_ok=True)
    frontend = GenericFrontend(
        name="verse-formula-dialog",
        main_window=WindowSpec(class_name="LVGL.Window", title="Verse"),
    )
    with factory(
        executable,
        frontend,
        evidence_dir=evidence,
        client_size=(1009, 696),
        process_launcher=isolated_verse_launcher(profile),
    ) as session:
        dismiss_startup_warnings(session)
        workflow = EditorWorkflow(session, evidence)
        workflow.new_document()
        workflow.window.send_key(ord("B"), ctrl=True, alt=True)
        workflow.settle()
        workflow.capture("formula-dialog-open")
        workflow.window.type_ascii(FORMULA)
        workflow.settle()
        workflow.capture("formula-dialog-typed")
        assert_preview_changed(evidence, "formula-dialog")
        workflow.window.send_key(0x0D, ctrl=True)
        workflow.settle()
        workflow.capture("formula-dialog-committed")
        assert_source(workflow, f"$$\n{FORMULA}\n$$\n")

        workflow.new_document()
        workflow.window.send_key(ord("B"), ctrl=True, alt=True)
        workflow.settle()
        workflow.capture("structures-open")
        workflow.type_text(STRUCTURES, capture="structures-typed")
        assert_preview_changed(evidence, "structures")
        workflow.window.send_key(0x0D, ctrl=True)
        workflow.settle()
        workflow.capture("structures-committed")
        assert_source(workflow, f"$$\n{STRUCTURES}\n$$\n")

        workflow.new_document()
        workflow.type_text("keep this text")
        workflow.select_all()
        workflow.window.send_key(ord("B"), ctrl=True, alt=True)
        workflow.settle()
        workflow.window.type_ascii("z^2")
        workflow.window.send_key(0x1B)
        workflow.settle()
        assert_source(workflow, "keep this text")

        workflow.window.send_key(0xBF, ctrl=True)
        workflow.settle()
        workflow.select_all()
        workflow.window.send_key(ord("B"), ctrl=True, alt=True)
        workflow.settle()
        workflow.capture("source-mode-open")
        workflow.type_text(r"\frac{x}{y}", capture="source-mode-typed")
        assert_preview_changed(evidence, "source-mode", (170, 230, 840, 300))
        workflow.window.send_key(0x1B)
        workflow.settle()
        assert_source(workflow, "keep this text", toggle=False)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.evidence, GuiSessionFactory())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
