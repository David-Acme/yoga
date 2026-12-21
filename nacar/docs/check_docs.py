#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Checks the fork's documentation.

Usage: check_docs.py [repository root]

Reads NACAR.md and every Markdown file under nacar/, and fails on:

- a relative link to a file or a heading that does not exist;
- a decision record that nacar/docs/decisions/README.md does not link;
- a local path (a home directory) or a session link.
"""

import re
import sys
from pathlib import Path
from typing import Iterator, List, Set, Tuple
from urllib.parse import unquote

FENCE = re.compile(r"^\s*(`{3,}|~{3,})")
CODE_SPAN = re.compile(r"(`+).+?\1")
LINK = re.compile(r"\]\(\s*<?([^)\s>]+)>?[^)]*\)|^\s*\[[^\]^]+\]:\s*<?([^\s>]+)")
HEADING = re.compile(r"^#{1,6}\s+(.*?)\s*#*\s*$")
EXTERNAL = re.compile(r"^[a-zA-Z][a-zA-Z0-9+.-]*:")
PRIVATE = re.compile(
    r"(?<![\w.])/(?:home|Users)/\w|[A-Za-z]:\\Users\\|claude\.ai/code/"
)


def prose(lines: List[str]) -> Iterator[Tuple[int, str]]:
    """Yields the lines outside fenced code blocks, with their numbers."""
    fence = ""
    for number, line in enumerate(lines, 1):
        match = FENCE.match(line)
        if fence:
            if match and match.group(1).startswith(fence):
                fence = ""
        elif match:
            fence = match.group(1)
        else:
            yield number, line


def anchors(path: Path) -> Set[str]:
    """The heading anchors of a Markdown file, as GitHub derives them."""
    found: Set[str] = set()
    for _, line in prose(path.read_text(encoding="utf-8").splitlines()):
        match = HEADING.match(line)
        if not match:
            continue
        text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", match.group(1))
        slug = re.sub(r"[^\w\- ]", "", text.lower()).replace(" ", "-")
        candidate, repeat = slug, 0
        while candidate in found:
            repeat += 1
            candidate = f"{slug}-{repeat}"
        found.add(candidate)
    return found


def link_problems(path: Path, name: str, lines: List[str]) -> Iterator[str]:
    for number, line in prose(lines):
        for match in LINK.finditer(CODE_SPAN.sub("", line)):
            target = match.group(1) or match.group(2)
            if EXTERNAL.match(target):
                continue
            file, _, anchor = target.partition("#")
            linked = path.parent / unquote(file) if file else path
            if not linked.exists():
                yield f"{name}:{number}: broken link {target}"
            elif anchor and linked.suffix == ".md" and anchor not in anchors(linked):
                yield f"{name}:{number}: missing anchor {target}"


def check(root: Path) -> List[str]:
    pages = [root / "NACAR.md", *sorted((root / "nacar").rglob("*.md"))]
    problems: List[str] = []
    for path in pages:
        name = path.relative_to(root).as_posix()
        lines = path.read_text(encoding="utf-8").splitlines()
        problems.extend(link_problems(path, name, lines))
        problems.extend(
            f"{name}:{number}: local path or session link"
            for number, line in enumerate(lines, 1)
            if PRIVATE.search(line)
        )

    decisions = root / "nacar" / "docs" / "decisions"
    index = decisions / "README.md"
    listed = index.read_text(encoding="utf-8") if index.exists() else ""
    problems.extend(
        f"{record.relative_to(root).as_posix()}: not in the decision index"
        for record in sorted(decisions.glob("*.md"))
        if record != index and f"]({record.name})" not in listed
    )
    return sorted(problems)


def main() -> int:
    default = Path(__file__).resolve().parents[2]
    root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else default
    problems = check(root)
    for problem in problems:
        print(problem)
    print(f"{len(problems)} documentation problems", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
