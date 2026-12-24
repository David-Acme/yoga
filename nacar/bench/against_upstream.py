#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Compares this fork with the Yoga it started from and writes one report.

Both engines are built from their commits with the same compiler and flags,
against the harness sources of this directory. The benchmark reference page
(nacar/docs/reference/benchmark.md) says what each figure is and how far to
trust it.

Usage:
  against_upstream.py --out <dir> [--head REV] [--upstream REV]
      [--sections speed,cycles,visits,memory,size,chrome,histories] [--jobs N]

Each section keeps its figures in <out>/<section>.json, and every run writes
<out>/report.md from all of them, so sections can run one at a time. A section
without figures says so in the report. Only `cycles` needs a quiet machine:
it pins one CPU and interleaves both engines, and marks a row whose spread is
too large. It needs lld, and Linux perf events for user mode.

Needs git, g++, ar, size and valgrind.
"""

import argparse
import concurrent.futures
import json
import lzma
import math
import os
import platform
import random
import shutil
import statistics
import subprocess
import sys
import tarfile
import tempfile
import time
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Sequence, Tuple

BENCH = Path(__file__).resolve().parent
ROOT = BENCH.parents[1]
sys.path.insert(0, str(BENCH))
import check_size  # noqa: E402
import run_scenarios  # noqa: E402

UPSTREAM = "b38f93241eed496eeceeec049f4f9da6c4b86a86"
UPSTREAM_URL = "https://github.com/react/yoga.git"
# Those of the library's own Release build, the same for both engines
FLAGS = [
    "-std=c++20", "-O2", "-DNDEBUG", "-fPIC", "-fvisibility=hidden",
    "-fno-omit-frame-pointer", "-fexceptions", "-frtti", "-ffunction-sections",
    "-fdata-sections", "-fno-fast-math", "-ffp-contract=off",
]
ENGINES = ["upstream", "fork"]
SECTIONS = ["speed", "cycles", "visits", "memory", "size", "chrome", "histories"]
# The median mobile page has 594 elements (Web Almanac 2024, Markup)
SCREEN_NODES = 600
SCREEN_SHAPES = [
    "list", "flat", "nested", "text", "grid-flat", "grid-nested", "grid-text"
]
SCREEN_OPERATIONS = [
    "full", "leaf-size", "leaf-style", "root-resize", "clone-leaf"
]
# The sets of ChromeTrees.cpp, by number. Each has its answers in chrome/
CHROME_SETS = ["flex", "percent", "baseline", "features", "content", "alignment"]
# What each tree of these two sets adds to a plain one, by its seed modulo 16
FEATURE_SETS = ["features", "content"]
FEATURES = [
    "nothing", "wrapping lines", "gaps", "auto margins", "borders",
    "right to left", "absolute items", "order", "minimums and maximums",
    "aspect ratio", "percentage sizes", "relative offsets", "margins",
    "content-box", "wrapping lines and gaps", "wrapping lines and margins",
]
ERRATA = {"none": 0, "default": -1}
# The shapes of Visits.cpp, by number
VISIT_SHAPES = [
    "baseline rows",
    "wrapping baseline rows",
    "columns and baseline rows in turn",
    "baseline grids",
    "stretching rows under a baseline root",
    "baseline rows, wrapping ones and columns in turn",
    "stretching wrapping rows under a baseline root",
    "baseline rows with a percentage minimum height",
]
VISIT_DEPTHS = [4, 8, 12, 16, 24, 32, 48]
VISIT_LAYOUTS = ["new tree", "deepest text changed", "new width"]
# A shape stops after the first depth past this: the counts grow without end
VISIT_LIMIT = 60000
VISIT_TIMEOUT = 600
HISTORY_CHUNK = 2000
# Above this, in percent of the ratio, a row's 95 % interval is too wide to
# trust it
NOISE_LIMIT = 2.0
# Student's t, 97.5 %, by degrees of freedom from 1
T_975 = [
    12.706, 4.303, 3.182, 2.776, 2.571, 2.447, 2.365, 2.306, 2.262, 2.228,
    2.201, 2.179, 2.160, 2.145, 2.131, 2.120, 2.110, 2.101, 2.093, 2.086,
    2.080, 2.074, 2.069, 2.064, 2.060, 2.056, 2.052, 2.048, 2.045, 2.042,
]

Row = Tuple[str, int, str]


def screen_rows() -> List[Row]:
    return [
        (shape, SCREEN_NODES, operation)
        for shape in SCREEN_SHAPES
        for operation in SCREEN_OPERATIONS
    ]


def all_rows() -> List[Row]:
    rows = screen_rows()
    return rows + [row for row in run_scenarios.MATRIX if row not in rows]


def name_of(row: Row) -> str:
    return f"{row[0]}-{row[1]}-{row[2]}"


def git(*args: str) -> str:
    return subprocess.run(
        ["git", "-C", str(ROOT), *args], capture_output=True, text=True, check=True
    ).stdout.strip()


def commit_of(revision: str) -> str:
    """The commit, fetched from upstream if this clone lacks it."""
    have = subprocess.run(
        ["git", "-C", str(ROOT), "cat-file", "-e", f"{revision}^{{commit}}"],
        capture_output=True,
    )
    if have.returncode != 0:
        git("fetch", "--no-tags", UPSTREAM_URL, revision)
    return git("rev-parse", f"{revision}^{{commit}}")


def parallel(jobs: int, function, items: Iterable) -> list:
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        return list(pool.map(function, items))


class Engine:
    """The library of one commit and the harness programs built against it."""

    def __init__(self, commit: str, directory: Path, cxx: str, jobs: int):
        self.commit = commit
        self.directory = directory
        self.cxx = cxx
        self.jobs = jobs
        self.source = directory / "src"
        self.library = directory / "libyogacore.a"
        marker = directory / "commit"
        built = f"{commit} {cxx} {' '.join(FLAGS)}"
        if not (marker.is_file() and marker.read_text() == built):
            if directory.exists():
                shutil.rmtree(directory)
            self._build_library()
            marker.write_text(built)

    def _build_library(self) -> None:
        self.source.mkdir(parents=True)
        archive = self.directory / "src.tar"
        git("archive", f"--output={archive}", self.commit, "yoga")
        with tarfile.open(archive) as tar:
            tar.extractall(self.source, filter="data")
        sources = sorted((self.source / "yoga").rglob("*.cpp"))
        objects = []
        commands = []
        for index, source in enumerate(sources):
            out = self.directory / f"{index}-{source.stem}.o"
            objects.append(str(out))
            commands.append(
                [self.cxx, *FLAGS, f"-I{self.source}", "-c", str(source), "-o", str(out)]
            )
        parallel(self.jobs, lambda c: subprocess.run(c, check=True), commands)
        subprocess.run(["ar", "rcs", str(self.library), *objects], check=True)

    def program(self, source: str) -> str:
        """A harness source of this directory linked against the library."""
        out = self.directory / Path(source).stem
        subprocess.run(
            [
                self.cxx, *FLAGS, f"-I{self.source}", str(BENCH / source),
                str(self.library), "-Wl,--gc-sections", "-o", str(out),
            ],
            check=True,
        )
        return str(out)


def speed(engines: Dict[str, Engine], args, work: Path) -> dict:
    programs = {name: e.program("Scenarios.cpp") for name, e in engines.items()}
    jobs = [(engine, row) for row in all_rows() for engine in ENGINES]

    def count(job):
        engine, row = job
        out = work / f"{engine}-{name_of(row)}.cachegrind"
        try:
            record = run_scenarios.run_cachegrind(
                args.valgrind, programs[engine], row[0], row[1], row[2], out
            )
        except (subprocess.CalledProcessError, RuntimeError) as error:
            return {"error": str(error)[-200:]}
        return record or {"error": "the harness does not know the scenario"}

    records = parallel(args.jobs, count, jobs)
    rows: Dict[str, dict] = {}
    for (engine, row), record in zip(jobs, records):
        rows.setdefault(name_of(row), {})[engine] = record
    return {"rows": rows}


def quiet_cpu() -> int:
    """The CPU whose physical core was least busy over one second."""

    def times():
        cpus = {}
        for line in Path("/proc/stat").read_text().splitlines():
            if line.startswith("cpu") and line[3] != " ":
                fields = line.split()
                values = [int(v) for v in fields[1:9]]
                busy = sum(values) - values[3] - values[4]
                cpus[int(fields[0][3:])] = busy
        return cpus

    before = times()
    time.sleep(1)
    after = times()
    used = {cpu: after[cpu] - before[cpu] for cpu in after}

    def core(cpu):
        topology = Path(f"/sys/devices/system/cpu/cpu{cpu}/topology")
        return (topology / "core_id").read_text()

    allowed = os.sched_getaffinity(0)
    return min(allowed, key=lambda c: sum(u for s, u in used.items() if core(s) == core(c)))


def cycles(engines: Dict[str, Engine], args, work: Path) -> dict:
    lld = run_scenarios.find_lld(args.linker)
    rows = screen_rows()
    valgrind_include = "/usr/include"
    lld_dir = work / "ld"
    lld_dir.mkdir()
    (lld_dir / "ld.lld").symlink_to(lld)
    programs = {}
    for name, engine in engines.items():
        build = run_scenarios.Build(
            source=str(engine.source),
            library=str(engine.library),
            compiler=engine.cxx,
            flags=FLAGS,
            linker_flags=[],
            valgrind_include=valgrind_include,
        )
        programs[name] = run_scenarios.link_orders(
            build, "", lld_dir, work / name, args.links
        )

    cpu = quiet_cpu() if args.cpu is None else args.cpu
    previous = os.sched_getaffinity(0)
    os.sched_setaffinity(0, {cpu})
    # Without address randomisation, where setarch is allowed to turn it off
    prefix = ["setarch", platform.machine(), "-R"]
    if subprocess.run([*prefix, "true"], capture_output=True).returncode != 0:
        prefix = []
    measured: Dict[str, dict] = {
        name_of(row): {e: {"cycles": [[] for _ in range(args.links)], "hashes": []} for e in ENGINES}
        for row in rows
    }
    order = random.Random(1)
    load = [os.getloadavg()[0]]
    started = time.time()
    try:
        slot = work / "run"
        for round_index in range(args.rounds):
            for link in range(args.links):
                for row in order.sample(rows, len(rows)):
                    record = measured[name_of(row)]
                    for engine in order.sample(ENGINES, 2):
                        if "error" in record[engine]:
                            continue
                        run_scenarios.fresh_copy(Path(programs[engine][link]), slot)
                        result = subprocess.run(
                            [*prefix, str(slot), row[0], str(row[1]), row[2]],
                            capture_output=True,
                            text=True,
                        )
                        if result.returncode != 0:
                            record[engine] = {"error": result.stderr.strip()[-200:] or f"exit {result.returncode}"}
                            continue
                        counts, layout_hash = run_scenarios.parse_counters(result.stdout)
                        record[engine]["cycles"][link].append(counts["cycles"])
                        if layout_hash not in record[engine]["hashes"]:
                            record[engine]["hashes"].append(layout_hash)
            load.append(os.getloadavg()[0])
    finally:
        os.sched_setaffinity(0, previous)
    return {
        "rows": measured,
        "cpu": cpu,
        "links": args.links,
        "rounds": args.rounds,
        "aslr_off": bool(prefix),
        "load": load,
        "seconds": round(time.time() - started),
    }


def memory(engines: Dict[str, Engine], args, work: Path) -> dict:
    result = {}
    for name, engine in engines.items():
        output = subprocess.run(
            [engine.program("Memory.cpp")], capture_output=True, text=True, check=True
        ).stdout.splitlines()
        sizes = dict(field.split("=") for field in output[0].split()[1:])
        trees = {}
        for line in output[1:]:
            _, shape, nodes, *fields = line.split()
            trees[f"{shape}-{nodes}"] = {
                k: int(v) for k, v in (field.split("=") for field in fields)
            }
        result[name] = {"sizes": {k: int(v) for k, v in sizes.items()}, "trees": trees}
    return result


def version_of(compiler: str) -> str:
    return subprocess.run(
        [compiler, "--version"], capture_output=True, text=True, check=True
    ).stdout.splitlines()[0].split(" (http")[0]


def size(engines: Dict[str, Engine], args, work: Path) -> dict:
    result = {}
    for compiler in [args.cxx, *args.also_cxx]:
        sizes = {}
        for name, engine in engines.items():
            built = engine
            if compiler != args.cxx:
                built = Engine(
                    engine.commit, work / f"{name}-{Path(compiler).name}", compiler, args.jobs
                )
            sizes[name] = check_size.linked_code(str(built.library))
        result[version_of(compiler)] = sizes
    return result


def answers_of(text: str) -> Dict[str, List[float]]:
    rows = {}
    for line in text.splitlines():
        seed, *values = line.split()
        rows[seed] = [float(v) for v in values]
    return rows


def mismatches(chrome: Dict[str, List[float]], engine: Dict[str, List[float]]) -> List[int]:
    """The seeds where a value is more than 0.1 apart, or missing."""
    return sorted(
        int(seed)
        for seed, expected in chrome.items()
        if len(expected) != len(engine.get(seed, []))
        or any(not abs(a - b) <= 0.1 for a, b in zip(expected, engine[seed]))
    )


def chrome(engines: Dict[str, Engine], args, work: Path) -> dict:
    programs = {name: e.program("ChromeTrees.cpp") for name, e in engines.items()}
    result = {}
    for number, set_name in enumerate(CHROME_SETS):
        with lzma.open(BENCH / "chrome" / f"{set_name}-159.txt.xz", "rt") as f:
            expected = answers_of(f.read())
        jobs = [(mode, engine) for mode in ERRATA for engine in ENGINES]

        def differ(job):
            mode, engine = job
            output = subprocess.run(
                [programs[engine], str(number), str(ERRATA[mode]), str(len(expected))],
                capture_output=True,
                text=True,
            )
            # A crash leaves the trees it did not reach unmatched
            return mismatches(expected, answers_of(output.stdout))

        found = parallel(args.jobs, differ, jobs)
        result[set_name] = {"trees": len(expected)}
        for (mode, engine), seeds in zip(jobs, found):
            result[set_name].setdefault(mode, {})[engine] = seeds
    return result


def run_histories(program: str, first: int, count: int, errata: int, grid: int) -> dict:
    found = {"differ": [], "non_finite": [], "throws": [], "crashed": []}
    seed = first
    end = first + count
    while seed < end:
        result = subprocess.run(
            [program, str(seed), str(end - seed), str(errata), str(grid)],
            capture_output=True,
            text=True,
        )
        for line in result.stdout.splitlines():
            number, step, non_finite, throws = (int(v) for v in line.split())
            if step >= 0:
                found["differ"].append(number)
            if non_finite:
                found["non_finite"].append(number)
            if throws:
                found["throws"].append(number)
            seed = number + 1
        if result.returncode != 0:
            found["crashed"].append(seed)
            seed += 1
    return found


def histories(engines: Dict[str, Engine], args, work: Path) -> dict:
    programs = {name: e.program("Histories.cpp") for name, e in engines.items()}
    result = {"seeds": args.seeds}
    for grid in (0, 1):
        for mode, errata in ERRATA.items():
            for engine in ENGINES:
                chunks = [
                    (first, min(HISTORY_CHUNK, args.seeds - first))
                    for first in range(0, args.seeds, HISTORY_CHUNK)
                ]
                parts = parallel(
                    args.jobs,
                    lambda c: run_histories(programs[engine], c[0], c[1], errata, grid),
                    chunks,
                )
                merged = {
                    key: sorted(s for part in parts for s in part[key])
                    for key in ("differ", "non_finite", "throws", "crashed")
                }
                kind = "grid" if grid else "flex"
                result.setdefault(kind, {}).setdefault(mode, {})[engine] = merged
    return result


def visit_depths(program: str, errata: int, shape: int) -> dict:
    cells: Dict[str, dict] = {}
    for depth in VISIT_DEPTHS:
        try:
            output = subprocess.run(
                [program, str(errata), str(shape), str(depth)],
                capture_output=True,
                text=True,
                check=True,
                timeout=VISIT_TIMEOUT,
            ).stdout.split()
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
            cells[str(depth)] = {"error": str(error)[-200:]}
            break
        counts = [int(v) for v in output[:3]]
        cells[str(depth)] = {"visits": counts, "hashes": output[3:]}
        if max(counts) > VISIT_LIMIT:
            break
    return cells


def visits(engines: Dict[str, Engine], args, work: Path) -> dict:
    programs = {name: e.program("Visits.cpp") for name, e in engines.items()}
    jobs = [
        (mode, shape, engine)
        for mode in ERRATA
        for shape in range(len(VISIT_SHAPES))
        for engine in ENGINES
    ]
    found = parallel(
        args.jobs,
        lambda j: visit_depths(programs[j[2]], ERRATA[j[0]], j[1]),
        jobs,
    )
    rows: Dict[str, dict] = {}
    for (mode, shape, engine), cells in zip(jobs, found):
        rows.setdefault(mode, {}).setdefault(str(shape), {})[engine] = cells
    return {"rows": rows}


def ratio_interval(upstream: Sequence[float], fork: Sequence[float]) -> Tuple[float, float, float]:
    """Upstream over fork, with the 95 % interval of Fieller for two means
    (Kalibera and Jones 2013, equation 5)."""
    mean_up = statistics.mean(upstream)
    mean_fork = statistics.mean(fork)
    ratio = mean_up / mean_fork
    degrees = min(len(upstream), len(fork)) - 1
    t = T_975[min(degrees, len(T_975)) - 1]
    half_up = t * math.sqrt(statistics.variance(upstream) / len(upstream))
    half_fork = t * math.sqrt(statistics.variance(fork) / len(fork))
    denominator = mean_fork**2 - half_fork**2
    product = mean_fork * mean_up
    under = product**2 - denominator * (mean_up**2 - half_up**2)
    if denominator <= 0 or under < 0:
        return ratio, 0.0, math.inf
    root = math.sqrt(under)
    return ratio, (product - root) / denominator, (product + root) / denominator


def geometric_mean(values: Sequence[float]) -> float:
    return math.exp(statistics.mean(math.log(v) for v in values))


def comparison(record: Optional[dict]) -> Tuple[Optional[str], Optional[dict], Optional[dict]]:
    """Why a row cannot be compared, or None, and the two records."""
    up = (record or {}).get("upstream")
    fork = (record or {}).get("fork")
    for who, side in (("upstream", up), ("the fork", fork)):
        if side is None:
            return f"not measured with {who}", up, fork
        if "error" in side:
            return f"{who} cannot run it: {side['error']}", up, fork
    return None, up, fork


def table(header: List[str], rows: List[List[str]], text_columns: int = 1) -> List[str]:
    marks = [":---" if i < text_columns else "---:" for i in range(len(header))]
    lines = ["| " + " | ".join(header) + " |", "| " + " | ".join(marks) + " |"]
    lines += ["| " + " | ".join(row) + " |" for row in rows]
    return lines


def times(value: float) -> str:
    return f"{value:.2f}x"


def less(ratio: float) -> str:
    """A ratio as the share that is saved."""
    return f"{(1 - 1 / ratio) * 100:.1f} % less"


def listed(seeds: Sequence[int], limit: int = 12) -> str:
    shown = ", ".join(str(s) for s in seeds[:limit])
    return shown + (f", and {len(seeds) - limit} more" if len(seeds) > limit else "")


def speed_report(results: dict, clock: float, worse: List[str], summary: List[str]) -> List[str]:
    instructions = results.get("speed", {}).get("rows")
    measured = results.get("cycles")
    lines = [f"## Speed of a screen of {SCREEN_NODES} nodes", ""]
    if instructions is None:
        lines.append("Instructions: not run (`--sections speed`).")
    if measured is None:
        lines += ["Cycles and time: not run (`--sections cycles`).", ""]
    if instructions is None and measured is None:
        return lines + [""]
    if measured:
        lines += [
            f"Cycles are of one CPU, user mode, {measured['links']} function orders "
            f"and {measured['rounds']} rounds, interleaved; load {min(measured['load']):.0f} "
            f"to {max(measured['load']):.0f}. Milliseconds are cycles at {clock:g} GHz. "
            "A busy machine takes more cycles for the same work, so read them against "
            "each other. "
            f"A row whose 95 % interval is wider than {NOISE_LIMIT:g} % is too noisy to "
            "trust on its own. It stays in the mean, because leaving noisy rows out "
            "keeps mostly the long ones.",
            "",
        ]
    body = []
    apart = []
    in_cycles: List[Tuple[List[float], List[float]]] = []
    noisy_rows = 0
    in_instructions: List[float] = []
    for row in screen_rows():
        name = name_of(row)
        cells = [row[0], row[2]]
        reason = None
        counts = (instructions or {}).get(name)
        if instructions is not None:
            reason, up, fork = comparison(counts)
            if reason is None and up["layout_hash"] != fork["layout_hash"]:
                reason = "the output differs, so it does different work"
            if up and fork and "error" not in up and "error" not in fork:
                fewer = up["instructions"] / fork["instructions"]
                cells += [f"{up['instructions']:,}", f"{fork['instructions']:,}", times(fewer)]
                if reason is None:
                    in_instructions.append(fewer)
                if fewer < 1:
                    worse.append(f"instructions, {name}: {up['instructions']:,} → {fork['instructions']:,}")
            else:
                cells += ["", "", ""]
        else:
            cells += ["", "", ""]
        record = measured["rows"].get(name) if measured else None
        note = ""
        cycle_cells = ["", "", "", "", ""]
        if measured:
            why, up, fork = comparison(record)
            if why is None and up["hashes"] != fork["hashes"]:
                why = "the output differs, so it does different work"
            reason = reason or why
            if up and fork and "error" not in up and "error" not in fork:
                ups = [statistics.median(r) for r in up["cycles"] if r]
                forks = [statistics.median(r) for r in fork["cycles"] if r]
                ratio, low, high = ratio_interval(ups, forks)
                half = (high - low) / 2 / ratio * 100
                noisy = not half <= NOISE_LIMIT
                cycle_cells = [
                    f"{statistics.mean(ups):,.0f}",
                    f"{statistics.mean(forks):,.0f}",
                    f"{times(ratio)} ({low:.2f} to {high:.2f})",
                    f"{statistics.mean(ups) / clock / 1e6:.3f}",
                    f"{statistics.mean(forks) / clock / 1e6:.3f}",
                ]
                if noisy:
                    needed = math.ceil(len(ups) * half**2) if math.isfinite(half) else None
                    note = "too noisy" + (f", about {needed} orders for 1 %" if needed else "")
                if reason is None:
                    in_cycles.append((ups, forks))
                    noisy_rows += noisy
                if high < 1:
                    worse.append(f"cycles, {name}: {times(ratio)} ({low:.2f} to {high:.2f})")
                elif ratio < 1:
                    worse.append(f"cycles, {name}: {times(ratio)}, but the interval reaches 1")
        if reason:
            apart.append(f"- `{name}`: {reason}.")
            note = "not in the mean"
        elif note:
            note = f"yes, {note}"
        body.append(cells + cycle_cells + [note or "yes"])
    lines += table(
        ["Tree", "Operation", "Instr. upstream", "Instr. fork", "Fewer",
         "Cycles upstream", "Cycles fork", "Times faster (95 %)", "ms upstream",
         "ms fork", "In the mean"],
        body,
        2,
    )
    lines.append("")
    if in_cycles:
        # One geometric mean of the rows for each function order, so that the
        # interval carries what the rows of one linked program share
        ups, forks = (
            [geometric_mean(order) for order in zip(*(row[side] for row in in_cycles))]
            for side in (0, 1)
        )
        ratio, low, high = ratio_interval(ups, forks)
        summary.append(
            f"- **Time:** {times(ratio)} faster (95 % {low:.2f} to {high:.2f}), which is "
            f"{less(ratio)} time: the geometric "
            f"mean of the cycles of {len(in_cycles)} of {len(screen_rows())} screen rows. "
            f"Rows too noisy on their own: {noisy_rows}."
        )
    elif measured:
        summary.append("- **Time:** no screen row can be compared.")
    if in_instructions:
        ratio = geometric_mean(in_instructions)
        summary.append(
            f"- **Instructions:** {times(ratio)} fewer ({less(ratio)}) over "
            f"{len(in_instructions)} of {len(screen_rows())} screen rows."
        )
    if apart:
        lines += ["Rows left out of the means:", ""] + apart + [""]
    return lines


def matrix_report(results: dict, worse: List[str], summary: List[str]) -> List[str]:
    rows = results.get("speed", {}).get("rows")
    lines = ["## Instructions of every benchmark scenario", ""]
    if rows is None:
        return lines + ["Not run (`--sections speed`).", ""]
    body = []
    ratios = []
    for row in run_scenarios.MATRIX:
        name = name_of(row)
        reason, up, fork = comparison(rows.get(name))
        if reason is None and up["layout_hash"] != fork["layout_hash"]:
            reason = "different output"
        if reason is None or reason == "different output":
            ratio = up["instructions"] / fork["instructions"]
            body.append([name, f"{up['instructions']:,}", f"{fork['instructions']:,}",
                         times(ratio), reason or "yes"])
            if reason is None:
                ratios.append(ratio)
            if ratio < 1 and row not in screen_rows():
                worse.append(f"instructions, {name}: {up['instructions']:,} → {fork['instructions']:,}")
        else:
            body.append([name, "", "", "", reason])
    lines += table(["Scenario", "Upstream", "Fork", "Fewer", "In the mean"], body)
    lines += ["", "A scenario or screen row where the fork allocates more, holds more bytes or "
              "asks for more measurements is under What got worse.", ""]
    for name, record in rows.items():
        _, up, fork = comparison(record)
        if not up or not fork or "error" in up or "error" in fork:
            continue
        for key, what in (
            ("build_allocations", "allocations of the build"),
            ("allocations", "allocations of the change"),
            ("bytes", "bytes allocated by the change"),
            ("measure_calls", "measure calls"),
        ):
            if fork[key] > up[key]:
                worse.append(f"{what}, {name}: {up[key]:,} → {fork[key]:,}")
    if ratios:
        ratio = geometric_mean(ratios)
        summary.append(
            f"- **All scenarios:** {times(ratio)} fewer instructions ({less(ratio)}), the "
            f"geometric mean of {len(ratios)} of {len(run_scenarios.MATRIX)}."
        )
    return lines


def visits_report(results: dict, worse: List[str], summary: List[str]) -> List[str]:
    lines = ["## Visits of nested trees", ""]
    rows = results.get("visits", {}).get("rows")
    if rows is None:
        return lines + ["Not run (`--sections visits`).", ""]
    lines += [
        "A visit is one node laid out or measured. Each level of a tree holds the "
        "next one, a leaf and a text leaf. A cell is upstream → fork. Each engine "
        f"leaves a shape after its first depth past {VISIT_LIMIT:,} visits: `stopped` "
        "marks the depths it did not run. † marks two layouts that differ, which is "
        "different work: such a cell is not counted as comparable.",
        "",
    ]
    changes: List[float] = []  # The fork over upstream, of comparable cells
    apart: List[str] = []
    for mode in ERRATA:
        body = []
        for shape, name in enumerate(VISIT_SHAPES):
            sides = rows.get(mode, {}).get(str(shape))
            found: List[List[str]] = [[] for _ in VISIT_LAYOUTS]
            more: List[List[str]] = [[] for _ in VISIT_LAYOUTS]
            unreached = []
            differ = []
            for side, who in (("upstream", "upstream"), ("fork", "the fork")):
                for cell in (sides or {}).get(side, {}).values():
                    if "error" in cell:
                        apart.append(f"- {name}, errata {mode}: {who} cannot run it: {cell['error']}")
            for depth in VISIT_DEPTHS:
                if sides is None:
                    for texts in found:
                        texts.append("not run")
                    continue
                up, fork = (sides.get(e, {}).get(str(depth)) for e in ENGINES)
                have = [c is not None and "visits" in c for c in (up, fork)]
                if have[0] and not have[1]:
                    unreached.append(depth)
                for layout in range(len(VISIT_LAYOUTS)):
                    values = [
                        f"{c['visits'][layout]:,}" if ok
                        else "fails" if c else "stopped"
                        for c, ok in zip((up, fork), have)
                    ]
                    other = all(have) and up["hashes"][layout] != fork["hashes"][layout]
                    found[layout].append(
                        f"{values[0]} → {values[1]}" + (" †" if other else "")
                    )
                    if not all(have):
                        continue
                    before, after = up["visits"][layout], fork["visits"][layout]
                    if not other:
                        changes.append(after / before)
                    elif depth not in differ:
                        differ.append(depth)
                    if after > before:
                        more[layout].append(
                            f"{depth} ({before:,} → {after:,}{', another layout' if other else ''})"
                        )
            if differ:
                apart.append(
                    f"- {name}, errata {mode}: another layout at depth "
                    f"{', '.join(map(str, differ))}."
                )
            for layout, what in enumerate(VISIT_LAYOUTS):
                body.append([name, what] + found[layout])
                where = f"visits, errata {mode}, {name}, {what}"
                if more[layout]:
                    worse.append(f"{where}: at depth {', '.join(more[layout])}")
                if unreached:
                    worse.append(
                        f"{where}: the fork did not reach depth "
                        f"{', '.join(map(str, unreached))}, which upstream did"
                    )
        lines += [f"Errata {mode}:", ""]
        lines += table(["Shape", "Layout"] + [f"Depth {d}" for d in VISIT_DEPTHS], body, 2)
        lines.append("")
    if changes:
        higher = [c for c in changes if c > 1]
        rise = f" (at most +{(max(higher) - 1) * 100:.1f} %)" if higher else ""
        summary.append(
            f"- **Visits of nested trees:** in {len(changes):,} comparable cells the fork "
            f"makes as many visits as upstream in {changes.count(1):,}, fewer in "
            f"{sum(c < 1 for c in changes):,} and more in {len(higher):,}{rise}."
        )
    if apart:
        lines += ["Not comparable:", ""] + apart + [""]
    return lines


def memory_report(results: dict, worse: List[str]) -> List[str]:
    lines = ["## Memory", ""]
    data = results.get("memory")
    if data is None:
        return lines + ["Not run (`--sections memory`).", ""]
    up, fork = data["upstream"], data["fork"]
    body = []
    for key in up["sizes"]:
        a, b = up["sizes"][key], fork["sizes"].get(key)
        body.append([f"sizeof `{key}`", f"{a}", f"{b}"])
        if b is not None and b > a:
            worse.append(f"memory, sizeof {key}: {a} → {b} bytes")
    lines += table(["Type, bytes", "Upstream", "Fork"], body) + [""]
    body = []
    for name, a in up["trees"].items():
        b = fork["trees"].get(name)
        if b is None:
            body.append([name, "", "", "", "not measured with the fork"])
            continue
        nodes = int(name.rsplit("-", 1)[1])
        cells = [name]
        for key in ("layout_bytes", "layout_allocations"):
            digits = 0 if key == "layout_bytes" else 2
            cells += [f"{a[key] / nodes:,.{digits}f}", f"{b[key] / nodes:,.{digits}f}"]
            for k in (key, key.replace("layout", "build")):
                if b[k] > a[k]:
                    worse.append(f"memory, {name} {k}: {a[k]:,} → {b[k]:,}")
        body.append(cells)
    lines += [
        "Heap in use after the first layout, per node, with the allocator's headers.",
        "",
    ]
    lines += table(
        ["Tree", "Bytes upstream", "Bytes fork", "Allocations upstream", "Allocations fork"], body
    )
    return lines + [""]


def size_report(results: dict, worse: List[str]) -> List[str]:
    lines = ["## Library size", ""]
    data = results.get("size")
    if data is None:
        return lines + ["Not run (`--sections size`).", ""]
    body = []
    for compiler, sizes in data.items():
        up, fork = sizes["upstream"], sizes["fork"]
        body.append([compiler, f"{up:,}", f"{fork:,}", f"{(fork / up - 1) * 100:+.1f} %"])
        if fork > up:
            worse.append(f"library size, {compiler}: {up:,} → {fork:,} bytes of code")
    lines += ["Bytes of code of the linked library, same flags.", ""]
    return lines + table(["Compiler", "Upstream", "Fork", "Change"], body) + [""]


def chrome_report(results: dict, worse: List[str], summary: List[str]) -> List[str]:
    lines = ["## Match with Chrome", ""]
    data = results.get("chrome")
    if data is None:
        return lines + ["Not run (`--sections chrome`).", ""]

    def matched(total: int, missed: int) -> str:
        return f"{total - missed:,} ({(total - missed) / total * 100:.1f} %)"

    body = []
    for set_name, sets in data.items():
        total = sets["trees"]
        for mode in ERRATA:
            up, fork = sets[mode]["upstream"], sets[mode]["fork"]
            body.append([set_name, mode] + [matched(total, len(s)) for s in (up, fork)])
            lost = sorted(set(fork) - set(up))
            if lost:
                worse.append(
                    f"Chrome, {set_name} trees, errata {mode}: matched upstream and not in "
                    f"the fork: {len(lost)} (seeds {listed(lost)})"
                )
            if mode == "none":
                summary.append(
                    f"- **Chrome, {set_name} trees:** {(total - len(fork)) / total * 100:.1f} % "
                    f"match, against {(total - len(up)) / total * 100:.1f} % upstream."
                )
    lines += ["Trees where every box is within 0.1 of Chrome 159.", ""]
    lines += table(["Trees", "Errata", "Upstream", "Fork"], body, 2) + [""]
    for set_name in FEATURE_SETS:
        if set_name not in data:
            continue
        total = data[set_name]["trees"]
        body = []
        for number, feature in enumerate(FEATURES):
            trees = len(range(number or len(FEATURES), total + 1, len(FEATURES)))
            missed = [
                sum(seed % len(FEATURES) == number for seed in data[set_name]["none"][engine])
                for engine in ENGINES
            ]
            body.append([feature] + [matched(trees, count) for count in missed])
        lines += [f"The {set_name} trees by what they add to a plain one, without errata.", ""]
        lines += table(["Feature", "Upstream", "Fork"], body) + [""]
    return lines


def history_report(results: dict, worse: List[str], summary: List[str]) -> List[str]:
    lines = ["## Histories and results that are not finite", ""]
    data = results.get("histories")
    if data is None:
        return lines + ["Not run (`--sections histories`).", ""]
    seeds = data["seeds"]
    body = []
    for kind in ("flex", "grid"):
        for mode in ERRATA:
            sides = data[kind][mode]
            up, fork = sides["upstream"], sides["fork"]
            body.append([kind, mode] + [
                f"{len(side[key]):,}"
                for key in ("differ", "non_finite", "throws", "crashed")
                for side in (up, fork)
            ])
            for key, what in (
                ("differ", "differ from a new tree"),
                ("non_finite", "give a result that is not finite"),
                ("throws", "throw"),
                ("crashed", "crash"),
            ):
                lost = sorted(set(fork[key]) - set(up[key]))
                if lost:
                    worse.append(
                        f"{kind} histories, errata {mode}: {len(lost)} that {what} in the fork and "
                        f"not upstream (seeds {listed(lost)})"
                    )
            if mode == "none":
                summary.append(
                    f"- **{kind.capitalize()} histories:** {len(fork['differ']) / seeds * 100:.1f} % "
                    f"end unlike a new tree, against {len(up['differ']) / seeds * 100:.1f} % upstream."
                )
    lines += [f"Of {seeds:,} random histories for each row.", ""]
    header = ["Trees", "Errata"] + [
        f"{what}, {side}"
        for what in ("Unlike a new tree", "Not finite", "Throws", "Crashes")
        for side in ("upstream", "fork")
    ]
    return lines + table(header, body, 2) + [""]


def render(results: dict, meta: List[str], clock: float) -> str:
    worse: List[str] = []
    summary: List[str] = []
    detail = speed_report(results, clock, worse, summary)
    detail += matrix_report(results, worse, summary)
    detail += visits_report(results, worse, summary)
    detail += memory_report(results, worse)
    detail += size_report(results, worse)
    detail += chrome_report(results, worse, summary)
    detail += history_report(results, worse, summary)
    lines = ["# The fork against upstream Yoga", ""] + meta + ["", "## In short", ""]
    lines += summary or ["No section has figures."]
    lines += ["", "## What got worse", ""]
    lines += [f"- {item}" for item in worse] or ["Nothing in the sections that ran."]
    return "\n".join(lines + [""] + detail)


def describe(args, commits: Dict[str, str]) -> List[str]:
    cpu = next(
        (
            line.split(":", 1)[1].strip()
            for line in Path("/proc/cpuinfo").read_text().splitlines()
            if line.startswith("model name")
        ),
        platform.machine(),
    )
    return [
        f"- Upstream `{commits['upstream'][:8]}`, fork `{commits['fork'][:8]}`, "
        f"written {time.strftime('%Y-%m-%d')}.",
        f"- {version_of(args.cxx)}; flags `{' '.join(FLAGS)}` for both.",
        f"- {cpu}, {platform.system()} {platform.release()}.",
    ]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--head", default="HEAD")
    parser.add_argument("--upstream", default=UPSTREAM)
    parser.add_argument("--sections", default=",".join(SECTIONS))
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    parser.add_argument("--cxx", default="g++")
    parser.add_argument("--also-cxx", action="append", help="for library size only")
    parser.add_argument("--valgrind", default="valgrind")
    parser.add_argument("--linker", default="ld.lld")
    parser.add_argument("--links", type=int, default=12)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--seeds", type=int, default=40000)
    parser.add_argument("--clock-ghz", type=float, default=2.0)
    args = parser.parse_args()
    wanted = args.sections.split(",")
    unknown = [s for s in wanted if s not in SECTIONS]
    if unknown:
        parser.error(f"no section {unknown}; there are {SECTIONS}")
    if args.links < 2 or args.jobs < 1 or args.seeds < 1:
        parser.error("cycles needs 2 links or more, and jobs and seeds 1 or more")
    if args.also_cxx is None:
        args.also_cxx = [c for c in ["clang++"] if shutil.which(c)]

    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    commits = {"upstream": commit_of(args.upstream), "fork": commit_of(args.head)}
    engines = {
        name: Engine(commits[name], args.out / "build" / name, args.cxx, args.jobs)
        for name in ENGINES
    }
    runners = {
        "speed": speed,
        "cycles": cycles,
        "visits": visits,
        "memory": memory,
        "size": size,
        "chrome": chrome,
        "histories": histories,
    }
    for section in SECTIONS:
        if section not in wanted:
            continue
        started = time.time()
        with tempfile.TemporaryDirectory(dir=args.out) as work:
            figures = runners[section](engines, args, Path(work))
        (args.out / f"{section}.json").write_text(
            json.dumps({"commits": commits, "figures": figures})
        )
        print(f"{section}: {time.time() - started:.0f} s", flush=True)

    results = {}
    for section in SECTIONS:
        path = args.out / f"{section}.json"
        if path.is_file():
            stored = json.loads(path.read_text())
            if stored["commits"] != commits:
                print(f"{path} is of other commits, so it is left out", file=sys.stderr)
                continue
            results[section] = stored["figures"]
    report = args.out / "report.md"
    report.write_text(render(results, describe(args, commits), args.clock_ghz))
    print(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
