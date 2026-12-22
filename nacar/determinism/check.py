#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Checks that the build keeps the determinism guarantee.

Usage:
  check.py flags <compile_commands.json> <repository root>
  check.py hash <nacar_determinism> <expected-sha256.txt>

hash fails unless the program's total is the recorded one. flags fails unless every library source is compiled with contraction off, as
the last contraction option of its command, and unless the builds that do not
use yoga/CMakeLists.txt (javascript/ and Package.swift) pass it too.
"""

import json
import re
import subprocess
import sys
from pathlib import Path
from typing import List

# Every option that decides contraction, in the spellings of GCC, Clang, MSVC
# and clang-cl. The last one on a command line wins.
CONTRACTION = re.compile(
    r"(?<!\S)(?:/clang:)?(-ffp-contract=\S+|-ffp-model=\S+|-ffast-math"
    r"|-Ofast|[/-]fp:(?:precise|strict|fast|contract))(?!\S)"
)
OFF = {"-ffp-contract=off", "/fp:precise", "/fp:strict", "-fp:precise", "-fp:strict"}
OTHER_BUILDS = ("javascript/CMakeLists.txt", "Package.swift")


def flag_problems(commands: Path, root: Path) -> List[str]:
    library = (root / "yoga").resolve()
    problems = []
    checked = 0
    for entry in json.loads(commands.read_text()):
        source = Path(entry["directory"], entry["file"]).resolve()
        if library not in source.parents:
            continue
        checked += 1
        command = entry.get("command") or " ".join(entry["arguments"])
        options = CONTRACTION.findall(command)
        if not options or options[-1] not in OFF:
            problems.append(
                f"{source.relative_to(library.parent)}: contraction is not off "
                f"(options: {' '.join(options) or 'none'})"
            )
    if not checked:
        problems.append(f"no library source in {commands}")
    for name in OTHER_BUILDS:
        text = (root / name).read_text()
        if not re.search(r"""^\s*(?:\.unsafeFlags\(\[")?-ffp-contract=off\b""", text, re.M):
            problems.append(f"{name}: does not pass -ffp-contract=off")
    return problems


def hash_problems(program: str, expected_file: Path) -> List[str]:
    expected = expected_file.read_text().strip()
    result = subprocess.run([program], capture_output=True, text=True)
    total = re.search(r"^total sha256 ([0-9a-f]{64})\r?$", result.stdout, re.M)
    if result.returncode != 0 or total is None:
        return [f"{program} failed: {result.stderr.strip()}"]
    if total.group(1) != expected:
        return [
            f"the layout hash is {total.group(1)}, and {expected_file.name} "
            f"records {expected}. See nacar/determinism/README.md before "
            "changing that file."
        ]
    return []


def main(argv: List[str]) -> int:
    if len(argv) == 3 and argv[0] == "flags":
        problems = flag_problems(Path(argv[1]), Path(argv[2]))
    elif len(argv) == 3 and argv[0] == "hash":
        problems = hash_problems(argv[1], Path(argv[2]))
    else:
        print(__doc__, file=sys.stderr)
        return 2
    for problem in problems:
        print(problem)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
