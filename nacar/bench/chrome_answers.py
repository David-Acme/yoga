#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Lays the trees of chrome-trees out in headless Chrome and keeps the answers.

against_upstream.py compares engines with the answers kept in chrome/, so this
only runs when the trees change or a newer Chrome is wanted. It needs nothing
but Python and Chrome.

Usage:
  chrome_answers.py --trees <chrome-trees> --chrome <chrome> --out <file.xz>
      [--percent] [--count N]
"""

import argparse
import html
import lzma
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

BATCH = 200
STYLE = (
    "<style>body{margin:0}.t{position:absolute;left:0;top:0}"
    ".n{display:flex;box-sizing:border-box;position:relative}</style>"
)
# Each node's box against its parent's, in the order of the node numbers
SCRIPT = """<script>
document.body.textContent = [...document.querySelectorAll('.t')].map(t =>
  t.dataset.s + ' ' + [...t.querySelectorAll('.n')]
    .sort((a, b) => a.dataset.i - b.dataset.i)
    .map(e => {
      const own = e.getBoundingClientRect();
      const parent = e.parentElement.getBoundingClientRect();
      return [own.x - parent.x, own.y - parent.y, own.width, own.height]
        .map(v => v.toFixed(4)).join(' ');
    }).join(' ')).join('\\n');
</script>"""
BODY = re.compile(r"<body>(.*?)</body>", re.S)


def page(trees: list) -> str:
    """trees: (seed, html) pairs."""
    divs = "".join(f"<div class=t data-s={seed}>{tree}</div>" for seed, tree in trees)
    return f"<!doctype html>{STYLE}<body>{divs}{SCRIPT}</body>"


def rows_of(dom: str) -> list:
    body = BODY.search(dom)
    if body is None:
        raise RuntimeError("Chrome printed no body")
    return html.unescape(body.group(1)).split("\n")


def lay_out(chrome: str, trees: list, directory: Path) -> list:
    source = directory / "page.html"
    source.write_text(page(trees))
    result = subprocess.run(
        [
            chrome,
            "--headless=new",
            "--disable-gpu",
            f"--user-data-dir={directory / 'profile'}",
            "--dump-dom",
            source.as_uri(),
        ],
        capture_output=True,
        text=True,
        timeout=300,
        check=True,
    )
    rows = rows_of(result.stdout)
    if len(rows) != len(trees):
        raise RuntimeError(f"Chrome answered {len(rows)} of {len(trees)} trees")
    return rows


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--trees", required=True, type=os.path.abspath)
    parser.add_argument("--chrome", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--percent", action="store_true")
    parser.add_argument("--count", type=int, help="8000, or 6000 with --percent")
    args = parser.parse_args()
    count = args.count or (6000 if args.percent else 8000)

    printed = subprocess.run(
        [args.trees, str(int(args.percent)), "0", str(count), "html"],
        capture_output=True,
        text=True,
        check=True,
    ).stdout.splitlines()
    trees = [line.split("\t", 1) for line in printed]
    version = subprocess.run(
        [args.chrome, "--version"], capture_output=True, text=True, check=True
    ).stdout.strip()

    rows = []
    with tempfile.TemporaryDirectory() as temporary:
        for start in range(0, len(trees), BATCH):
            rows += lay_out(args.chrome, trees[start : start + BATCH], Path(temporary))
    with lzma.open(args.out, "wt", preset=9 | lzma.PRESET_EXTREME) as out:
        out.write("\n".join(rows) + "\n")
    print(f"{len(rows)} trees laid out by {version}: {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
