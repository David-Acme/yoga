# Trees with the automatic minimum that miss Chrome (2026-12-22)

> **Dated study.** Date: 2026-12-22. Figures are those of that time.
>
> **Still valid:** the two additions measured apart, what each waiting branch
> fixes, the two percentage rules and their small trees.
>
> **Overtaken:** nothing yet.
>
> **Still to be counted:** 226 of the trees are not grouped. See
> [what is left to count](#what-is-left-to-count).

## Question

A generator of random flex trees that keeps the automatic minimum (`min-width`
and `min-height` left at `auto`) and draws percentage padding and margins agrees
with Chromium 159 on only 4,328 of 6,000 trees. Why, and which waiting branch
already cures what?

## The two additions

6,000 trees each, on `549755d0`, no errata. The four variants draw the same
trees; only the style calls differ.

| Automatic minimum | Percentage padding and margins | Trees that match |
| ----------------- | ------------------------------ | ---------------- |
| no                | no                             | 5,462 (91.0 %)   |
| yes               | no                             | 4,886 (81.4 %)   |
| no                | yes                            | 4,855 (80.9 %)   |
| yes               | yes                            | 4,328 (72.1 %)   |

The two cost 576 and 607 trees alone and 1,134 together, so they are mostly
separate.

## By mechanism

The 1,672 trees of the last row that miss Chromium. Each is counted once.

| Mechanism                                                            | Trees | Fixed by           |
| -------------------------------------------------------------------- | ----- | ------------------ |
| content size of a row (what `fit-content-rows` changes)              | 366   | `fit-content-rows` |
| automatic minimum (what `auto-minimum` changes)                      | 565   | `auto-minimum`     |
| either branch                                                        | 7     | either             |
| needs both                                                           | 73    | both together      |
| percentage margin or padding in a box sized by its content           | 234   | no branch          |
| percentage width or flex basis in a box sized by its content         | 19    | no branch          |
| either of the two rules above, as both re-lay the box                | 134   | no branch          |
| percentage padding or margin in a min-content height (not confirmed) | 48    | no branch          |
| not grouped                                                          | 226   | no branch          |

`baseline`, `percent-rounding`, `margins-grid` and `grow-frozen` fix none of
these trees.

## The waiting branches

`fit-content-rows` and `auto-minimum` are measured merged with `549755d0`, with
conflicts resolved in a scratch copy only. The other four are measured against
their own merge base.

| Branch             | Commit     | Alone, of the 1,672 | Loses |
| ------------------ | ---------- | ------------------- | ----- |
| `fit-content-rows` | `85d2f413` | 384                 | 0     |
| `auto-minimum`     | `0bc32119` | 574                 | 1     |
| `baseline`         | `285baabb` | 0                   | 0     |
| `percent-rounding` | `af8824a6` | 0                   | 0     |
| `margins-grid`     | `46f60ada` | 0                   | 0     |
| `grow-frozen`      | `44bf9672` | 0                   | 0     |

- Together the two fix 1,011: 13 trees that one of them fixes alone stay wrong in
  the combination, and one tree that matched stops matching.
- `auto-minimum` against its own old base loses 71 trees. Merged with
  `549755d0` it loses 1, so the rest came from not having
  [decision 0041](../decisions/0041-min-content-percentages.md).
- The other variants, gains of the two together: 988 with the automatic minimum
  only, 473 with percentages only, 370 with neither.

## Cyclic percentages in a box sized by its content

[css-sizing-3 §5.2.1](https://www.w3.org/TR/css-sizing-3/#cyclic-percentage-contribution):
while a box is sized from its content, a percentage of that size in a child's
margin, padding or minimum counts as zero, and in its `width` or `max-width` as
`auto`. The percentage is then honoured against the size the box took.

Yoga does both passes only for the root (`percentageRootWidth`, behind the
erratum `ContentSizedPercentWidthUnresolved`). An inner box sized by its content
takes one pass, in `calculateLayoutImpl`. It fails in two directions. Boxes are
left, top, width and height, each relative to its parent. The root is a column
100 wide with `align-items: flex-start`, A is a column of no stated size, and no
item has a grow or shrink factor.

A percentage margin resolves against the width offered, not the width taken:

```text
root { A { B { margin-left: 100% } } }
Chromium: A 0 0 0 0      B 0 0 0 0
Yoga:     A 0 0 100 0    B 100 0 0 0
```

A percentage width comes out as zero:

```text
root { A { B { width: 60px }  C { width: 50%; height: 10px } } }
Chromium: A 0 0 60 10    C 0 0 30 10
Yoga:     A 0 0 60 10    C 0 0 0 10
```

The second is the same with `align-items: center`, and Yoga gets it right where A
is an item of a row.

## The min-content height of a row

`measureOrWalkMinContentMainSize` gives the items of a row no width in a height
walk, so their percentage margins and padding count as zero. They resolve against
the row's width, which is known
([css-flexbox-1 §4.5](https://www.w3.org/TR/css-flexbox-1/#min-size-auto) takes
the min-content size).

```text
root (column, width 100) { A (row, flex-basis 0) { B { margin-top: 100% } } }
Chromium: A 0 0 100 100
Yoga:     A 0 0 100 0
```

Not confirmed as a count: the probe that passes the row's content width down
gains 48 trees and loses 54, so the width it passes is wrong in some of them.

## Probes and what each gains

Scratch changes on the combined base, none of them a fix and none kept in the
repository. Each column is one variant of the generator.

| Probe                              | Both additions, of 661 | Minimum only, of 126 | Percentages only, of 672 | Neither, of 168 |
| ---------------------------------- | ---------------------- | -------------------- | ------------------------ | --------------- |
| margin or padding in a sized box   | +368 -1                | 0                    | +448 -1                  | 0               |
| width or flex basis in a sized box | +153 -0                | +50 -0               | +191 -1                  | +50 -2          |
| both                               | +387 -1                | +50 -0               | +466 -2                  | +50 -2          |
| row walk percentages               | +48 -54                | 0                    | 0                        | 0               |

The probes lay a box out at its max-content width, never under its min-content
width or over the width offered, and then again at that width as a definite one.

## Order of the fixes

1. **Cyclic percentages in every box sized by its content.** Both rules, 387
   trees of 661 by probe.
   - How: the two passes the root has, for every box sized by its content. The
     flex basis of a column item must be measured at the final width too, which
     the probe does not do.
   - Risk: high. A second layout of a box can repeat at every depth, so the
     measurement cache has to answer it.
   - Legacy output: it changes fresh layouts. `ContentSizedPercentWidthUnresolved`
     (512) is the same rule for the root and is in the default errata, so sharing
     it needs no new bit and keeps legacy output.
   - Cost: a scan of the children of each box sized by its content, and one more
     layout where one of them has a percentage.
2. **Percentage base of a row's items in the min-content height walk.** Up to 48
   trees, not confirmed.
   - How: pass the row's real content width as the base of margins and padding,
     apart from the width each item is measured at.
   - Risk: medium. The walk has one value for both today.
   - Legacy output: the walk serves the automatic minimum, which
     `MinSizeUndefinedInsteadOfAuto` turns off in the default errata. It also
     serves content-sized rows, so check that path before deciding on a bit.
   - Cost: in the walk only.

## Trees from measurement reuse

Four trees with measured leaves, which this generator does not draw, so they are
in no count above.

| Seed   | What differs                                 | Where it belongs                                                                                                            |
| ------ | -------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| 71455  | text in a row 180 wide is cut and wraps      | the flex base size of a measured item is measured at the width offered, not at max-content; the same without the percentage |
| 135333 | image in a row 12 wide is 14 wide            | the same rule; `auto-minimum` fixes the heights of its parents, not the image                                               |
| 53102  | image with `height: 40%` shrinks its parents | a cyclic percentage height; `auto-minimum` fixes part                                                                       |
| 112670 | a box holding a wrapping column is 176 wide  | not grouped: the width of a wrapping column with measured text                                                              |

The first rule is
[css-flexbox-1 §9.2](https://www.w3.org/TR/css-flexbox-1/#algo-main-item), which
takes a `content` basis at max-content. Yoga offers the available width so that
text wraps. Changing it moves text in ordinary legacy layouts and needs its own
decision.

## What is left to count

- The 226 trees no branch and no probe explains. Their minimal trees show at
  least: a vertical percentage that leaves a box too tall or too short, a
  percentage flex basis beside padding, padding larger than `max-width`, and 21
  trees with no percentage at all. None of these has a count or a function yet.
- Why the row walk probe loses 54 trees.
- How much of the first fix the column flex basis adds.
- The legacy errata for both fixes: the probes ran with no errata only.

## Method

The generator and the Chromium driver are kept outside the repository. Each tree
is laid out with `PointScaleFactor` 0 and compared box by box within 0.1. A
reducer removes nodes and declarations while the tree still differs from
Chromium. A reduced tree can drift to another mechanism, so the counts come from
what each branch or probe turns into a match, not from the reduced shapes.
