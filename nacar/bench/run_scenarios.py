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

cycles compares two build directories on the hardware counters. One linked
binary is not enough, because cycles change with where the linker puts each
function. So it links the program of Counters.cpp against each build's library
several times, in a random function order each time (lld --shuffle-sections),
runs base and head interleaved from a fresh copy at one path, and prints the
change of each counter with two standard errors over the orders. Linux only.

Usage:
  run_scenarios.py scenarios --bench <nacar-bench> [--valgrind <valgrind>]
      [--repeat N] [--allow-unknown] [--out <dir>]
  run_scenarios.py compare --base <dir> --head <dir> [--margin-percent P]
  run_scenarios.py captures --bench <upstream benchmark> --captures <dir>
      [--valgrind <valgrind>] [--repeat N] [--out <dir>]
  run_scenarios.py cycles --base <build> (--head <build> | --self-check)
      [--linker <ld.lld>] [--links N] [--rounds N] [--cpu N]
      [--scenario "<shape> <nodes> <operation>"]...

Each run prints one row. With --repeat N, a scenario is run N times and the
row says whether the counts and the layout hash were the same in every run.

compare reads two output directories written by the scenarios mode and prints
one row per scenario. It fails if a head instruction count is above the base by
more than the margin (0.1 % by default), or if a head allocation count (region
or build) is above the base at all. Improvements are reported and never fail.
A base older than a scenario does not know it: with --allow-unknown the scenarios
mode records that, and compare lists the scenario as new. A scenario without a
record on either side is always an error.
"""

import argparse
import hashlib
import json
import math
import os
import re
import shlex
import shutil
import statistics
import subprocess
import sys
import tempfile
from fractions import Fraction
from pathlib import Path
from typing import Dict, Iterator, List, NamedTuple, Optional, Tuple

SIZES = [200, 2000, 10000]
OPERATIONS = [
    "full",
    "leaf-size",
    "leaf-style",
    "no-change",
    "root-resize",
    "clone-leaf",
]
SHAPES = {
    "flat": OPERATIONS,
    "nested": OPERATIONS,
    "text": OPERATIONS,
    "list": ["full", "grow-whole", "grow-fraction", "clone-leaf"],
}
# The same trees with grid containers.
GRID_SHAPES = ["grid-flat", "grid-nested", "grid-text"]
GRID_SIZES = [200, 2000]
# The same trees with `position: static` below the root, which then has to look
# for its absolute boxes in all of them.
STATIC_SHAPES = ["static-flat", "static-nested", "static-list"]
STATIC_OPERATIONS = ["full", "leaf-size", "no-change", "clone-leaf"]
# A pair of items in grid lanes, and a gallery.
LANES_SHAPES = ["lanes-flat", "lanes-text"]
LANES_SIZES = [3, 200]
LANES_OPERATIONS = ["full", "root-resize"]
TARGETED = [
    ("percent", 200, "owner-noise"),
    ("grid-dense", 200, "full"),
    ("grid-dense", 2000, "full"),
]
MATRIX = [
    (shape, nodes, operation)
    for shape, operations in SHAPES.items()
    for nodes in SIZES
    for operation in operations
] + [
    (shape, nodes, operation)
    for shape in GRID_SHAPES
    for nodes in GRID_SIZES
    for operation in OPERATIONS
] + [
    (shape, nodes, operation)
    for shape in STATIC_SHAPES
    for nodes in GRID_SIZES
    for operation in STATIC_OPERATIONS
] + [
    (shape, nodes, operation)
    for shape in LANES_SHAPES
    for nodes in LANES_SIZES
    for operation in LANES_OPERATIONS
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
) -> Optional[Dict[str, object]]:
    """The counts of one run, or None if the benchmark does not know the scenario."""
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
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode == 2 and "usage: nacar-bench" in result.stderr:
        return None
    result.check_returncode()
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
    valgrind: str, bench: str, out_dir: Path, repeat: int, allow_unknown: bool
) -> Iterator[Tuple[str, int, str, List[Optional[Dict[str, object]]]]]:
    out_dir.mkdir(parents=True, exist_ok=True)
    for shape, nodes, operation in MATRIX:
        name = f"{shape}-{nodes}-{operation}"
        runs = []
        for index in range(repeat):
            out = out_dir / f"{name}.{index}.out"
            runs.append(
                run_cachegrind(valgrind, bench, shape, nodes, operation, out)
            )
        if None in runs and not allow_unknown:
            raise RuntimeError(f"{bench} does not know {shape} {nodes} {operation}")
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
        args.valgrind, args.bench, Path(args.out), args.repeat, args.allow_unknown
    ):
        first = runs[0]
        if first is None:
            print(f"| {shape} | {nodes} | {operation} | unknown | | | | | |", flush=True)
            continue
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


def load_records(directory: str) -> Dict[str, Optional[Dict[str, object]]]:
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
    unknown = sorted(name for name in head if head[name] is None)
    if unknown:
        sys.exit(f"the head does not know {unknown}")
    new = sum(record is None for record in base.values())
    if new == len(base):
        sys.exit("the base knows none of the scenarios")
    factor = 1 + args.margin_percent / 100
    print("| Scenario | Base | Head | Delta % | Limit | Result |")
    print("| --- | ---: | ---: | ---: | ---: | --- |")
    failed = 0
    improved = 0
    for name in sorted(base):
        b = base[name]
        h = head[name]
        if b is None:
            print(f"| {name} | | {h['instructions']:,} | | | new |")
            continue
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
        f"\n{len(base)} scenarios, {failed} failed, {improved} improved, {new} new "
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


# The scenarios of a default cycles run: about a minute.
CYCLE_SCENARIOS = [
    "nested 10000 full",
    "nested 10000 leaf-size",
    "nested 200 root-resize",
    "flat 10000 full",
    "flat 10000 leaf-size",
    "text 10000 full",
    "text 10000 leaf-size",
]
COUNTERS = ["cycles", "instructions", "branch-misses", "l1d-misses"]
COUNTER_LINE = re.compile(
    "".join(rf"{name}=(\d+|missing) " for name in COUNTERS)
    + r"layout_hash=([0-9a-f]+)$"
)
# Below this, in percent, a change is not reported as significant: counts such
# as instructions hardly vary, so their interval is narrower than the noise of
# the measurement itself.
RESOLUTION_PERCENT = 0.05

Counts = Dict[str, Optional[int]]


class Change(NamedTuple):
    base: float
    head: float
    percent: float
    two_se: float

    @property
    def significant(self) -> bool:
        return abs(self.percent) > max(self.two_se, RESOLUTION_PERCENT)


class Build(NamedTuple):
    source: str
    library: str
    compiler: str
    flags: List[str]
    linker_flags: List[str]
    valgrind_include: str


def change_of(base: List[float], head: List[float]) -> Optional[Change]:
    """The change of the mean over the function orders, one value for each.

    Returns None if the base counts nothing, as it then has no percentage."""
    mean_base = statistics.mean(base)
    mean_head = statistics.mean(head)
    if mean_base == 0:
        return None
    error = math.sqrt(
        statistics.variance(base) / len(base) + statistics.variance(head) / len(head)
    )
    return Change(
        mean_base,
        mean_head,
        (mean_head / mean_base - 1) * 100,
        2 * error / mean_base * 100,
    )


def parse_counters(output: str) -> Tuple[Counts, str]:
    match = COUNTER_LINE.match(output.strip())
    if match is None:
        raise RuntimeError(f"unexpected output of the counters program: {output!r}")
    counts = {
        name: None if value == "missing" else int(value)
        for name, value in zip(COUNTERS, match.groups())
    }
    return counts, match.group(len(COUNTERS) + 1)


def cycle_rows(
    scenario: str, base: List[List[Counts]], head: List[List[Counts]]
) -> Iterator[Tuple[str, bool]]:
    """One table row for each counter. base[link][round] holds one run."""
    for counter in base[0][0]:
        sides = []
        for links in (base, head):
            values = [[run[counter] for run in runs] for runs in links]
            if any(value is None for runs in values for value in runs):
                break
            sides.append([statistics.median(runs) for runs in values])
        if len(sides) != 2:
            yield f"| {scenario} | {counter} | missing | missing | | | |", False
            continue
        change = change_of(*sides)
        if change is None:
            yield f"| {scenario} | {counter} | 0 | {statistics.mean(sides[1]):,.0f} | | | |", False
            continue
        yield (
            f"| {scenario} | {counter} | {change.base:,.0f} | {change.head:,.0f} | "
            f"{change.percent:+.2f} | {change.two_se:.2f} | "
            f"{'yes' if change.significant else 'no'} |",
            change.significant,
        )


def find_lld(linker: str) -> str:
    found = shutil.which(linker)
    if found is None:
        sys.exit(
            f"no linker {linker}: cycles needs lld to put the functions in "
            "random orders. Install it or pass --linker."
        )
    version = subprocess.run([found, "--version"], capture_output=True, text=True)
    if "LLD" not in version.stdout:
        sys.exit(f"{found} is not lld, and cycles needs lld's --shuffle-sections")
    return os.path.abspath(found)


def read_build(directory: Path) -> Build:
    cache_file = Path(directory) / "CMakeCache.txt"
    if not cache_file.is_file():
        sys.exit(f"{directory} is not a CMake build directory")
    cache = dict(
        re.findall(r"^([A-Za-z0-9_]+):[A-Z]+=(.*)$", cache_file.read_text(), re.M)
    )
    if cache.get("CMAKE_BUILD_TYPE") != "Release":
        sys.exit(f"{directory} is not a Release build")
    library = Path(directory).resolve() / "yoga" / "libyogacore.a"
    if not library.is_file():
        sys.exit(f"{library} is not there: build the yogacore target first")
    return Build(
        source=cache["CMAKE_HOME_DIRECTORY"],
        library=str(library),
        compiler=cache["CMAKE_CXX_COMPILER"],
        flags=shlex.split(cache.get("CMAKE_CXX_FLAGS", "")),
        linker_flags=shlex.split(cache.get("CMAKE_EXE_LINKER_FLAGS", "")),
        valgrind_include=cache.get("NACAR_BENCH_VALGRIND_INCLUDE_DIR", ""),
    )


def link_orders(
    build: Build, valgrind_include: str, lld_dir: Path, out: Path, links: int
) -> List[str]:
    """Links the counters program against the build's library in `links`
    function orders."""
    out.mkdir(parents=True)
    harness = out / "Counters.o"
    command = [build.compiler, *build.flags, "-std=c++20", "-O2", "-ffunction-sections"]
    command += [f"-I{build.source}"]
    if valgrind_include:
        command += ["-idirafter", valgrind_include]
    source = Path(__file__).resolve().parent / "Counters.cpp"
    subprocess.run([*command, "-c", str(source), "-o", str(harness)], check=True)
    programs = []
    digests = set()
    for seed in range(1, links + 1):
        program = str(out / f"counters.{seed}")
        subprocess.run(
            [
                build.compiler,
                *build.flags,
                *build.linker_flags,
                f"-B{lld_dir}",
                "-fuse-ld=lld",
                "-Wl,--gc-sections",
                f"-Wl,--shuffle-sections=.text*={seed}",
                str(harness),
                build.library,
                "-o",
                program,
            ],
            check=True,
        )
        image = Path(program).read_bytes()
        if b"LLD " not in image:
            sys.exit(f"{build.compiler} did not link with lld")
        digests.add(hashlib.sha256(image).digest())
        programs.append(program)
    if len(digests) < links:
        sys.exit("two function orders gave the same program: nothing was shuffled")
    return programs


def fresh_copy(program: Path, slot: Path) -> None:
    """Puts a new copy of the program at the slot, the one path every run uses.

    Base and head then have the same path, so the same initial stack, and no
    side keeps the same pages of memory for a whole comparison."""
    slot.unlink(missing_ok=True)
    shutil.copy(program, slot)


def cycles_mode(args: argparse.Namespace) -> int:
    if not sys.platform.startswith("linux"):
        sys.exit("cycles needs Linux perf events and runs nowhere else")
    lld = find_lld(args.linker)
    builds = [read_build(args.base), read_build(args.head or args.base)]
    base, head = builds
    if (base.compiler, base.flags, base.linker_flags) != (
        head.compiler,
        head.flags,
        head.linker_flags,
    ):
        sys.exit("base and head differ in compiler or flags, so cannot be compared")
    valgrind_include = head.valgrind_include or base.valgrind_include
    if args.cpu is None:
        args.cpu = max(os.sched_getaffinity(0))
    scenarios = args.scenario or CYCLE_SCENARIOS

    with tempfile.TemporaryDirectory() as temporary:
        directory = Path(temporary)
        (directory / "ld.lld").symlink_to(lld)
        programs = [
            link_orders(build, valgrind_include, directory, directory / side, args.links)
            for side, build in zip(("base", "head"), builds)
        ]
        # Every run below, and nothing before it, on one CPU.
        os.sched_setaffinity(0, {args.cpu})
        runs: Dict[Tuple[int, str], List[List[Counts]]] = {
            (side, scenario): [[] for _ in range(args.links)]
            for side in (0, 1)
            for scenario in scenarios
        }
        hashes: Dict[str, set] = {scenario: set() for scenario in scenarios}
        for round_index in range(args.rounds):
            for link in range(args.links):
                order = (0, 1) if (round_index + link) % 2 == 0 else (1, 0)
                for scenario in scenarios:
                    for side in order:
                        slot = directory / "run"
                        fresh_copy(Path(programs[side][link]), slot)
                        result = subprocess.run(
                            [str(slot), *scenario.split()],
                            capture_output=True,
                            text=True,
                        )
                        if result.returncode != 0:
                            sys.exit(f"{scenario}: {result.stderr.strip()}")
                        counts, layout_hash = parse_counters(result.stdout)
                        runs[side, scenario][link].append(counts)
                        hashes[scenario].add(layout_hash)

    print(
        f"User-mode counters, {args.links} function orders, {args.rounds} rounds. "
        "Change of the mean and two standard errors over the orders.\n"
    )
    print("| Scenario | Counter | Base | Head | Change % | 2 SE % | Significant |")
    print("| --- | --- | ---: | ---: | ---: | ---: | --- |")
    significant = 0
    for scenario in scenarios:
        for row, is_significant in cycle_rows(
            scenario, runs[0, scenario], runs[1, scenario]
        ):
            print(row)
            significant += is_significant
    for scenario in scenarios:
        if len(hashes[scenario]) > 1:
            print(f"\n{scenario}: base and head do not give the same layout")
    print(
        f"\nAll rows come from the same {args.links} programs a side, so rows that "
        "move the same way are not separate evidence. A change smaller than its "
        "2 SE % does not show. The interval shrinks with the square root of "
        "--links: 4 times the orders take 4 times as long and halve it."
    )
    print(f"\n{significant} significant changes")
    return 1 if args.self_check and significant else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    sub = parser.add_subparsers(dest="mode", required=True)

    scenarios = sub.add_parser("scenarios")
    scenarios.add_argument("--bench", required=True, type=os.path.abspath)
    scenarios.add_argument("--valgrind", default="valgrind")
    scenarios.add_argument("--repeat", type=int, default=1)
    scenarios.add_argument(
        "--allow-unknown",
        action="store_true",
        help="record the scenarios that an older benchmark does not know",
    )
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

    cycles = sub.add_parser("cycles")
    cycles.add_argument("--base", required=True)
    other = cycles.add_mutually_exclusive_group(required=True)
    other.add_argument("--head")
    other.add_argument(
        "--self-check",
        action="store_true",
        help="compare the base with itself and fail on a significant change",
    )
    cycles.add_argument("--linker", default="ld.lld")
    cycles.add_argument("--links", type=int, default=8)
    cycles.add_argument("--rounds", type=int, default=4)
    cycles.add_argument("--cpu", type=int)
    cycles.add_argument("--scenario", action="append")
    cycles.set_defaults(run=cycles_mode)

    args = parser.parse_args()
    if args.run is cycles_mode and (args.links < 2 or args.rounds < 1):
        parser.error("cycles needs at least 2 links and 1 round")
    if getattr(args, "repeat", 1) < 1:
        parser.error("--repeat must be at least 1")
    if args.run is compare_mode and args.margin_percent < 0:
        parser.error("--margin-percent must not be negative")
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
