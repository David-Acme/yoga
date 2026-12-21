# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Test of check_docs.py: python3 -m unittest discover -s nacar/docs"""

import tempfile
import unittest
from pathlib import Path

import check_docs


def write(root: Path, name: str, text: str) -> None:
    path = root / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


class CheckDocsTest(unittest.TestCase):
    def test_reports_each_kind_of_problem_and_nothing_else(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            write(
                root,
                "NACAR.md",
                "[ok](nacar/docs/page.md#a-b-c) [web](https://example.com/x)\n"
                "`[code](missing.md)`\n"
                "```\n[fenced](missing.md)\n```\n",
            )
            write(root, "nacar/docs/page.md", "## A `b` c\n")
            write(root, "nacar/docs/decisions/README.md", "[1](0001-a.md)\n")
            write(root, "nacar/docs/decisions/0001-a.md", "# 0001\n")
            self.assertEqual(check_docs.check(root), [])

            home = "/" + "home/someone/file"
            write(root, "nacar/docs/decisions/0002-b.md", "# 0002\n")
            write(root, "nacar/docs/decisions/draft-c.md", "# Draft\n")
            write(root, "nacar/notes.md", "[x](gone.md) [y](docs/page.md#no)\n")
            write(root, "nacar/docs/local.md", f"see `{home}`\n")
            self.assertEqual(
                check_docs.check(root),
                [
                    "nacar/docs/decisions/0002-b.md: not in the decision index",
                    "nacar/docs/decisions/draft-c.md: not in the decision index",
                    "nacar/docs/local.md:1: local path or session link",
                    "nacar/notes.md:1: broken link gone.md",
                    "nacar/notes.md:1: missing anchor docs/page.md#no",
                ],
            )


if __name__ == "__main__":
    unittest.main()
