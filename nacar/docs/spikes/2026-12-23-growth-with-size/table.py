#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""table.py <fork results> <upstream results>: instructions per item at each
size, and how much the cost of one item grows from 1,000 to 16,000 items.

A row is marked when that growth is above 1.3, or when a size could not be run.
"""
import collections
import sys

SIZES = (250, 1000, 4000, 16000)
LIMIT = 1.3


def read(path):
    rows = collections.defaultdict(dict)
    failed = {}
    for line in open(path):
        parts = line.split()
        if len(parts) != 5:
            continue
        scenario, step, size, instructions, cycles = parts
        if step == "failed":
            failed[scenario] = (int(size), int(instructions))
        else:
            rows[scenario, step][int(size)] = (int(instructions), int(cycles))
    return rows, failed


def growth(cells, index=0):
    if 1000 not in cells or 16000 not in cells:
        return None
    return (cells[16000][index] / 16000) / max(cells[1000][index] / 1000, 1e-9)


def show(value):
    return "-" if value is None else f"{value:.2f}"


fork, fork_failed = read(sys.argv[1])
upstream, upstream_failed = read(sys.argv[2])
scenarios = list(dict.fromkeys(list(fork) + list(upstream)))
print("| scenario | step | " + " | ".join(f"{n:,}" for n in SIZES)
      + " | growth | upstream at 1,000 | upstream growth | cycles growth |")
print("|---|---|" + "---:|" * (len(SIZES) + 4))
for key in sorted(scenarios):
    cells = fork.get(key, {})
    other = upstream.get(key, {})
    values = [f"{cells[n][0] / n:,.0f}" if n in cells else "-" for n in SIZES]
    mine = growth(cells)
    mark = "**" if (mine or 0) > LIMIT else ""
    theirs = f"{other[1000][0] / 1000:,.0f}" if 1000 in other else "-"
    print(f"| {key[0]} | {key[1]} | " + " | ".join(values)
          + f" | {mark}{show(mine)}{mark} | {theirs} | {show(growth(other))}"
          + f" | {show(growth(cells, 1))} |")
for name, failed in (("fork", fork_failed), ("upstream", upstream_failed)):
    for scenario, (size, status) in sorted(failed.items()):
        print(f"\n{name}: {scenario} at {size:,} items failed with status {status}")
