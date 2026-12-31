#!/usr/bin/env python3
"""Recover the accepted IntMod flag from the stripped player binary."""

from __future__ import annotations

import argparse
from pathlib import Path
import sys

from intmod_solver import (
    IntModSolveError,
    check_flag,
    extract_trace,
    read_trace,
    recover_flag,
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="stripped IntMod player ELF")
    parser.add_argument(
        "--trace",
        type=Path,
        help="use trace JSON previously produced by extract_trace.py",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="submit the recovered value to the player binary",
    )
    arguments = parser.parse_args()

    try:
        trace = read_trace(arguments.trace) if arguments.trace else extract_trace(arguments.binary)
        flag = recover_flag(trace)
        if arguments.check:
            check_flag(arguments.binary, flag)
    except IntModSolveError as error:
        print(f"solve failed: {error}", file=sys.stderr)
        return 1

    sys.stdout.buffer.write(flag + b"\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
