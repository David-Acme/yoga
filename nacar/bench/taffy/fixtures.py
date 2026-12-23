# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Taffy's own fixtures (tests/xml of its sources) as trees and answers.

Each fixture holds a tree in CSS properties and the boxes Chrome gave it. Taffy
gives an absolute box from its containing block; the answers here are all from
the parent, as the readers print them.
"""

import urllib.parse
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import List, Tuple

# The properties whose name in a fixture is not the CSS one
RENAMED = {f"border-{side}": f"border-{side}-width"
           for side in ("top", "right", "bottom", "left")}
AVAILABLE = {"max-content": "max", "min-content": "min"}


def available(text: str) -> str:
    return AVAILABLE.get(text) or str(float(text.removesuffix("px")))


def convert(path: Path) -> Tuple[str, str]:
    """One fixture as a line of trees and a line of answers."""
    test = ET.parse(path).getroot()
    rounded = test.get("use-rounding", "true") == "true"
    boxes: List[str] = []
    out: List[str] = []

    # `containing` and `parent` are positions from the page: of the containing
    # block of absolute boxes and of the parent
    def node(element, expected, containing, parent, parent_static, is_root):
        style = dict(element.attrib)
        # A fixture leaves Taffy's default out, which is not the page's
        style.setdefault("position", "static")
        css = ";".join(f"{RENAMED.get(k, k)}:{v}" for k, v in style.items())
        index = len(boxes)
        attributes = f' class=n data-i={index} style="{css}"'
        text = (element.text or "").strip()
        if text and not len(element):
            attributes += f' data-measure="ahem:10:10:{urllib.parse.quote(text)}"'
        if is_root:
            attributes += ' data-page="none"'
            if rounded:
                attributes += ' data-round="1"'
        position = style["position"]
        absolute = position == "absolute" and parent_static and not is_root
        base = containing if absolute else parent
        at = [base[0] + float(expected.get("x")), base[1] + float(expected.get("y"))]
        size = [float(expected.get("width")), float(expected.get("height"))]
        relative = [at[0] - parent[0], at[1] - parent[1]]
        boxes.append(" ".join(f"{v:.4f}" for v in relative + size))
        out.append(f"<div{attributes}>")
        static = position == "static" and not is_root
        inner = containing if static else at
        for child, child_expected in zip(element, expected):
            node(child, child_expected, inner, at, static, False)
        out.append("</div>")

    viewport = test.find("viewport")
    node(test.find("input")[0], test.find("expectations")[0],
         [0, 0], [0, 0], False, True)
    name = test.get("name")
    tree = "\t".join([name, available(viewport.get("width")),
                      available(viewport.get("height")), "".join(out)])
    return tree + "\n", f"{name} {' '.join(boxes)}\n"


def write(source: Path, out: Path) -> List[Tuple[str, Path, Path]]:
    """The groups of fixtures of a Taffy checkout: name, trees, answers."""
    groups = []
    xml = source / "tests" / "xml"
    for folder in sorted(p for p in xml.iterdir() if p.is_dir()):
        converted = [convert(path) for path in sorted(folder.glob("*.xml"))]
        trees = out / f"taffy-{folder.name}.tsv"
        answers = out / f"taffy-{folder.name}.answers"
        trees.write_text("".join(tree for tree, _ in converted))
        answers.write_text("".join(answer for _, answer in converted))
        groups.append((f"Taffy's {folder.name}", trees, answers))
    return groups
