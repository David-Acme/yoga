#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Compares this engine with the Rust layout library Taffy.

Both read the same trees (src/tree.rs says the format): taffy-compare lays them
out with Taffy, yoga-trees with Yoga. The benchmark reference page
(nacar/docs/reference/benchmark.md) says what each figure is and how far to
trust it.

Usage:
  compare.py accuracy --out <dir> [--head REV] [--set NAME=TREES,ANSWERS[,root]]...
  compare.py fixtures --out <dir> --taffy-source <checkout of Taffy 0.17.0>
  compare.py gentest --out <dir> --chrome <headless Chrome>
  compare.py speed --out <dir> --taffy-source <checkout> [--also NAME=REV]...
      [--repetitions N] [--only TEXT]

Needs git, g++, ar and a Rust toolchain (cargo); gentest needs Node with
Playwright as well.
"""

import argparse
import collections
import lzma
import os
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

HERE = Path(__file__).resolve().parent
BENCH = HERE.parent
ROOT = BENCH.parents[1]
sys.path.insert(0, str(BENCH))
import against_upstream  # noqa: E402
sys.path.insert(0, str(HERE))
import fixtures  # noqa: E402
import speed_trees  # noqa: E402

TOLERANCE = 0.1
# The sets of ChromeTrees.cpp, by number, with their answers in chrome/
REPOSITORY_SETS = ["flex", "percent", "baseline", "features", "content"]
# What Taffy has no way to say, and the builder resolves for it
TAFFY_LACKS = ("order:", "display:contents")


def run(command: Sequence[str], **options) -> subprocess.CompletedProcess:
    return subprocess.run(command, check=True, text=True, **options)


class Engines:
    """The programs: Taffy's, and Yoga's readers at each configuration."""

    def __init__(self, args, out: Path):
        self.out = out
        self.taffy = args.taffy or self.build_taffy()
        commit = against_upstream.commit_of(args.head)
        self.commit = commit
        engine = against_upstream.Engine(commit, out / "yoga", args.cxx, args.jobs)
        self.yoga = self.build_yoga(engine)

    def build_taffy(self) -> str:
        cargo = shutil.which("cargo")
        if cargo is None:
            sys.exit("cargo is not on PATH; give --taffy instead")
        target = self.out / "taffy-target"
        run(
            [cargo, "build", "--release", "--locked", "--quiet",
             "--manifest-path", str(HERE / "Cargo.toml")],
            env={**os.environ, "CARGO_TARGET_DIR": str(target)},
        )
        return str(target / "release" / "taffy-compare")

    def build_yoga(self, engine, name: str = "") -> str:
        binary = self.out / f"yoga-trees{'-' if name else ''}{name}"
        run([
            engine.cxx, *against_upstream.FLAGS, f"-I{engine.source}",
            f"-I{HERE}", str(HERE / "yoga.cpp"), str(engine.library),
            "-Wl,--gc-sections", "-o", str(binary),
        ])
        return str(binary)

    def boxes(self, command: Sequence[str], trees: Path, out: Path) -> Dict[str, list]:
        with open(out, "w") as output:
            run([*command, str(trees)], stdout=output)
        return read_boxes(out)


def read_boxes(path: Path) -> Dict[str, list]:
    opener = lzma.open if path.suffix == ".xz" else open
    with opener(path, "rt") as lines:
        return {fields[0]: fields[1:] for fields in map(str.split, lines) if fields}


def matches(answer: list, found: Optional[list]) -> bool:
    if found is None or len(answer) != len(found):
        return False
    if found and found[0].startswith("!"):
        return False
    return all(
        a == "_" or abs(float(a) - float(f)) <= TOLERANCE
        for a, f in zip(answer, found)
    )


class Set:
    def __init__(self, name: str, trees: Path, answers: Path, from_root: bool):
        self.name = name
        self.trees = trees
        self.answers = answers
        self.from_root = from_root


def repository_sets(engines: Engines) -> List[Set]:
    """The trees of ChromeTrees.cpp, written again by this engine's build."""
    program = engines.out / "chrome-trees"
    engine_dir = engines.out / "yoga"
    run([
        "g++", *against_upstream.FLAGS, f"-I{engine_dir / 'src'}",
        str(BENCH / "ChromeTrees.cpp"), str(engine_dir / "libyogacore.a"),
        "-o", str(program),
    ])
    sets = []
    for number, name in enumerate(REPOSITORY_SETS):
        answers = BENCH / "chrome" / f"{name}-159.txt.xz"
        count = len(read_boxes(answers))
        printed = run(
            [str(program), str(number), "0", str(count), "html"],
            capture_output=True,
        ).stdout.splitlines()
        trees = engines.out / f"{name}.tsv"
        trees.write_text("".join(
            "{}\tmax\tmax\t{}\n".format(*line.split("\t", 1)) for line in printed
        ))
        sets.append(Set(name, trees, answers, False))
    return sets


def parse_set(text: str) -> Set:
    name, _, rest = text.partition("=")
    trees, answers, *flags = rest.split(",")
    return Set(name, Path(trees), Path(answers), "root" in flags)


def lacking(trees: Path) -> set:
    """The ids of the trees that use something Taffy does not have."""
    ids = set()
    opener = lzma.open if trees.suffix == ".xz" else open
    with opener(trees, "rt") as lines:
        for line in lines:
            if not any(word in line for word in TAFFY_LACKS):
                continue
            if line.startswith("{"):
                ids.add(line.split('"seed":')[1].split(",")[0].strip().strip('"'))
            else:
                ids.add(line.split("\t", 1)[0])
    return ids


COLUMNS = ["ours, errata 0", "ours, default", "Taffy"]


def winner(ours: int, taffy: int) -> str:
    if ours == taffy:
        return "tie"
    return f"ours by {ours - taffy:,}" if ours > taffy else f"**Taffy by {taffy - ours:,}**"


def accuracy(args, out: Path) -> str:
    engines = Engines(args, out)
    sets = [] if args.no_repository_sets else repository_sets(engines)
    return score(engines, sets + [parse_set(s) for s in args.set], out)


def taffy_fixtures(args, out: Path) -> str:
    if args.taffy_source is None:
        sys.exit("fixtures needs --taffy-source")
    engines = Engines(args, out)
    groups = fixtures.write(args.taffy_source, out)
    return score(engines, [Set(*group, False) for group in groups], out)


def yoga_fixtures(args, out: Path) -> str:
    if args.chrome is None:
        sys.exit("gentest needs --chrome")
    trees = out / "gentest.tsv"
    answers = out / "gentest.answers"
    run(
        ["node", str(HERE / "gentest_trees.js"), str(ROOT / "gentest"),
         str(trees), str(answers)],
        env={**os.environ, "CHROME": str(args.chrome)},
    )
    engines = Engines(args, out)
    return score(engines, [Set("Yoga's fixtures", trees, answers, False)], out)


def score(engines: Engines, sets: List[Set], out: Path) -> str:
    lines = [
        f"Trees that match Chrome within {TOLERANCE}. Ours is {engines.commit[:8]}; "
        "a new `YGConfig` starts with the default errata.",
        "",
        "| set | trees | ours, errata 0 | ours, default | Taffy | errata 0 | default "
        "| only Taffy right | only ours right |",
        "| --- | ---: | ---: | ---: | ---: | --- | --- | ---: | ---: |",
    ]
    fair = [
        "",
        "Only the trees both engines express natively: without `order` and "
        "`display: contents`, which Taffy lacks and the builder resolves, and "
        "without what ours lacks.",
        "",
        "| set | trees | ours, errata 0 | ours, default | Taffy | errata 0 | default |",
        "| --- | ---: | ---: | ---: | ---: | --- | --- |",
    ]
    totals: Dict[str, collections.Counter] = {"all": collections.Counter(),
                                              "fair": collections.Counter()}
    missing = {"ours": collections.Counter(), "Taffy": collections.Counter()}
    for s in sets:
        answers = read_boxes(s.answers)
        flags = ["--from-root"] if s.from_root else []
        found = [
            engines.boxes([engines.yoga, "boxes", "0", *flags], s.trees, out / f"{s.name}.yoga0"),
            engines.boxes([engines.yoga, "boxes", "-1", *flags], s.trees, out / f"{s.name}.yogadef"),
            engines.boxes([engines.taffy, "boxes", *flags], s.trees, out / f"{s.name}.taffy"),
        ]
        if len(answers) != len(found[0]):
            sys.exit(f"{s.name}: {len(answers)} answers and {len(found[0])} trees")
        right = [{k for k, a in answers.items() if matches(a, f.get(k))} for f in found]
        for who, f in (("ours", found[0]), ("Taffy", found[2])):
            for boxes in f.values():
                if boxes and boxes[0].startswith("!"):
                    missing[who][boxes[0][1:]] += 1
        unsupported = {
            k for f in found for k, b in f.items() if b and b[0].startswith("!")
        }
        both = set(answers) - lacking(s.trees) - unsupported
        for kind, ids in (("all", set(answers)), ("fair", both)):
            counts = [len(r & ids) for r in right]
            row = dict(zip(COLUMNS, counts))
            row.update(
                trees=len(ids),
                only_taffy=len(right[2] - right[0]),
                only_ours=len(right[0] - right[2]),
            )
            totals[kind].update(row)
            add_row(lines if kind == "all" else fair, s.name, row, kind == "all")
        (out / f"{s.name}.gap").write_text(
            "".join(f"{k}\n" for k in sorted(right[2] - right[0]))
        )
    add_row(lines, "all", totals["all"], True)
    add_row(fair, "all", totals["fair"], False)
    report = lines + fair + [""]
    for who, counts in missing.items():
        if counts:
            report.append(
                f"Trees {who} cannot express: "
                + ", ".join(f"`{k}` {v:,}" for k, v in counts.most_common())
            )
    return "\n".join(report) + "\n"


class Program:
    """One engine at one configuration, ready to time trees."""

    def __init__(self, name: str, command: List[str]):
        self.name = name
        self.command = command

    def ask(self, operation: str, repetitions: int, tree: Path) -> List[str]:
        try:
            done = subprocess.run(
                [self.command[0], "speed", *self.command[1:], operation,
                 str(repetitions), str(tree)],
                capture_output=True, text=True, timeout=60,
            )
        except subprocess.TimeoutExpired:
            return ["!timeout"]
        if done.returncode != 0:
            return ["!failed_" + str(done.returncode)]
        fields = done.stdout.split()
        return fields[1:] if repetitions == 0 else fields


def speed_programs(args, engines: Engines, out: Path) -> List[Program]:
    """Ours and the engines of `--also`, each at errata 0 and as a new
    configuration (the original's is errata 0), then Taffy's two ways."""

    def both(name: str, binary: str) -> List[Program]:
        return [
            Program(f"{name}, errata 0", [binary, "0"]),
            Program(f"{name}, default", [binary, "-1"]),
        ]

    programs = both("ours", engines.yoga)
    for extra in args.also:
        name, _, revision = extra.partition("=")
        commit = against_upstream.commit_of(revision)
        engine = against_upstream.Engine(
            commit, out / f"yoga-{name}", args.cxx, args.jobs
        )
        binary = engines.build_yoga(engine, name)
        if commit == against_upstream.UPSTREAM:
            programs.insert(0, Program(name, [binary, "-1"]))
        else:
            programs += both(name, binary)
    return programs + [
        Program("Taffy, low level", [engines.taffy, "low"]),
        Program("Taffy, TaffyTree", [engines.taffy, "tree"]),
    ]


def speed(args, out: Path) -> str:
    engines = Engines(args, out)
    programs = speed_programs(args, engines, out)
    names = [p.name for p in programs]
    yoga, taffy = names[:-2], names[-2:]
    heading = "| tree | operation | " + " | ".join(names) + " |"
    rule = "| --- | --- |" + " ---: |" * len(names)
    tables = {
        key: [f"{title}:", "", heading, rule]
        for key, title in (
            ("instructions", "Instructions, user mode"),
            ("cycles", "Cycles, on a shared machine: less to be trusted"),
            ("allocations", "Allocations"),
        )
    }
    tally = {n: collections.Counter() for n in yoga}
    trees = out / "speed-trees"
    trees.mkdir(exist_ok=True)
    for tree in speed_trees.all_trees(args.taffy_source):
        path = trees / f"{tree.name}.tsv"
        path.write_text(tree.line())
        for operation in tree.operations:
            row = f"{tree.name} {operation}"
            if args.only not in row:
                continue
            boxes = {p.name: p.ask(operation, 0, path) for p in programs}
            # The boxes of TaffyTree are what every other column is held to
            same = {n: matches(boxes[names[-1]], boxes[n]) for n in names}
            counts = {
                p.name: dict(
                    field.split("=") for field in
                    p.ask(operation, args.repetitions, path) if "=" in field
                )
                for p in programs
            }
            for key, table in tables.items():
                values = {n: int(counts[n][key]) if key in counts[n] else None
                          for n in names}
                floor = min(
                    (values[n] for n in taffy if values[n] is not None and same[n]),
                    default=None,
                )
                cells = [tree.name, operation]
                for n in names:
                    value = values[n]
                    if value is None:
                        cells.append("no end" if boxes[n] == ["!timeout"] else "-")
                        continue
                    cell = f"{value:,}"
                    if not same[n]:
                        cell += " (other boxes)"
                    elif n in tally and floor:
                        cell += f" (×{value / floor:.2f})"
                        if value > floor:
                            cell = f"**{cell}**"
                    cells.append(cell)
                    if key == "instructions" and n in tally and floor and same[n]:
                        tally[n]["won" if value <= floor else "lost"] += 1
                table.append("| " + " | ".join(cells) + " |")
            differ = [n for n in names if not same[n]]
            print(row, "differ: " + ", ".join(differ) if differ else "",
                  file=sys.stderr, flush=True)
    lines = [
        f"One operation on one tree. Ours is {engines.commit[:8]}; Yoga at -O2, "
        "Taffy 0.17.0 at opt-level 3, one codegen unit, fat LTO. Rounding is on, "
        "as both ship it; the boxes are compared without it. In brackets: the "
        "count over that of the better of Taffy's two ways; above 1, in bold, "
        "Taffy does less.",
        "",
    ]
    for n, count in tally.items():
        lines.append(
            f"- {n}: no more instructions than Taffy in {count['won']} of the "
            f"{count['won'] + count['lost']} rows with equal boxes."
        )
    for table in tables.values():
        lines += ["", *table]
    return "\n".join(lines) + "\n"


def add_row(lines: list, name: str, row, with_only: bool) -> None:
    cells = [name, f"{row['trees']:,}"]
    cells += [f"{row[c]:,}" for c in COLUMNS]
    cells += [winner(row[c], row["Taffy"]) for c in COLUMNS[:2]]
    if with_only:
        cells += [f"{row['only_taffy']:,}", f"{row['only_ours']:,}"]
    lines.append("| " + " | ".join(cells) + " |")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("section", choices=["accuracy", "fixtures", "gentest", "speed"])
    parser.add_argument("--taffy-source", type=Path)
    parser.add_argument("--chrome", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--head", default="HEAD", help="our engine (%(default)s)")
    parser.add_argument("--taffy", help="a taffy-compare already built")
    parser.add_argument("--cxx", default="g++")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--set", action="append", default=[],
                        help="NAME=TREES,ANSWERS[,root]: more trees")
    parser.add_argument("--no-repository-sets", action="store_true")
    parser.add_argument("--also", action="append", default=[],
                        help="NAME=REV: speed: another build of Yoga")
    parser.add_argument("--repetitions", type=int, default=15)
    parser.add_argument("--only", default="", help="speed: rows with this text")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    sections = {"accuracy": accuracy, "fixtures": taffy_fixtures,
                "gentest": yoga_fixtures, "speed": speed}
    report = sections[args.section](args, out)
    (out / f"{args.section}.md").write_text(report)
    print(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
