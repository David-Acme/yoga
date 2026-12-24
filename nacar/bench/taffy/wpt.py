#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Judges both engines on the trees that wpt_trees.js takes from
web-platform-tests.

  wpt.py <out dir of wpt_trees.js> <name>=<command>...

A command is a reader of compare.py with its arguments, without the file:
`taffy=".../taffy-compare boxes"`, `yoga@0=".../yoga-trees boxes 0"`. A name
that starts with `taffy` is Taffy, any other is Yoga.

An engine gets the tree as it is, and the plain one when it refuses a name in
it: that name is a feature it lacks. A tree is right when every box is within
0.1 px of Chrome's. A number of a test is right within 1 px, as check-layout
judges it: that is the answer where Chrome fails its own test.

Yoga stores the sizes `fit-content` and `stretch`, a `flex-basis` of either, and
a minimum or maximum of `max-content`, and does not apply them
(nacar/docs/reference/max-content.md): a wrong tree with one of them counts as
refused by that name. For a root of width `fit-content` the plain tree is a
column that starts its items, around a root without a width, as a program does
it.

Writes <out dir>/verdict.tsv: id, then for each engine `ok`, `miss`, `!name`
(refused) or `ok~name`, `miss~name` (the plain tree, for what it lacks).
"""

import collections
import re
import subprocess
import sys
from pathlib import Path

TOLERANCE = 0.1


def rows(path):
    out = {}
    if path.exists():
        for line in open(path, encoding="utf-8"):
            fields = line.split()
            if fields:
                out[fields[0]] = fields[1:]
    return out


def reason(name):
    """A refused name without the numbers in it."""
    name = name.lstrip("!")
    if "calc" in name:
        return "calc()"
    if "subgrid" in name:
        return "subgrid"
    if re.match(r"(grid-template-(rows|columns)|grid-line-names)", name) and "[" in name \
            or name == "grid-line-names":
        return "grid line names"
    if re.match(r"grid-(row|column)", name) and re.search(r"[a-zA-Z]", name.split(":", 1)[-1]):
        return "grid line names"
    if name.startswith("grid-") and "min-content" in name:
        return "min-content track"
    if "min-content" in name:
        return "min-content size"
    if "safe" in name:
        return "keyword unsafe" if "unsafe" in name else "safe alignment"
    if "last_baseline" in name:
        return "last baseline"
    if re.search(r":(self-start|self-end|left|right)$", name):
        return "keyword " + name.split(":")[1]
    return re.sub(r"-?\d+(\.\d+)?", "N", name)


STORED = re.compile(r"[\";](?:(min-|max-)?(width|height)|flex-basis):(fit-content|stretch|max-content)")
ROOT = re.compile(r'^<div class=n data-i=0 style="((?:[^"]*?;)?)width:fit-content;?')


def stored(html):
    """A size that Yoga takes and does not apply."""
    for bound, side, value in STORED.findall(html):
        if not side and value != "max-content":
            return "flex-basis:" + value
        if side and (value != "max-content" or bound):
            return ("min/max " if bound else "") + value + " size"
    return None


def started(line):
    """The root's `fit-content` as a program says it to Yoga."""
    key, width, height, html = line.rstrip("\n").split("\t")
    if not ROOT.search(html):
        return None
    root = ROOT.sub(r'<div class=n data-i=0 style="\1', html, 1)
    page = f"display:flex;flex-direction:column;align-items:flex-start;width:{width}px"
    return "\t".join([key, width, height, f'<div style="{page}">{root}</div>'])


def write_started(out):
    """started.tsv: the plain tree, or the tree, with its root translated."""
    trees = {}
    for kind in ("raw", "plain"):
        for line in open(out / f"{kind}.tsv", encoding="utf-8"):
            trees[line.split("\t", 1)[0]] = line
    kept = {k: t for k, t in ((k, started(l)) for k, l in trees.items()) if t}
    (out / "started.tsv").write_text("".join(t + "\n" for t in kept.values()), encoding="utf-8")


def miss(answer, found):
    if len(answer) != len(found):
        return True
    return any(a != "_" and abs(float(a) - float(f)) > TOLERANCE
               for a, f in zip(answer, found))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out = Path(sys.argv[1])
    engines = [a.split("=", 1) for a in sys.argv[2:]]
    chrome = rows(out / "chrome.txt")
    verdict = {}
    boxes = {}
    write_started(out)
    html = {}
    for kind in ("raw", "plain", "started"):
        html[kind] = {l.split("\t", 1)[0]: l.rstrip("\n").split("\t")[3]
                      for l in open(out / f"{kind}.tsv", encoding="utf-8")}
    for name, command in engines:
        for kind in ("raw", "plain", "started"):
            with open(out / f"{name}.{kind}", "w") as to:
                subprocess.run([*command.split(), str(out / f"{kind}.tsv")], stdout=to, check=True)
        raw, plain = rows(out / f"{name}.raw"), rows(out / f"{name}.plain")
        rows_started = rows(out / f"{name}.started")
        verdict[name], boxes[name] = {}, {}
        for key, answer in chrome.items():
            found = raw.get(key, ["!no_answer"])
            lacks = ""
            if found and found[0].startswith("!"):
                lacks = "~" + reason(found[0])
                second = plain.get(key, found)
                if second and second[0].startswith("!"):
                    names = {reason(found[0]), reason(second[0])}
                    # What the plain tree still has is what cannot be said
                    verdict[name][key] = "!" + (reason(second[0]) if key in plain else names.pop())
                    continue
                found = second
            if not name.startswith("taffy") and miss(answer, found):
                used = "plain" if lacks and key in plain else "raw"
                kept = stored(html[used][key])
                begun = rows_started.get(key)
                if kept and begun and not begun[0].startswith("!"):
                    lacks, found = "~root " + kept, begun
                    used, kept = "started", stored(html["started"][key])
                if kept and miss(answer, found):
                    verdict[name][key] = "!" + kept
                    continue
            boxes[name][key] = found
            verdict[name][key] = ("miss" if miss(answer, found) else "ok") + lacks
    names = [n for n, _ in engines]
    with open(out / "verdict.tsv", "w") as to:
        print("id", *names, sep="\t", file=to)
        for key in chrome:
            print(key, *(verdict[n][key] for n in names), sep="\t", file=to)

    def group(key):
        return key.split("/")[1]

    print("Containers, against Chrome's boxes")
    for folder in sorted({group(k) for k in chrome}) + ["all"]:
        keys = [k for k in chrome if folder in ("all", group(k))]
        for n in names:
            count = collections.Counter(re.split("[~]", verdict[n][k])[0][:4].split(" ")[0]
                                        if not verdict[n][k].startswith("!") else "refused"
                                        for k in keys)
            said = count["ok"] + count["miss"]
            print(f"  {folder:12} {n:10} {len(keys):5} said {said:5} right {count['ok']:5} "
                  f"wrong {count['miss']:4}  {100 * count['ok'] / max(1, said):5.1f} %")
    # The test's own numbers, for the elements in the trees
    print("Pages with numbers: every width and height the test states")
    wanted = collections.defaultdict(list)
    for line in open(out / "expected.tsv", encoding="utf-8"):
        key, box, what, number, seen = line.rstrip("\n").split("\t")
        if what in "wh" and number != "NaN":
            wanted[key].append((int(box) * 4 + "xywh".index(what), float(number), float(seen)))
    for n in names + ["Chrome"]:
        right = wrong = refused = 0
        for key, checks in wanted.items():
            found = chrome[key] if n == "Chrome" else boxes[n].get(key)
            if found is None:
                refused += 1
            elif all(i < len(found) and abs(round(float(found[i])) - number) <= 1
                     for i, number, _ in checks):
                right += 1
            else:
                wrong += 1
        print(f"  {n:10} right {right:5} wrong {wrong:4} refused {refused:4}")
    for n in names:
        lacks = collections.Counter()
        cannot = collections.Counter()
        for key in chrome:
            v = verdict[n][key]
            if v.startswith("!"):
                cannot[v[1:]] += 1
            elif "~" in v:
                lacks[v.split("~")[1]] += 1
        print(f"{n}: refused", dict(cannot.most_common(24)))
        print(f"{n}: only as the plain tree", dict(lacks.most_common(24)))


if __name__ == "__main__":
    main()
