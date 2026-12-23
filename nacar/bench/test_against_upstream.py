#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""The report of against_upstream.py, on figures made up here."""

import statistics
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import against_upstream as tool  # noqa: E402

ROWS = [tool.name_of(row) for row in tool.screen_rows()]
SLOWER, NO_UPSTREAM, OTHER_OUTPUT, MISSING, NOISY = ROWS[1:6]


def counted(instructions, layout_hash="a", **other):
    record = {"instructions": instructions, "layout_hash": layout_hash}
    for key in ("build_allocations", "allocations", "bytes", "measure_calls"):
        record[key] = other.get(key, 5)
    return record


def measured(values, layout_hash="a"):
    return {"cycles": [[value] for value in values], "hashes": [layout_hash]}


def figures():
    """Every screen row runs twice as fast in the fork, except the odd ones."""
    speed = {name: {"upstream": counted(200), "fork": counted(100)} for name in ROWS}
    speed[SLOWER]["fork"] = counted(300)
    speed[ROWS[0]]["fork"] = counted(100, measure_calls=6)
    speed[NO_UPSTREAM]["upstream"] = {"error": "no grid lanes"}
    speed[OTHER_OUTPUT]["fork"] = counted(100, "b")
    del speed[MISSING]["fork"]
    cycles = {
        name: {"upstream": measured([200] * 3), "fork": measured([100] * 3)}
        for name in ROWS
    }
    cycles[SLOWER]["fork"] = measured([300] * 3)
    cycles[NO_UPSTREAM]["upstream"] = {"error": "no grid lanes"}
    cycles[OTHER_OUTPUT]["fork"] = measured([100] * 3, "b")
    del cycles[MISSING]["fork"]
    cycles[NOISY]["fork"] = measured([50, 150, 100])
    return {
        "speed": {"rows": speed},
        "cycles": {"rows": cycles, "links": 3, "rounds": 1, "load": [1.0]},
    }


def visited(counts, layout_hash="a"):
    return {"visits": counts, "hashes": [layout_hash] * 3}


def visits():
    """Two shapes without errata; every other shape was not run."""
    return {
        "visits": {
            "rows": {
                "none": {
                    "0": {
                        "upstream": {
                            "4": visited([40, 10, 30]),
                            "8": visited([80, 20, 60]),
                            "12": visited([90, 30, 70]),
                        },
                        "fork": {
                            "4": visited([10, 15, 30]),
                            "8": visited([1, 1, 1], "b"),
                        },
                    },
                    "3": {
                        "upstream": {"4": {"error": "no grid"}},
                        "fork": {"4": visited([7, 7, 7])},
                    },
                }
            }
        }
    }


def section(report, title):
    return report.split(f"## {title}")[1].split("\n## ")[0]


class Report(unittest.TestCase):
    def setUp(self):
        self.report = tool.render(figures(), [], 2.0)
        self.speed = section(self.report, "Speed of a screen")

    def row(self, name):
        shape, operation = name.split(f"-{tool.SCREEN_NODES}-")
        return next(
            line for line in self.speed.splitlines()
            if line.startswith(f"| {shape} | {operation} |")
        )

    def test_a_slower_row_shows_as_slower(self):
        worse = section(self.report, "What got worse")
        self.assertIn(f"instructions, {SLOWER}: 200 → 300", worse)
        self.assertIn(f"cycles, {SLOWER}: 0.67x", worse)
        self.assertIn("0.67x", self.row(SLOWER))

    def test_more_measure_calls_show_as_worse_however_fast_the_row(self):
        worse = section(self.report, "What got worse")
        self.assertIn(f"measure calls, {ROWS[0]}: 5 → 6", worse)

    def test_a_row_without_figures_does_not_vanish(self):
        for name in ROWS:
            self.row(name)
        self.assertIn(f"`{NO_UPSTREAM}`: upstream cannot run it: no grid lanes", self.speed)
        self.assertIn(f"`{MISSING}`: not measured with the fork", self.speed)
        matrix = section(self.report, "Instructions of every")
        self.assertIn("not measured with upstream", matrix)

    def test_noise_does_not_take_a_row_out_of_the_mean(self):
        self.assertIn("too noisy", self.row(NOISY))
        self.assertIn("the output differs", self.speed)
        kept = len(ROWS) - 3  # No upstream, other output, not measured
        self.assertIn(f"cycles of {kept} of {len(ROWS)} screen rows", self.report)
        self.assertIn("Rows too noisy on their own: 1.", self.report)
        # For each order the geometric mean of the rows, then as one row
        fork = [100 * (3 * noisy / 100) ** (1 / kept) for noisy in (50, 150, 100)]
        mean = 200 / statistics.mean(fork)
        self.assertIn(f"**Time:** {mean:.2f}x faster (95 % ", self.report)
        self.assertIn(f"{(1 - 1 / mean) * 100:.1f} % less time", self.report)

    def test_more_visits_show_as_worse(self):
        worse = section(tool.render(visits(), [], 2.0), "What got worse")
        where = f"visits, errata none, {tool.VISIT_SHAPES[0]}"
        self.assertIn(f"{where}, deepest text changed: at depth 4 (10 \u2192 15)", worse)
        self.assertIn(f"{where}, new tree: the fork did not reach depth 12", worse)
        self.assertNotIn(f"{where}, new width: at depth", worse)

    def test_visits_of_another_layout_are_marked_and_left_out_of_the_mean(self):
        report = tool.render(visits(), [], 2.0)
        table = section(report, "Visits of nested trees")
        self.assertIn("80 \u2192 1 \u2020", table)
        self.assertIn("90 \u2192 stopped", table)
        # Only depth 4 compares: 40 to 10, 10 to 15, 30 to 30
        self.assertIn(
            "in 3 comparable cells the fork makes as many visits as upstream in 1, "
            "fewer in 1 and more in 1 (at most +50.0 %)",
            report,
        )
        self.assertIn(f"{tool.VISIT_SHAPES[0]}, errata none: another layout at depth 8", table)

    def test_a_shape_without_visits_does_not_vanish(self):
        table = section(tool.render(visits(), [], 2.0), "Visits of nested trees")
        for name in tool.VISIT_SHAPES:
            self.assertIn(f"| {name} | new tree |", table)
        self.assertIn("fails \u2192 7", table)
        self.assertIn(f"{tool.VISIT_SHAPES[3]}, errata none: upstream cannot run it: no grid", table)
        self.assertIn("not run", table)

    def test_a_section_that_did_not_run_says_so(self):
        for title in ("Visits of nested trees", "Memory", "Library size", "Match with Chrome", "Histories"):
            self.assertIn("Not run", section(self.report, title))

    def test_trees_and_histories_that_only_the_fork_loses_are_listed(self):
        data = {
            "chrome": {
                "flex": {
                    "trees": 10,
                    "none": {"upstream": [1, 2], "fork": [2, 7]},
                    "default": {"upstream": [], "fork": []},
                }
            },
            "histories": {
                "seeds": 10,
                **{
                    kind: {
                        mode: {
                            side: {"differ": [], "non_finite": [], "throws": [], "crashed": []}
                            for side in tool.ENGINES
                        }
                        for mode in tool.ERRATA
                    }
                    for kind in ("flex", "grid")
                },
            },
        }
        data["histories"]["grid"]["none"]["fork"]["non_finite"] = [4]
        worse = section(tool.render(data, [], 2.0), "What got worse")
        self.assertIn("matched upstream and not in the fork: 1 (seeds 7)", worse)
        self.assertIn("grid histories, errata none: 1 that give a result that is not finite", worse)

    def test_the_trees_of_a_feature_set_are_counted_by_feature(self):
        data = {
            "chrome": {
                "features": {
                    "trees": 40,
                    "none": {"upstream": [1, 16, 17, 32], "fork": [17, 24]},
                    "default": {"upstream": [], "fork": []},
                }
            }
        }
        match = section(tool.render(data, [], 2.0), "Match with Chrome")
        self.assertIn("| nothing | 0 (0.0 %) | 2 (100.0 %) |", match)
        self.assertIn("| wrapping lines | 1 (33.3 %) | 2 (66.7 %) |", match)
        self.assertIn("| minimums and maximums | 3 (100.0 %) | 2 (66.7 %) |", match)
        self.assertIn("| wrapping lines and margins | 2 (100.0 %) | 2 (100.0 %) |", match)

    def test_every_set_has_its_answers(self):
        for name in tool.CHROME_SETS:
            self.assertTrue((tool.BENCH / "chrome" / f"{name}-159.txt.xz").is_file(), name)

    def test_the_library_is_measured_linked(self):
        data = {"size": {"g++ 1": {"upstream": 100, "fork": 150}}}
        report = tool.render(data, [], 2.0)
        self.assertIn("| g++ 1 | 100 | 150 | +50.0 % |", section(report, "Library size"))
        self.assertIn("library size, g++ 1: 100 → 150", section(report, "What got worse"))

    def test_the_interval_of_equal_samples_is_narrow_and_around_one(self):
        ratio, low, high = tool.ratio_interval([100, 100, 100], [100, 100, 100])
        self.assertEqual((ratio, low, high), (1, 1, 1))
        _, low, high = tool.ratio_interval([200, 220, 180], [100, 110, 90])
        self.assertLess(low, 2)
        self.assertGreater(high, 2)

    def test_chrome_counts_a_missing_tree_as_a_mismatch(self):
        chrome = {"1": [1.0], "2": [2.0], "3": [3.0]}
        engine = {"1": [1.05], "2": [2.2]}
        self.assertEqual(tool.mismatches(chrome, engine), [2, 3])


if __name__ == "__main__":
    unittest.main()
