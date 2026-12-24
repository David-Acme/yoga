# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Tests of run_scenarios.py. They need no counters and no valgrind."""

import argparse
import contextlib
import io
import json
import subprocess
import tempfile
import unittest
from pathlib import Path

import run_scenarios


class Change(unittest.TestCase):
    def test_reports_the_change_and_two_standard_errors(self) -> None:
        change = run_scenarios.change_of([99, 101, 100, 100], [110, 112, 111, 111])
        self.assertAlmostEqual(change.base, 100.0)
        self.assertAlmostEqual(change.head, 111.0)
        self.assertAlmostEqual(change.percent, 11.0)
        # Each side has a sample variance of 2/3 over 4 links.
        self.assertAlmostEqual(change.two_se, 2 * (2 / 3 / 4 * 2) ** 0.5)
        self.assertTrue(change.significant)

    def test_noise_inside_the_interval_is_not_significant(self) -> None:
        self.assertFalse(run_scenarios.change_of([90, 110], [95, 111]).significant)

    def test_a_change_below_the_resolution_is_not_significant(self) -> None:
        # Instruction counts barely vary, so their interval is almost empty.
        change = run_scenarios.change_of([10**7, 10**7], [10**7 + 1, 10**7 + 1])
        self.assertFalse(change.significant)

    def test_a_fall_is_significant_too(self) -> None:
        self.assertTrue(run_scenarios.change_of([100, 100], [90, 90]).significant)

    def test_counts_of_zero_have_no_percentage(self) -> None:
        self.assertIsNone(run_scenarios.change_of([0, 0], [1, 1]))


class Output(unittest.TestCase):
    def test_reads_the_counters_and_leaves_out_the_missing_ones(self) -> None:
        counts, layout_hash = run_scenarios.parse_counters(
            "cycles=120 instructions=300 branch-misses=missing l1d-misses=0 "
            "layout_hash=00ff\n"
        )
        self.assertEqual(
            counts,
            {"cycles": 120, "instructions": 300, "branch-misses": None, "l1d-misses": 0},
        )
        self.assertEqual(layout_hash, "00ff")

    def test_refuses_anything_else(self) -> None:
        with self.assertRaises(RuntimeError):
            run_scenarios.parse_counters("cycles=120\n")

    def test_a_counter_missing_in_one_run_is_missing(self) -> None:
        rows = run_scenarios.cycle_rows(
            "flat 200 full",
            [[{"cycles": 10, "l1d-misses": None}], [{"cycles": 10, "l1d-misses": 3}]],
            [[{"cycles": 10, "l1d-misses": 3}], [{"cycles": 10, "l1d-misses": 3}]],
        )
        self.assertIn("| flat 200 full | l1d-misses | missing | missing |", "\n".join(row for row, _ in rows))


class Scenarios(unittest.TestCase):
    """Runs a fake valgrind: a benchmark that knows every scenario but one."""

    def run_scenarios(self, directory: str, allow_unknown: bool, failure: str) -> int:
        valgrind = Path(directory) / "valgrind"
        valgrind.write_text(
            "#!/bin/sh\n"
            f'case "$*" in *owner-noise*) {failure};; esac\n'
            "echo region_allocations=1 region_bytes=2 region_measure_calls=3\n"
            "echo layout_hash=00ff build_allocations=4\n"
            "echo 'I refs: 1,000' >&2\n"
        )
        valgrind.chmod(0o755)
        args = argparse.Namespace(
            valgrind=str(valgrind),
            bench="nacar-bench",
            out=str(Path(directory) / "out"),
            repeat=1,
            allow_unknown=allow_unknown,
        )
        with contextlib.redirect_stdout(io.StringIO()):
            return run_scenarios.scenarios_mode(args)

    UNKNOWN = "echo 'usage: nacar-bench <flat>' >&2; exit 2"

    def test_records_a_scenario_that_an_older_benchmark_does_not_know(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(self.run_scenarios(directory, True, self.UNKNOWN), 0)
            records = run_scenarios.load_records(str(Path(directory) / "out"))
        self.assertEqual(len(records), len(run_scenarios.MATRIX))
        self.assertEqual(
            [name for name in records if records[name] is None],
            ["percent-200-owner-noise"],
        )

    def test_an_unknown_scenario_is_an_error_by_default(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(RuntimeError) as error:
                self.run_scenarios(directory, False, self.UNKNOWN)
        self.assertIn("percent 200 owner-noise", str(error.exception))

    def test_any_other_failure_is_an_error(self) -> None:
        for failure in ("exit 1", "exit 2", "kill -SEGV $$"):
            with self.subTest(failure), tempfile.TemporaryDirectory() as directory:
                with self.assertRaises(subprocess.CalledProcessError):
                    self.run_scenarios(directory, True, failure)


class Compare(unittest.TestCase):
    def compare(self, base: dict, head: dict) -> "tuple[int, str]":
        with tempfile.TemporaryDirectory() as directory:
            for side, records in (("base", base), ("head", head)):
                (Path(directory) / side).mkdir()
                for name, instructions in records.items():
                    run = instructions and {
                        "instructions": instructions,
                        "allocations": 1,
                        "build_allocations": 1,
                    }
                    (Path(directory) / side / f"{name}.json").write_text(json.dumps([run]))
            args = argparse.Namespace(
                base=f"{directory}/base", head=f"{directory}/head", margin_percent=0.1
            )
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                status = run_scenarios.compare_mode(args)
        return status, output.getvalue()

    def test_a_scenario_new_in_head_is_listed_and_does_not_fail(self) -> None:
        status, output = self.compare({"a": 1000, "b": None}, {"a": 1000, "b": 2000})
        self.assertEqual(status, 0)
        self.assertIn("| b | | 2,000 | | | new |", output)
        self.assertIn("2 scenarios, 0 failed, 0 improved, 1 new", output)

    def test_a_new_scenario_does_not_hide_a_regression(self) -> None:
        status, output = self.compare({"a": 1000, "b": None}, {"a": 1002, "b": 2000})
        self.assertEqual(status, 1)
        self.assertIn("1 failed", output)

    def test_stops_when_there_is_nothing_to_compare(self) -> None:
        for base, head in (
            ({"a": 1000}, {"a": 1000, "b": 2000}),
            ({"a": 1000, "b": 2000}, {"a": 1000}),
            ({"a": 1000, "b": 2000}, {"a": 1000, "b": None}),
            ({"a": None}, {"a": 1000}),
        ):
            with self.subTest(base=base, head=head), self.assertRaises(SystemExit):
                self.compare(base, head)


class Linker(unittest.TestCase):
    def test_stops_when_the_linker_is_not_there(self) -> None:
        with self.assertRaises(SystemExit) as stop:
            run_scenarios.find_lld("no-such-ld.lld")
        self.assertIn("no-such-ld.lld", str(stop.exception))

    def test_stops_when_the_linker_is_not_lld(self) -> None:
        with self.assertRaises(SystemExit) as stop:
            run_scenarios.find_lld("true")
        self.assertIn("not lld", str(stop.exception))


class Slot(unittest.TestCase):
    def test_both_sides_run_as_a_new_copy_at_one_path(self) -> None:
        # A file of its own for each side keeps its memory pages from run to
        # run, and its path may differ: either one could favour a side.
        with tempfile.TemporaryDirectory() as directory:
            slot = Path(directory) / "run"
            for name in ("base", "head"):
                program = Path(directory) / name
                program.write_text(name)
                run_scenarios.fresh_copy(program, slot)
                self.assertEqual(slot.read_text(), name)
                self.assertFalse(slot.samefile(program))


class Build(unittest.TestCase):
    def cache(self, directory: str, build_type: str) -> Path:
        build = Path(directory)
        (build / "CMakeCache.txt").write_text(
            "CMAKE_HOME_DIRECTORY:INTERNAL=/src\n"
            "CMAKE_CXX_COMPILER:FILEPATH=c++\n"
            f"CMAKE_BUILD_TYPE:STRING={build_type}\n"
            "CMAKE_CXX_FLAGS:STRING=-g -DA=1\n"
        )
        (build / "yoga").mkdir()
        (build / "yoga" / "libyogacore.a").write_bytes(b"")
        return build

    def test_reads_the_build(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            build = run_scenarios.read_build(self.cache(directory, "Release"))
        self.assertEqual(build.source, "/src")
        self.assertEqual(build.flags, ["-g", "-DA=1"])

    def test_stops_on_a_build_that_is_not_release(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(SystemExit) as stop:
                run_scenarios.read_build(self.cache(directory, "Debug"))
        self.assertIn("Release", str(stop.exception))


if __name__ == "__main__":
    unittest.main()
