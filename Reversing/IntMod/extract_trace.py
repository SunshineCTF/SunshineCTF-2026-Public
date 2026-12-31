#!/usr/bin/env python3
"""Extract IntMod's authenticated logical operation trace from a player ELF."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

from intmod_solver import IntModSolveError, extract_trace, write_trace


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="stripped IntMod player ELF")
    parser.add_argument("-o", "--output", type=Path, help="write trace JSON here")
    arguments = parser.parse_args()

    try:
        trace = extract_trace(arguments.binary)
        if arguments.output is None:
            json.dump(trace.to_dict(), sys.stdout, indent=2, sort_keys=True)
            sys.stdout.write("\n")
        else:
            write_trace(trace, arguments.output)
            print(
                f"extracted {len(trace.operations)} reachable operations "
                f"from {trace.descriptor_count} descriptors into {arguments.output}"
            )
    except IntModSolveError as error:
        print(f"trace extraction failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
