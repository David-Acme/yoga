#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Checks that the build keeps the determinism guarantee.

Usage:
  check.py flags <compile_commands.json> <repository root>
  check.py hash <nacar_determinism> <expected-sha256.txt>

hash fails unless the program prints the recorded hashes: the file holds that of
the 2D layout and then that of the depth axis. flags fails unless
every library source is compiled with contraction and fast math off, as the last
such options of its command, and unless the builds that do not use
yoga/CMakeLists.txt (javascript/ and Package.swift) pass them too.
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
# Every option that lets the compiler assume there is no NaN. An undefined value
# is a NaN in Yoga.
FAST_MATH = re.compile(
    r"(?<!\S)(?:/clang:)?(-f(?:no-)?fast-math|-f(?:no-)?finite-math-only"
    r"|-ffp-model=\S+|-Ofast|[/-]fp:(?:precise|strict|fast))(?!\S)"
)
MSVC_OFF = {"/fp:precise", "/fp:strict", "-fp:precise", "-fp:strict"}
RULES = (
    ("contraction", CONTRACTION, {"-ffp-contract=off"} | MSVC_OFF),
    ("fast math", FAST_MATH, {"-fno-fast-math"} | MSVC_OFF),
)
OTHER_BUILDS = ("javascript/CMakeLists.txt", "Package.swift")
# The program's lines, in the order expected-sha256.txt records them
HASHES = ("total", "depth")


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
        for name, pattern, off in RULES:
            options = pattern.findall(command)
            if not options or options[-1] not in off:
                problems.append(
                    f"{source.relative_to(library.parent)}: {name} is not off "
                    f"(options: {' '.join(options) or 'none'})"
                )
    if not checked:
        problems.append(f"no library source in {commands}")
    for name in OTHER_BUILDS:
        code = re.sub(r"(?m)^\s*(?:#|//).*$", "", (root / name).read_text())
        for option in ("-fno-fast-math", "-ffp-contract=off"):
            if option not in re.split(r"[\s\"(),\[\]]+", code):
                problems.append(f"{name}: does not pass {option}")
    return problems


def hash_problems(program: str, expected_file: Path) -> List[str]:
    expected = expected_file.read_text().split()
    if len(expected) != len(HASHES):
        return [f"{expected_file.name} records {len(expected)} hashes, not {len(HASHES)}"]
    result = subprocess.run([program], capture_output=True, text=True)
    if result.returncode != 0:
        return [f"{program} failed: {result.stderr.strip()}"]
    problems = []
    for name, recorded in zip(HASHES, expected):
        found = re.search(rf"^{name} sha256 ([0-9a-f]{{64}})\r?$", result.stdout, re.M)
        if found is None:
            problems.append(f"{program} prints no {name} sha256")
        elif found.group(1) != recorded:
            problems.append(
                f"the {name} hash is {found.group(1)}, and {expected_file.name} "
                f"records {recorded}. See nacar/determinism/README.md before "
                "changing that file."
            )
    return problems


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
