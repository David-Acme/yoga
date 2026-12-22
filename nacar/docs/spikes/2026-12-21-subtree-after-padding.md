# A cached node keeps its subtree after its padding changed

> **Dated study.** Date: 2026-12-21. Figures are those of that time.
>
> **Still valid:** the case is a separate defect in sizing. It is not fixed.

Question: after [the edge fix](../reference/layout-edges.md), do random
histories still end in a layout that differs from a fresh tree?

Base: `1959db36`. The same histories fail with and without the edge fix.

## Command

Build a row root with padding 20% and margin 30%; inside it a column with height
200 and margin 20%; inside that a row box 40x40 with padding 40% and
`flex-grow: 1`; inside that a leaf 100x40 with padding 40% and `flex-grow: 1`.
Lay out at width 69, then at width 40. Compare with a fresh tree laid out once
at width 40.

## Figures

|            | column width | box padding | leaf padding |
| ---------- | ------------ | ----------- | ------------ |
| live tree  | 40           | 16          | 3.2          |
| fresh tree | 0            | 0           | 16           |

In 300,000 random histories of three to six nodes, 2844 end with a size or
position that differs from a fresh tree. The `flex-basis-refresh` (`35304d2b`)
and `cache-gaps` (`e6aee9a4`) branches do not fix the case above.

## Verdict

A separate defect in sizing, outside the edge values. Not analysed further.

## When to try again

After `flex-basis-refresh` and `cache-gaps` are merged: run the case again, then
trace which cache answers the column's layout.
