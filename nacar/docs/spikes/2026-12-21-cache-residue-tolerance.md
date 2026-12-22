# Can the cache compare the computed size exactly?

Verdict: no. The 0.0001 of the `StretchFit` and `FitContent` rules absorbs float
residue that fresh layouts depend on. Owner sizes can be compared exactly.

## Question

Every tolerance is a way for a live tree to differ from a fresh one. Can the two
rules that compare a request with the computed size of a leaf drop theirs?

## Method

Base `5c672834`, GCC Release. History oracle, 10000 seeds of 30 steps, and the
whole test suite, for one build with each form of the comparison. Owner sizes
are exact in all of them.

```sh
nacar_oracle_run --seeds 10000 --first 1 --steps 30 --magnitudes --per-seed [--grid]
nacar_oracle_run --pass extended --seeds 10000 --first 1 --steps 30
```

## Figures

Mismatch steps.

| Computed size compared                          |  Flex |  Grid | Extended | Tests  |
| ----------------------------------------------- | ----: | ----: | -------: | ------ |
| Base, owner sizes within 0.0001                 | 14281 | 14887 |     7256 | pass   |
| Exactly                                         | 13539 | 13979 |     7093 | 2 fail |
| Within 0.0001 for entries of the current layout | 13559 | 13994 |     7093 | pass   |
| Within 2 units in the last place                | 13560 | 13993 |     7100 | pass   |
| Within 4 units in the last place                | 13560 | 13996 |     7100 | pass   |
| **Within 0.0001**                               | 13560 | 13998 |     7100 | pass   |

Within 1 unit, one of the two tests fails.

## Why exact fails

| Test                                                                           | Rule         |  Requested |   Computed |
| ------------------------------------------------------------------------------ | ------------ | ---------: | ---------: |
| `YogaTest.remeasure_with_already_measured_value_smaller_but_still_float_equal` | `FitContent` | 83.9999924 |         84 |
| `YGFlexShrinkAllFrozen.issue_1651_measured_items_freeze_at_lower_bound`        | `StretchFit` | 10.0100021 | 10.0100002 |

The request is the computed size after float arithmetic. The first test counts
a second measurement. In the second, measuring again gives the residue to the
layout, and pixel rounding turns it into 10.02. A build that reuses nothing also
gives 10.02.

## Try again

If sizes are computed without residue, or there is a proven bound on it.
