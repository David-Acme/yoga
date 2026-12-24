# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""The trees compare.py times, written as the tree format of src/tree.rs.

Each engine builds them from the same text, so both time the same tree:

- the seven shapes of 600 nodes of nacar/bench/Scenarios.cpp, with the styles
  that benchmark gives them under Yoga's defaults written out;
- the deep trees of Taffy's own benches/flexbox.rs;
- the scenes of Taffy's benches/pangui, translated as its benches/pangui.rs
  does, when a checkout of Taffy is given.

`data-mid` marks the leaf that the leaf operations change.
"""

import re
from pathlib import Path
from typing import Iterable, List, Optional

SCREEN_NODES = 600
FANOUT = 8
GRID = "display:grid;grid-template-columns:1fr 1fr 1fr 1fr"
# What a node of Yoga's defaults says in CSS
YOGA = "flex-direction:column;flex-shrink:0;align-content:flex-start"


class Node:
    def __init__(self, style: str = "", measure: str = ""):
        self.style = [style] if style else []
        self.measure = measure
        self.children: List["Node"] = []
        self.mid = False

    def add(self, child: "Node") -> "Node":
        self.children.append(child)
        return child

    def html(self) -> str:
        out: List[str] = []
        stack: list = [self]
        index = 0
        # Without recursion: the super deep tree is deeper than Python likes
        while stack:
            item = stack.pop()
            if isinstance(item, str):
                out.append(item)
                continue
            attributes = f' style="{";".join(item.style)}"'
            if item.measure:
                attributes += f' data-measure="{item.measure}"'
            if item.mid:
                attributes += ' data-mid="1"'
            if index == 0:
                attributes += ' data-page="owner"'
            out.append(f"<div class=n data-i={index}{attributes}>")
            index += 1
            stack.append("</div>")
            stack.extend(reversed(item.children))
        return "".join(out)


class Tree:
    def __init__(self, name: str, root: Node, width: str = "max", height: str = "max",
                 operations: Optional[Iterable[str]] = None):
        self.name = name
        self.root = root
        self.width = width
        self.height = height
        self.operations = list(operations or OPERATIONS)

    def line(self) -> str:
        return f"{self.name}\t{self.width}\t{self.height}\t{self.root.html()}\n"


OPERATIONS = ["full", "no-change", "leaf-size", "leaf-style", "root-resize"]


def middle(leaves: List[Node]) -> None:
    leaves[len(leaves) // 2].mid = True


def text_length(index: int) -> int:
    return 8 + (index * 37) % 60


def flat(grid: bool) -> Node:
    root = Node(YOGA + ";width:1080px")
    if grid:
        root.style.append(GRID)
    leaves = []
    for i in range(1, SCREEN_NODES):
        style = f"{YOGA};height:{20 + (i % 5) * 4}px;margin-bottom:2px"
        if i % 9 == 0:
            style += ";flex-grow:1"
        leaves.append(root.add(Node(style)))
    middle(leaves)
    return root


def style_leaf(leaf: Node, index: int, text: bool) -> None:
    if text:
        leaf.measure = f"chars:{text_length(index)}"
        leaf.style.append("margin:2px")
        return
    leaf.style.append(f"width:{40 + (index % 4) * 10}px;height:{16 + (index % 3) * 4}px")
    if index % 6 == 0:
        leaf.style.append("flex-grow:1")


def nested(shape: str) -> Node:
    """Breadth first, as buildNested of Scenarios.cpp."""
    grid = shape.startswith("grid")
    root = Node(YOGA + ";width:1080px")
    queue = [(root, 0)]
    created = 1
    following = 0
    while created < SCREEN_NODES:
        parent, depth = queue[following]
        following += 1
        column = depth % 2 == 0
        parent.style.append(
            "flex-direction:column;flex-wrap:nowrap" if column
            else "flex-direction:row;flex-wrap:wrap"
        )
        parent.style.append("padding:4px;gap:2px")
        if grid:
            columns = "1fr" if column else "1fr 1fr 1fr 1fr"
            parent.style.append(f"display:grid;grid-template-columns:{columns}")
        for _ in range(FANOUT):
            if created >= SCREEN_NODES:
                break
            queue.append((parent.add(Node(YOGA)), depth + 1))
            created += 1
    leaves = [node for node, _ in queue[following:]]
    for index, leaf in enumerate(leaves):
        style_leaf(leaf, index, shape.endswith("text"))
    middle(leaves)
    return root


def rows() -> Node:
    root = Node(YOGA + ";width:1080px")
    leaves = []
    created = 1
    while created < SCREEN_NODES:
        row = root.add(Node(YOGA + ";flex-direction:row;padding:4px;gap:2px"))
        created += 1
        k = 0
        while k + 1 < FANOUT and created < SCREEN_NODES:
            leaves.append(row.add(Node(f"{YOGA};width:{40 + (k % 4) * 10}px;height:16px")))
            created += 1
            k += 1
    middle(leaves)
    return root


def wrapping() -> Node:
    root = Node("flex-direction:row;flex-wrap:wrap;align-content:flex-start;gap:2px;width:1080px")
    leaves = [
        root.add(Node(f"width:{40 + (i % 4) * 10}px;height:20px;flex-shrink:0"))
        for i in range(SCREEN_NODES - 1)
    ]
    middle(leaves)
    return root


def screen_trees() -> List[Tree]:
    shapes = [
        ("flat", flat(False)),
        ("nested", nested("nested")),
        ("text", nested("text")),
        ("list", rows()),
        ("grid-flat", flat(True)),
        ("grid-nested", nested("grid-nested")),
        ("grid-text", nested("grid-text")),
        ("wrap", wrapping()),
    ]
    return [Tree(f"{name}-{SCREEN_NODES}", root) for name, root in shapes]


# Taffy's own benches give every node `flex-grow: 1; margin: 10px` and leave
# the rest at its defaults, the root's included
def taffy_node() -> Node:
    return Node("flex-grow:1;margin:10px")


def super_deep(depth: int) -> Node:
    """build_super_deep_hierarchy(depth, 3)."""
    children: List[Node] = []
    for _ in range(depth):
        parent = taffy_node()
        parent.children = children
        children = [parent, taffy_node(), taffy_node()]
    root = Node()
    root.children = children
    deepest = root
    while deepest.children:
        last = deepest
        deepest = deepest.children[0]
    last.children[1].mid = True
    return root


def deep(nodes: int, branching: int) -> Node:
    """build_deep_hierarchy(nodes, branching)."""
    leaves: List[Node] = []

    def level(count: int) -> List[Node]:
        if count <= branching:
            made = [taffy_node() for _ in range(count)]
            leaves.extend(made)
            return made
        out = []
        for _ in range(branching):
            children = level((count - branching) // branching)
            parent = taffy_node()
            parent.children = children
            out.append(parent)
        return out

    root = Node()
    root.children = level(nodes)
    middle(leaves)
    return root


def deep_trees() -> List[Tree]:
    return [
        Tree("super-deep-50", super_deep(50)),
        Tree("super-deep-100", super_deep(100)),
        Tree("deep-auto-4000", deep(4000, 2)),
        Tree("deep-auto-10000", deep(10000, 2)),
    ]


# ------------------------------------------------------------ PanGui's scenes

TOKEN = re.compile(r"\s*(?:(//[^\n]*|#[^\n]*)|([A-Za-z]+)|(-?\d+(?:\.\d+)?)|([(){}.]))")


def tokens(text: str) -> List[str]:
    out = []
    at = 0
    text = text.rstrip()
    while at < len(text):
        match = TOKEN.match(text, at)
        if match is None:
            raise ValueError(f"template: {text[at:at + 40]!r}")
        at = match.end()
        if not match.group(1):
            out.append(match.group(match.lastindex))
    return out


class Template:
    def __init__(self):
        self.size = {}
        self.sides = {}
        self.gap = 0.0
        self.wrap = False
        self.row = False
        self.children: List["Template"] = []


def parse_template(text: str) -> Template:
    words = tokens(text)
    at = 0

    def take(expected: Optional[str] = None) -> str:
        nonlocal at
        word = words[at]
        if expected is not None and word != expected:
            raise ValueError(f"template: {word} for {expected}")
        at += 1
        return word

    def peek() -> str:
        return words[at] if at < len(words) else ""

    def size() -> tuple:
        word = take()
        if not word[0].isalpha():
            return ("Pixels", float(word))
        value = 1.0
        if peek() == "(":
            take("(")
            value = float(take())
            take(")")
        return (word, value)

    def node() -> Template:
        made = Template()
        while peek() != "{":
            name = take()
            if name == ".":
                continue
            take("(")
            if name in ("Width", "Height", "MinWidth", "MinHeight", "MaxWidth", "MaxHeight"):
                made.size[name] = size()
            elif name == "Gap":
                made.gap = float(take())
            elif name.startswith(("Padding", "Margin")):
                kind = "padding" if name.startswith("Padding") else "margin"
                axis = name[len(kind):]
                sides = {"X": ["left", "right"], "Y": ["top", "bottom"]}.get(
                    axis, ["left", "right", "top", "bottom"])
                value = float(take())
                for side in sides:
                    made.sides[f"{kind}-{side}"] = value
            elif name == "Wrap":
                made.wrap = take() == "Auto"
            elif name == "Horizontal":
                made.row = True
            elif name == "Vertical":
                made.row = False
            else:
                raise ValueError(f"template: property {name}")
            take(")")
        take("{")
        items(made.children)
        take("}")
        return made

    def items(into: List[Template]) -> None:
        while peek() not in ("}", ""):
            if peek() == "Repeat":
                take()
                take("(")
                times = int(take())
                take(")")
                take("{")
                repeated: List[Template] = []
                items(repeated)
                take("}")
                into.extend(repeated * times)
            else:
                into.append(node())

    return node()


def template_style(t: Template, parent_row: bool) -> str:
    """style() of benches/pangui.rs."""
    main = t.size.get("Width" if parent_row else "Height")
    main_min = t.size.get("MinWidth" if parent_row else "MinHeight")
    expands = main is not None and main[0] == "Expand"
    grow, shrink, basis = 0.0, 0.0, "auto"
    if expands:
        grow, shrink, basis = main[1], 1.0, "0px"
    elif main_min is not None and main_min[0] == "Expand":
        grow = main_min[1]
    style = [
        "flex-direction:" + ("row" if t.row else "column"),
        "flex-wrap:" + ("wrap" if t.wrap else "nowrap"),
        f"flex-grow:{grow:g}", f"flex-shrink:{shrink:g}", f"flex-basis:{basis}",
        "align-items:stretch", "justify-content:start", "align-content:start",
    ]

    def length(size: tuple) -> Optional[str]:
        if size[0] == "Pixels":
            return f"{size[1]:g}px"
        if size[0] == "Percentage":
            return f"{size[1] * 100:g}%"
        return None

    for name, property_name in (("Width", "width"), ("Height", "height")):
        if name in t.size and length(t.size[name]):
            style.append(f"{property_name}:{length(t.size[name])}")
    for name, property_name, along in (
        ("MinWidth", "min-width", parent_row), ("MinHeight", "min-height", not parent_row),
    ):
        size = t.size.get(name)
        if not (along and size is not None and size[0] == "Expand") and size is not None:
            style.append(f"{property_name}:{length(size)}")
        elif expands and along and size is None:
            style.append(f"{property_name}:0px")
    for name, property_name in (("MaxWidth", "max-width"), ("MaxHeight", "max-height")):
        if name in t.size:
            style.append(f"{property_name}:{length(t.size[name])}")
    for name, axis in (("Width", 1.0), ("Height", -1.0)):
        size = t.size.get(name)
        if size is not None and size[0] == "Ratio":
            style.append(f"aspect-ratio:{size[1] if axis > 0 else 1 / size[1]:g}")
            break
    if t.gap:
        style.append(f"gap:{t.gap:g}px")
    for side, value in sorted(t.sides.items()):
        style.append(f"{side}:{value:g}px")
    return ";".join(style)


def pangui_tree(path: Path) -> Tree:
    template = parse_template(path.read_text())
    leaves: List[Node] = []

    def build(t: Template, parent_row: bool) -> Node:
        node = Node(template_style(t, parent_row))
        for child in t.children:
            node.add(build(child, t.row))
        if not t.children:
            leaves.append(node)
        return node

    root = build(template, False)
    middle(leaves)

    def side(name: str) -> str:
        # Taffy's bench passes 1000 where the root has no pixel size. Yoga gives
        # an auto root that whole size and Taffy its content, so the two would
        # not lay out the same boxes: an undefined size asks both for content
        size = template.size.get(name)
        return f"{size[1]:g}" if size is not None and size[0] == "Pixels" else "max"

    return Tree(f"pangui-{path.stem}", root, side("Width"), side("Height"))


def pangui_trees(taffy: Path) -> List[Tree]:
    return [pangui_tree(p) for p in sorted((taffy / "benches" / "pangui").glob("*.txt"))]


def all_trees(taffy: Optional[Path]) -> List[Tree]:
    return screen_trees() + deep_trees() + (pangui_trees(taffy) if taffy else [])
