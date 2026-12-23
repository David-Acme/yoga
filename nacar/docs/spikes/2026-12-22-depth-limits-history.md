# What depth limits do to history

> **Dated study.** Date: 2026-12-22. Base commits: `81b11008`, `c100850b` and
> `a77e9684` of `integrate`, each with depth limits on top.
>
> **Still valid:** all of it.
>
> **Overtaken:** nothing yet.

The [depth axis study](2026-12-21-depth-axis.md#34-prototype-results-m) found that
a prototype with depth limits differed from a new tree more often than the same
trees without them (8,468 node differences against 6,377), and did not trace why.
This repeats the experiment with the oracle on the engine's own implementation.

## Method

`nacar_oracle_run`, 10,000 seeds of 30 steps per pass, each layout of the live
tree compared bit by bit with that of a new tree. Three modes:

- **plain**: no flag. The 2D engine alone.
- **limits**: `--depth`. Depth styles, a depth around the root, and 3D leaves that
  shrink as a whole to the depth they are offered.
- **blind**: `--depth-blind`. The same calls, with 3D leaves that ignore the depth.

The figures are steps with a mismatch. They are not the node differences of the
prototype's harness, so only the ratios between rows compare.

## Results on the final base

@@FINAL@@

`depth_steps`, a depth or z that differs although every box is bit equal, is 0 in
every run.

## Why the rest differs

@@GROUPS@@

The test `depth_of_random_3d_leaves_lays_out_2d_as_a_host_would` states the
reason for all of them: on 500 random trees a 3D layout gives the same 2D bits as
`YGNodeCalculateLayout` in a host that calls `YGNodeMarkDirty` on each leaf whose
limit changed. What differs from a new tree is what the 2D engine already does
with that history.

## On the first base

`81b11008`, where the engine alone still differed far more, so the groups are
larger. Mismatch steps; the extended pass also counts those of its clone
sessions, after the slash.

| Run                                        | flex  | grid  | extended    |
| ------------------------------------------ | ----- | ----- | ----------- |
| plain                                      | 16    | 15    | 326 / 48    |
| limits                                     | 7     | 7     | 202 / 31    |
| blind                                      | 7     | 7     | 204 / 31    |
| plain, pixel rounding off                  | 102   | 157   | 303 / 60    |
| limits, pixel rounding off                 | 51    | 71    | 181 / 35    |
| blind, pixel rounding off                  | 52    | 70    | 183 / 38    |
| mutant: a leaf not dirtied when its limit changes, limits | 6,177 | 7,562 | 3,237 / 493 |

- The limit adds nothing: limits and blind differ by at most 3 steps in every row.
- The increase the study saw does not show. A `--depth` run differs less often
  than a plain one, because it marks leaves dirty that a plain run leaves clean.
- Turning pixel rounding off does not remove the differences, unlike in the
  prototype.
- The mutant shows that the run detects a missing invalidation.

## Where to measure the depth

The same runs, `c100850b`, with the depth of a 3D leaf measured at the unrounded
size the 2D layout keeps in place of the size as laid out: `depth_steps` is 3 in
the flex pass, 3 in the grid pass and 0 in the extended pass. With the size as
laid out it is 0 in all of them, which is why the
[decision](../decisions/draft-depth-limits.md) takes that one.
