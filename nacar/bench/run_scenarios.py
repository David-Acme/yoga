#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Counts the instructions of nacar's scenarios and of upstream's captures.

nacar's scenarios run under cachegrind, which counts only the region that
nacar-bench marks with client requests (see Scenarios.cpp). The captures run
under callgrind with --toggle-collect=YGNodeCalculateLayout, as in
benchmark/compare_instructions.py, because cachegrind has no toggle option.

Usage:
  run_scenarios.py scenarios --bench <nacar-bench> [--valgrind <valgrind>]
      [--repeat N] [--out <dir>]
  run_scenarios.py captures --bench <upstream benchmark> --captures <dir>
      [--valgrind <valgrind>] [--repeat N] [--out <dir>]

Each run prints one row. With --repeat N, a scenario is run N times and the
row says whether the counts and the layout hash were the same in every run.
"""

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path
from typing import Dict, Optional

SHAPES = ["flat", "nested", "text"]
SIZES = [200, 2000, 10000]
OPERATIONS = ["full", "leaf-size", "leaf-style", "no-change", "root-resize"]
ERRATA_MODES = [None, "none"]

SCENARIO_FIELDS = re.compile(
    r"region_allocations=(\d+) region_bytes=(\d+) region_measure_calls=(\d+)"
)
HASH_FIELD = re.compile(r"layout_hash=([0-9a-f]+)")
BUILD_FIELD = re.compile(r"build_allocations=(\d+)")
I_REFS = re.compile(r"I\s+refs:\s+([\d,]+)")
CALLGRIND_TOTALS = re.compile(r"^totals: (\d+)", re.M)


def run_cachegrind(
    valgrind: str, bench: str, shape: str, nodes: int, operation: str, out: Path
) -> Dict[str, object]:
    command = [
        valgrind,
        "--tool=cachegrind",
        "--cache-sim=no",
        "--instr-at-start=no",
        f"--cachegrind-out-file={out}",
        bench,
        shape,
        str(nodes),
        operation,
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    refs = I_REFS.search(result.stderr)
    fields = SCENARIO_FIELDS.search(result.stdout)
    hash_match = HASH_FIELD.search(result.stdout)
    build = BUILD_FIELD.search(result.stdout)
    if not (refs and fields and hash_match and build):
        raise RuntimeError(f"unexpected output for {shape} {nodes} {operation}")
    return {
        "instructions": int(refs.group(1).replace(",", "")),
        "allocations": int(fields.group(1)),
        "bytes": int(fields.group(2)),
        "measure_calls": int(fields.group(3)),
        "build_allocations": int(build.group(1)),
        "layout_hash": hash_match.group(1),
    }


def run_callgrind(
    valgrind: str,
    bench: str,
    capture: Path,
    errata: Optional[str],
    relayout: bool,
    out: Path,
) -> int:
    command = [
        valgrind,
        "--tool=callgrind",
        "--collect-atstart=no",
        "--toggle-collect=YGNodeCalculateLayout",
        f"--callgrind-out-file={out}",
        bench,
        "--repetitions",
        "1",
        "--no-measure-delay",
    ]
    if errata is not None:
        command += ["--errata", errata]
    if relayout:
        command.append("--relayout")
    command.append(str(capture))
    subprocess.run(command, capture_output=True, text=True, check=True)
    with open(out) as f:
        match = CALLGRIND_TOTALS.search(f.read())
    if match is None:
        raise RuntimeError(f"no totals in {out}")
    return int(match.group(1))


def scenarios_mode(args: argparse.Namespace) -> int:
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    print(
        "| Shape | Nodes | Operation | Instructions | Allocations | Bytes "
        "| Build allocations | Measure calls | Deterministic |"
    )
    print("| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | --- |")
    stable = True
    for shape in SHAPES:
        for nodes in SIZES:
            for operation in OPERATIONS:
                runs = []
                for repeat in range(args.repeat):
                    out = out_dir / f"{shape}-{nodes}-{operation}.{repeat}.out"
                    runs.append(
                        run_cachegrind(
                            args.valgrind, args.bench, shape, nodes, operation, out
                        )
                    )
                first = runs[0]
                deterministic = all(run == first for run in runs)
                print(
                    f"| {shape} | {nodes} | {operation} | "
                    f"{first['instructions']:,} | {first['allocations']:,} | "
                    f"{first['bytes']:,} | {first['build_allocations']:,} | "
                    f"{first['measure_calls']:,} | "
                    f"{'yes' if deterministic else 'NO'} ({args.repeat} runs) |",
                    flush=True,
                )
                if not deterministic:
                    stable = False
                    print(f"  runs differ: {runs}", file=sys.stderr)
    return 0 if stable else 1


def captures_mode(args: argparse.Namespace) -> int:
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    captures = sorted(Path(args.captures).glob("*.json"))
    if not captures:
        sys.exit(f"No captures (*.json) in {args.captures}")
    print(
        "| Capture | Errata | First layout instructions | Relayout instructions "
        "(relayouts after the first layout, as in compare_instructions.py) | Deterministic |"
    )
    print("| --- | --- | ---: | ---: | --- |")
    stable = True
    for capture in captures:
        for errata in ERRATA_MODES:
            label = errata or "as captured"
            tag = errata or "captured"
            firsts = []
            relayouts = []
            for repeat in range(args.repeat):
                first_out = out_dir / f"{capture.stem}-{tag}-first.{repeat}.out"
                relayout_out = out_dir / f"{capture.stem}-{tag}-relayout.{repeat}.out"
                first = run_callgrind(
                    args.valgrind, args.bench, capture, errata, False, first_out
                )
                relayout = run_callgrind(
                    args.valgrind, args.bench, capture, errata, True, relayout_out
                )
                firsts.append(first)
                relayouts.append(relayout - first)
            deterministic = len(set(firsts)) == 1 and len(set(relayouts)) == 1
            stable = stable and deterministic
            print(
                f"| {capture.stem} | {label} | {firsts[0]:,} | "
                f"{relayouts[0]:,} | "
                f"{'yes' if deterministic else 'NO'} ({args.repeat} runs) |",
                flush=True,
            )
    return 0 if stable else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    sub = parser.add_subparsers(dest="mode", required=True)

    scenarios = sub.add_parser("scenarios")
    scenarios.add_argument("--bench", required=True)
    scenarios.add_argument("--valgrind", default="valgrind")
    scenarios.add_argument("--repeat", type=int, default=1)
    scenarios.add_argument("--out", required=True)
    scenarios.set_defaults(run=scenarios_mode)

    captures = sub.add_parser("captures")
    captures.add_argument("--bench", required=True)
    captures.add_argument("--captures", required=True)
    captures.add_argument("--valgrind", default="valgrind")
    captures.add_argument("--repeat", type=int, default=1)
    captures.add_argument("--out", required=True)
    captures.set_defaults(run=captures_mode)

    args = parser.parse_args()
    args.bench = os.path.abspath(args.bench)
    if args.repeat < 1:
        parser.error("--repeat must be at least 1")
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
