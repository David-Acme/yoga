# 0026. A flex basis comes from the request, never from an earlier pass

Status: Accepted, 2026-12-22 (auditor).
[A draft](draft-web-defaults-flex-shorthand.md) proposes to change
`flex: <number>` under web defaults.

## Context

A node stored the flex basis that its container computed, and later passes and
layouts read it back. It could be the item's content, measured by a pass with no
main size, or a percentage of an older container size. So a live tree differed
from a fresh one
([react/yoga#2019](https://github.com/react/yoga/issues/2019),
[react/yoga#2020](https://github.com/react/yoga/pull/2020)). The oracle found
this far more often than any other history dependence.

It also hid differences from CSS. A column sized to fit its content resolved
a percentage basis against a height that CSS treats as indefinite
([css-flexbox-1 §9.8](https://www.w3.org/TR/css-flexbox-1/#definite-sizes)), and
`flex: <number>` stood for a basis of `0px` where CSS has `0%`
([§7.1.1](https://www.w3.org/TR/css-flexbox-1/#flex-common)). Where a percentage
basis did not resolve in a column, the item's `height` was the basis, which is
what `auto` means and CSS gives to `content`
([§7.2.3](https://www.w3.org/TR/css-flexbox-1/#flex-basis-property)).

## Options considered

Figures are oracle mismatch steps over 10000 seeds of 30 steps, flex and grid.
`integrate` had 14281 and 14887 when the first two were measured.

- **Keep the stored value and compute what a fresh tree would have stored**, by
  recording which requests of a layout the cache answered. 3895 and 4878. Lost:
  it changed a fresh layout, it walked a chain of nodes a quadratic number of
  times, and it assumed that a first layout never reads a cached result, which
  is false. The [study](../spikes/2026-12-22-flex-basis-across-layouts.md) has
  the trees. Do not reopen.
- **Remember that a basis was measured, and measure it again**
  ([react/yoga#2020](https://github.com/react/yoga/pull/2020)). 8599 and 9758.
  Lost: the flag says how a value was made, not which passes a layout skipped. A
  narrower form, 4100 and 5116, broke a column around an empty item with a basis
  of `89px`. Do not reopen.
- **Treat the height of a column sized to fit as indefinite.** Lost: four tests
  that come from Chrome fail (`flex_grow_root_minimized`,
  `flex_grow_within_constrained_max_column`, `flex_root_ignored` and
  `percent_height_of_item_in_auto_height_column`). Reopen with a reading of
  those trees that Chrome confirms.
- **Leave a container with no main size as it was**, so that a length basis is
  the style value there. Lost: a row of 120 holding items of 100 and 20, the
  first with a basis of 30, gave 100 and 20, which Chrome gives under no
  setting. Do not reopen.
- **Keep the stored value within one layout under `WebFlexBasis`.** Lost: a pass
  with no main size stored the item's contribution, and a later definite pass
  used it as the flex base size. An item with a basis of 118 grew to 194.5 in a
  row of 101.5. Do not reopen.
- **Keep `auto` for an unresolved percentage basis of a column,** so that the
  item's `height` is its basis. Measured on 8000 random flex trees against
  Chrome 159, without errata and with the default ones: 6536 and 6336 match,
  against 7257 and 7037 with `content`. With `0%` standing for
  `flex: <number>`, this rule alone made several hundred trees that `integrate`
  had right wrong. Do not reopen.
- **Delete the clearing of percentage bases** that the `max-content` code does.
  Lost: under the erratum, which keeps stored values, an item is then 100 wide
  instead of 60. It runs under that erratum only.
- **Key every cached result of a node with items on the definiteness of its
  height.** Lost: results measured for the min-content size stop matching, 215%
  more instructions on a tree of text leaves. The key holds it only where a
  result read it.
- **Find the definiteness in another way, to cost less:** a fast path first, one
  comparison for both bits of a cached result, the function never inlined, the
  one it calls always inlined, or the byte built once per request. Lost: none
  saves more than 0.2% of instructions on a tree of 200 nodes, and each costs
  more on another tree. The cost is in what the rule needs, a definiteness found
  on each request and stored with each result. Reopen with a form that needs
  neither.

## Decision

A flex basis is computed from the request that its container is laid out for.

- **No main size:** an item with a length basis counts its contribution, the
  size of its content, capped by the basis if it cannot grow and floored by it
  if it cannot shrink
  ([§9.9.1](https://www.w3.org/TR/css-flexbox-1/#intrinsic-main-sizes)). A
  column is sized from its items' bases, as in browsers.
- **A limit on the main size:** the style value.
- **An exact main size:** a length is the style value. A percentage is the style
  value if the main size is definite, else the content. `flex: <number>` stands
  for `0%`, except with web defaults or `WebFlexBasis`.

In a column, a percentage basis that does not resolve stands for the item's
content, and its `height` then does not make its main size definite either. A row
still takes the item's `width`, which is what browsers count in the row's size.

The definiteness follows §9.8 whatever `PercentHeightAgainstIndefiniteOwner`
says: a column item's height is definite only where its owner's is. A cached
result of a node records it where the result depends on it.

The old rules stay behind the erratum `FlexBasisKeptBetweenPasses` (bit 24),
which only `Classic` and `All` have.

## Consequences

- Against `integrate` `a40d0dbd`: flex mismatch steps and seeds go from 12180 /
  2929 to 1606 / 812, grid from 12022 / 2984 to 1804 / 930 and extended from
  4159 / 1266 to 643 / 407.
- Fresh layouts change. A percentage basis in a column sized to fit, and
  `flex: <number>` there, take the content into account.
- With the erratum `ContentSizedPercentWidthUnresolved` and without the new one,
  a flex basis is no longer kept from layout to layout.
- `LayoutResults` gets one one-bit field, and the two flags of a cached result
  become one byte. `LayoutResults`, `Node` and `Style` keep their sizes.
- Instructions: see [changes from upstream](../changes-from-upstream.md).

## Confirmation

- `nacar/oracle/test/FlexBasisHistoryTest.cpp`, chains of boxes laid out at up
  to three sizes in every order and compared bit for bit with a fresh tree.
  `tests/YGFlexBasisRequestTest.cpp` runs a short version of it.
- `tests/generated/YGFlexBasisDefiniteTest.cpp`, from Chrome.
- The oracle ratchets `nacar/oracle/*-baseline.txt` and the determinism hashes.
