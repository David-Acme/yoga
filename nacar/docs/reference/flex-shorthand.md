# The `flex` shorthand

A node with a positive `flex` value, and a `flex-basis` that is unset or `auto`,
gets this basis:

| Configuration                                                  | Basis    |
| -------------------------------------------------------------- | -------- |
| Default                                                        | `0%`     |
| `UseWebDefaults`                                               | `0%`     |
| `WebFlexBasis`, without web defaults                           | 0 points |
| `FlexBasisKeptBetweenPasses`, with or without web defaults     | 0 points |
| `UseWebDefaults` with `FlexShorthandAutoBasisUnderWebDefaults` | `auto`   |

The last row wins over the others. `Classic` and `All` have both errata, so
under web defaults they give `auto`.

CSS gives `flex: 1` the value `1 1 0%`
([css-flexbox-1 §7.1.1](https://www.w3.org/TR/css-flexbox-1/#flex-common)).
What `0%` counts as depends on the container's main size: see
[percentage flex bases](percentage-flex-basis.md).

A `flex` value of zero or less is not covered: under web defaults it keeps the
`auto` basis, where CSS `flex: 0` has `0%`.

Tests: `tests/YGWebDefaultsFlexShorthandTest.cpp`.
`tests/generated/YGWebDefaultsFlexBasisTest.cpp` records what Chromium does with
the longhand form. The reasons are in
[the decision](../decisions/draft-web-defaults-flex-shorthand.md).
