# What depth limits do to history

> **Dated study.** Date: 2026-12-22. Base commits: `81b11008`, `c100850b` and
> `549755d0` of `integrate`, each with depth limits on top.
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

The figures are steps with a mismatch, with the seeds that have one in
parentheses. They are not the node differences of the prototype's harness, so
only the ratios between rows compare.

## Results on the final base

`549755d0`.

| Run    | flex    | grid    | grid lanes | extended | extended, clones |
| ------ | ------- | ------- | ---------- | -------- | ---------------- |
| plain  | 16 (10) | 15 (13) | 7 (6)      | 19 (7)   | 1 (1)            |
| limits | 7 (5)   | 7 (7)   | 5 (4)      | 5 (5)    | 0                |
| blind  | 7 (5)   | 7 (7)   | 4 (3)      | 5 (5)    | 0                |

`depth_steps`, a depth or z that differs although every box is bit equal, is 0 in
every run.

## Why the rest differs

Every seed that fails blind also fails plain. So do all but two of those that
fail with limits:

- **Shared with plain runs**, all of flex and grid: what the 2D engine does with
  its own history. A `--depth` run fails fewer seeds than a plain one. The likely
  reason, not traced, is that it marks leaves dirty that a plain run leaves
  clean: when one becomes a 3D leaf and when its limit changes.
- **Grid lanes seed 9185**, limits only: a result the 2D cache keeps. It passes
  when every node is marked dirty before each 3D layout. On `c100850b` one node
  at one layout was enough: a container with no measured leaf below it.
- **Extended seed 9367**, limits only: it also passes when every node is marked
  dirty before each 3D layout. The node was not traced.

The blind runs make the same calls and dirty the same leaves. With limits a model
also shrinks in width and height, so where the two differ they are not laying out
the same boxes.

One seed was a defect of the first implementation and is fixed. Extended seed
5108 differed with limits also when every node was marked dirty. The min-content
walk of the automatic minimum size measures a `display: contents` child, which
the pass that offers limits does not reach, so the child answered with the limit
it had when it last had a box. It is now offered nothing. The walk measures such
a child in a 2D layout too: its parent is then 80 wide where a `display: none`
child leaves it 10. That is the 2D engine's and is not changed here.

`depth_of_random_3d_leaves_lays_out_2d_as_a_host_would` checks on random trees
that a 3D layout gives the same 2D bits as `YGNodeCalculateLayout` in a host that
calls `YGNodeMarkDirty` on each leaf whose limit changed. It did not find that
defect while its trees left the automatic minimum size off. With it on, it fails
at seed 14 without the fix.

## On the first base

`81b11008`, where the engine alone still differed far more, so the groups are
larger. Mismatch steps; the extended pass also counts those of its clone
sessions, after the slash.

| Run                                                       | flex  | grid  | extended    |
| --------------------------------------------------------- | ----- | ----- | ----------- |
| plain                                                     | 16    | 15    | 326 / 48    |
| limits                                                    | 7     | 7     | 202 / 31    |
| blind                                                     | 7     | 7     | 204 / 31    |
| plain, pixel rounding off                                 | 102   | 157   | 303 / 60    |
| limits, pixel rounding off                                | 51    | 71    | 181 / 35    |
| blind, pixel rounding off                                 | 52    | 70    | 183 / 38    |
| mutant: a leaf not dirtied when its limit changes, limits | 6,177 | 7,562 | 3,237 / 493 |

- The limit adds nothing: limits and blind differ by at most 3 steps in every row.
- The increase the study saw does not show.
- Turning pixel rounding off raises the flex and grid counts here, where it cut
  the prototype's from 8,468 to 129.
- The mutant shows that the run detects a missing invalidation.

## Where to measure the depth

The same runs on `c100850b`, with the depth of a 3D leaf measured at the
unrounded size the 2D layout keeps in place of the size as laid out:
`depth_steps` is 3 in the flex pass, 3 in the grid pass and 0 in the extended
pass. With the size as laid out it is 0 in all of them, which is why the
[decision](../decisions/draft-depth-limits.md) takes that one.
