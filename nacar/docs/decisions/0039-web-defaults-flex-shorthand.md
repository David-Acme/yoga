# 0039. `flex` gives a 0% basis under web defaults

Status: Accepted, 2026-12-22 (auditor).

## Context

Under `UseWebDefaults`, `flex: 1` got an `auto` basis, so each item started at
the width of its content. CSS gives the shorthand the basis `0%`
([css-flexbox-1 §7.1.1](https://www.w3.org/TR/css-flexbox-1/#flex-common)). In a
300px row with items holding 100px and 20px, Chromium lays them out 150px and
150px, and the `auto` basis gave 190px and 110px
([react/yoga#1523](https://github.com/react/yoga/issues/1523)).

[Decision 0026](0026-flex-basis-from-the-request.md) let `flex: <number>` stand
for `0%`, except with web defaults or `WebFlexBasis`.

## Options considered

Figures are random trees under web defaults that Chromium 159 lays out the same,
out of 4000, without and with `WebFlexBasis`. The trees use `flex: 1 1 0%` and
its multiples in rows and columns.

- **Keep `auto`.** 2197 and 2197 (54.9%). Lost: it is not CSS. Reopen if users
  of web defaults need content-based sizes without setting `flex-basis: auto`.
- **0 points,** as `WebFlexBasis` does without web defaults. 45.4% without
  `WebFlexBasis`, 57.9% with it. Lost: in a column sized to fit its content the
  items collapse, where CSS sizes them by content. Do not reopen.
- **`0%`.** 2880 (72.0%) and 2900 (72.5%). Chosen.

The trees that still differ were not analysed. The longhand form `0%` differs on
the same number of them.

## Decision

Under web defaults the shorthand basis is `0%`, also with `WebFlexBasis`. This
replaces the web-defaults exception of decision 0026 for `flex: <number>`.

The erratum `FlexShorthandAutoBasisUnderWebDefaults` (bit 13) restores `auto`.
It is part of `Classic` and `All` and not of the default set, as the
[errata policy](0003-errata-policy.md) says.

## Consequences

- Fresh layouts under web defaults that use `flex` without a basis change.
- Layouts without web defaults do not.
- A `flex` value of zero or less still has the basis `auto`, where CSS
  `flex: 0` has `0%`.

## Confirmation

`tests/YGWebDefaultsFlexShorthandTest.cpp` checks both sides of the erratum and
the Chromium results. `tests/generated/YGWebDefaultsFlexBasisTest.cpp` records
Chromium's layout of the longhand form. [Reference](../reference/flex-shorthand.md).

## Sources

- [css-flexbox-1, the `flex` property](https://www.w3.org/TR/css-flexbox-1/#flex-property)
- [react/yoga#1523](https://github.com/react/yoga/issues/1523)
