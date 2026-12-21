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
  run_scenarios.py compare --base <dir> --head <dir> [--margin-percent P]
  run_scenarios.py captures --bench <upstream benchmark> --captures <dir>
      [--valgrind <valgrind>] [--repeat N] [--out <dir>]

Each run prints one row. With --repeat N, a scenario is run N times and the
row says whether the counts and the layout hash were the same in every run.

compare reads two output directories written by the scenarios mode and prints
one row per scenario. It fails if a head instruction count is above the base by
more than the margin (0.1 % by default), or if a head allocation count (region
or build) is above the base at all. Improvements are reported and never fail.
"""

import argparse
import json
import math
import os
import re
import subprocess
import sys
from fractions import Fraction
from pathlib import Path
from typing import Dict, Iterator, List, Optional, Tuple

SHAPES = ["flat", "nested", "text"]
SIZES = [200, 2000, 10000]
OPERATIONS = ["full", "leaf-size", "leaf-style", "no-change", "root-resize"]
TARGETED = [("percent", 200, "owner-noise")]
MATRIX = [
    (shape, nodes, operation)
    for shape in SHAPES
    for nodes in SIZES
    for operation in OPERATIONS
] + TARGETED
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


def run_matrix(
    valgrind: str, bench: str, out_dir: Path, repeat: int
) -> Iterator[Tuple[str, int, str, List[Dict[str, object]]]]:
    out_dir.mkdir(parents=True, exist_ok=True)
    for shape, nodes, operation in MATRIX:
        name = f"{shape}-{nodes}-{operation}"
        runs = []
        for index in range(repeat):
            out = out_dir / f"{name}.{index}.out"
            runs.append(
                run_cachegrind(valgrind, bench, shape, nodes, operation, out)
            )
        (out_dir / f"{name}.json").write_text(json.dumps(runs))
        yield shape, nodes, operation, runs


def scenarios_mode(args: argparse.Namespace) -> int:
    print(
        "| Shape | Nodes | Operation | Instructions | Allocations | Bytes "
        "| Build allocations | Measure calls | Deterministic |"
    )
    print("| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | --- |")
    stable = True
    for shape, nodes, operation, runs in run_matrix(
        args.valgrind, args.bench, Path(args.out), args.repeat
    ):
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


def load_records(directory: str) -> Dict[str, Dict[str, object]]:
    records = {}
    for path in sorted(Path(directory).glob("*.json")):
        runs = json.loads(path.read_text())
        if any(run != runs[0] for run in runs):
            sys.exit(f"runs differ in {path}")
        records[path.stem] = runs[0]
    if not records:
        sys.exit(f"No scenario records (*.json) in {directory}")
    return records


def compare_mode(args: argparse.Namespace) -> int:
    base = load_records(args.base)
    head = load_records(args.head)
    if base.keys() != head.keys():
        sys.exit(
            f"scenarios differ: only in base {sorted(base.keys() - head.keys())}, "
            f"only in head {sorted(head.keys() - base.keys())}"
        )
    factor = 1 + args.margin_percent / 100
    print("| Scenario | Base | Head | Delta % | Limit | Result |")
    print("| --- | ---: | ---: | ---: | ---: | --- |")
    failed = 0
    improved = 0
    for name in sorted(base):
        b = base[name]
        h = head[name]
        limit = b["instructions"] * factor
        results = []
        if h["instructions"] > limit:
            results.append("FAIL instructions")
        for field, label in (
            ("allocations", "allocations"),
            ("build_allocations", "build allocations"),
        ):
            if h[field] > b[field]:
                results.append(f"FAIL {label} {b[field]:,} -> {h[field]:,}")
        if results:
            failed += 1
        elif h["instructions"] < b["instructions"]:
            improved += 1
            results.append("improved")
        else:
            results.append("ok")
        delta = (h["instructions"] - b["instructions"]) / b["instructions"] * 100
        print(
            f"| {name} | {b['instructions']:,} | {h['instructions']:,} | "
            f"{delta:+.3f} | {math.floor(limit):,} | {'; '.join(results)} |"
        )
    print(
        f"\n{len(base)} scenarios, {failed} failed, {improved} improved "
        f"(margin {float(args.margin_percent)}% on instructions, "
        "no rise in allocations)"
    )
    return 1 if failed else 0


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
    scenarios.add_argument("--bench", required=True, type=os.path.abspath)
    scenarios.add_argument("--valgrind", default="valgrind")
    scenarios.add_argument("--repeat", type=int, default=1)
    scenarios.add_argument("--out", required=True)
    scenarios.set_defaults(run=scenarios_mode)

    compare = sub.add_parser("compare")
    compare.add_argument("--base", required=True)
    compare.add_argument("--head", required=True)
    compare.add_argument("--margin-percent", type=Fraction, default="0.1")
    compare.set_defaults(run=compare_mode)

    captures = sub.add_parser("captures")
    captures.add_argument("--bench", required=True, type=os.path.abspath)
    captures.add_argument("--captures", required=True)
    captures.add_argument("--valgrind", default="valgrind")
    captures.add_argument("--repeat", type=int, default=1)
    captures.add_argument("--out", required=True)
    captures.set_defaults(run=captures_mode)

    args = parser.parse_args()
    if getattr(args, "repeat", 1) < 1:
        parser.error("--repeat must be at least 1")
    if args.run is compare_mode and args.margin_percent < 0:
        parser.error("--margin-percent must not be negative")
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
