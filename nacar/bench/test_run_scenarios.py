# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Tests of the cycles mode of run_scenarios.py. They need no counters."""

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
