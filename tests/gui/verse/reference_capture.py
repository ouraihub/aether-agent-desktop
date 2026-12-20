"""Capture the real reference application with the shared GUI framework."""

from __future__ import annotations

import argparse
from pathlib import Path

from reference import reference_session


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    with reference_session(args.exe, args.evidence):
        pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
