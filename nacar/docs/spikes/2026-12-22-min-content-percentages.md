# The auto-margin seeds, and percentages in a min-content width

> **Dated study.** Date: 2026-12-22. Figures are those of that time.
>
> **Still valid:** the three causes, their small trees, the rule for percentages
> and the other differences from Chromium listed at the end.
>
> **Overtaken:** nothing yet.

## Question

A second generator, whose trees have `auto` margins on physical edges, lays each
tree out live and fresh. What makes its 162 trees that differ on `81b11008`
differ, and which of them does no open branch fix?

## The three causes

2,000,000 trees. All 162 go away if every node is marked dirty before a layout,
so all are state a node keeps. None has all its differences within 0.0001.

| Group | Trees | Cause                                       | Fixed by                |
| ----- | ----- | ------------------------------------------- | ----------------------- |
| A     | 160   | baseline alignment reads an older result    | the `baseline` branch   |
| B     | 1     | a percentage padding in a min-content width | this study              |
| C     | 1     | the cached measurement of an absolute child | `auto-minimum`, by name |

Which switch makes a tree of group A equal a fresh one:

| Switch                                              | Trees             |
| --------------------------------------------------- | ----------------- |
| lay out for the baseline although the node is clean | 52                |
| turn the layout cache off                           | 94 (41 with grid) |
| only marking every node dirty, no single switch     | 10                |
| turn the measurement cache off                      | 4                 |

The branches, each on 2,000,000 trees:

| Branch                 | Cures       | Adds        |
| ---------------------- | ----------- | ----------- |
| `baseline`             | 160         | 0           |
| `auto-minimum`         | 24          | 21          |
| `nan-final`            | 1 (1645473) | 310938      |
| `limits-remeasure-38c` | 1 (1211080) | not counted |
| `config-changes`       | 0           | not counted |
| `core-refactor`        | 0           | not counted |

Group A is one commit: its parent leaves 106 trees and `c067464a`, which keeps a
node's baseline with the result it belongs to, leaves 2. Group C is tree 1085476,
an absolute child under a box with a ratio; which commit of `auto-minimum` covers
it, and whether it cures it or only moves the output, was not checked.

## Group B

A fit-content row wider than its space is at least its min-content width. The
walk that finds it resolved a descendant's percentage padding against the row's
_owner_ width, and the row's cache entry did not record that it had read it. With
web defaults and every erratum cleared:

```
n0 (margin 30, max-width 40, max-height 200)
  n1 (flex-basis 40)
    n2 (padding 10%)
```

Laid out at 50 x undefined and then at undefined x 300, `n2` stayed 10 x 2 where a
new tree has 0 x 0.

Two other places read a min-content width and dropped the same fact: the floor of
a fit-content wrapping row, and the contributions of a row's items under
`WebFlexBasis`. A generator of 2,000,000 small trees with percentage padding and
margins found 94 that differ on `81b11008`:

| Reader                                       | Trees |
| -------------------------------------------- | ----- |
| the fit-content row (`sizeFlexLine`)         | 13    |
| the wrapping row's floor                     | 58    |
| the contributions of the row's items         | 2     |
| the automatic minimum size                   | 0     |
| [the min-content memo](#the-memo), no reader | 21    |

### The two rules

- **Record the read** in the cache entry. Fresh output does not change.
- **Count the percentage as zero**, as
  [css-sizing-3 §5.2.1](https://www.w3.org/TR/css-sizing-3/#cyclic-percentage-contribution)
  says of a percentage of the size being found. Nothing then reads the owner
  width there.

Both take the auto-margin generator from 162 to 161 and add none. Chromium 159
decides between them: in 54 trees of rows, columns, nested and wrapping rows,
with a definite and an indefinite container, percentage padding and margin count
as zero in the min-content width, and resolve against the final width afterwards.
The second rule was taken
([decision](../decisions/draft-min-content-percentages.md)).

## The memo

The walk memoizes each container's min-content. It held the node's own padding,
so it was tied to the owner width, which it compared within 0.0001. A percentage
chain can leave an available width of 9.5e-07 in one layout and 0 in the next:
the memo answered for 0, and the flex line, which freezes an item on an exact
inequality, left it at its 40 px basis where a new tree shrinks it to 0.

With the rule above the memo can leave the padding out, as it already did for a
measured leaf, and a width then depends on nothing of the owner. A height still
depends on the content width its owner gives the node, and matches it exactly. On
the 2,000,000 small trees: 94 differ on the base, 10 with the rule alone (7 of
them new, the rule changing sizes so that they reach this case) and 0 with both.

## Verdict

Both changes are made. Retry the first rule only if a browser starts to resolve
a percentage padding in a min-content width.

## Differences from Chromium that this does not change

Found while writing the fixtures, the same before and after:

- A flex item's own percentage padding resolves against the container's
  available width, not the width the container ends with: a fit-content row of
  min-content 50 in a 30 px box is 56 wide.
- A `flex-basis` counts in the width of a row sized to fit its content, where
  Chromium takes the content's width.
- A line with room to spare shrinks no item, so none takes its automatic
  minimum: a `flex-basis` below the item's min-content stays.
- With `FlexFromClampedFlexBasis` set, as in the default configuration, an item
  with a `max-width` shrinks from its clamped basis by less than its share.
