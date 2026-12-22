# Cost of resolving the item's direction for auto margins

> **Dated study.** Date: 2026-12-21. Figures are those of that time.
>
> **Still valid:** rarely used code inside `calculateLayoutImpl` changes its
> cost on paths that never run it.
>
> **Overtaken:** the zero result against `1959db36` did not survive the merge of
> `5c672834`. What the engine does is in the
> [auto margins reference](../reference/auto-margins.md).

## Question

Why did layouts without auto margins cost more after the direction fix, and
what removes the cost?

Base commit: `1959db36`. Measured with
`nacar/bench/run_scenarios.py scenarios` and `compare --margin-percent 0.1`,
Clang Release.

## Figures

| Change                                        | Scenarios over 0.1% | Worst delta |
| --------------------------------------------- | ------------------: | ----------: |
| Direction resolved for every item             |            36 of 45 |      +3.09% |
| Resolved only for items with an auto margin   |            11 of 45 |      +0.54% |
| Same, new bit after the last `Style` bitfield |             7 of 45 |      +0.25% |
| Same, line-level test in `justifyMainAxis`    |             3 of 45 |      +0.22% |
| Same, cross-axis offset in `FlexLine.cpp`     |             0 of 45 |       0.00% |

The last step did not depend on executed instructions. The cross-axis block
never ran in the nested scenarios. Its code still changed the register
allocation of `calculateLayoutImpl`.

Three other shapes of the cross-axis block, kept inside `calculateLayoutImpl`,
did not reach the limit on the nested scenarios: reading the style's direction
inline (+0.26%), two flags before the branch chain (+0.32%) and a guarded block
(+0.34%).

## After merging `5c672834`

The same code then cost up to +0.34% on nested trees, with 9 of 45 scenarios
over the limit. Flat and text trees got faster. The figures against `58443809`
are the same.

Only the source of `CalculateLayout.cpp` mattered: with it as on `5c672834`,
nested trees cost -0.07%. One change at a time, `nested-200 full`:

| Change                                    |  Delta |
| ----------------------------------------- | -----: |
| The cross-axis offset                     | -0.05% |
| One stretch test in the second flex pass  | +0.26% |
| The last stretch test                     | +0.47% |
| The direction lookup in `justifyMainAxis` | +0.33% |

Sixteen forms of the stretch test and of `justifyMainAxis` cost +0.33% to
+1.36% on the same scenario. Marking `justifyMainAxis` as not inline cost
+1.9%.

## Verdict

Keep per-item work behind a test of the style, and keep rarely used branches
out of `calculateLayoutImpl`.

## Condition to try again

A split of `calculateLayoutImpl`, or one margin resolution for each item, in
the item's direction, before the passes.
