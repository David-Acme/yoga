# Percentage flex bases

A flex basis is computed from the request that the container is laid out for. No
pass or layout reads a basis that an earlier one stored
([decision](../decisions/0026-flex-basis-from-the-request.md)).

| Main size of the request | `flex-basis` in points  | `flex-basis` in percent, column                                    | `flex-basis` in percent, row |
| ------------------------ | ----------------------- | ------------------------------------------------------------------ | ---------------------------- |
| None                     | The item's contribution | The item's content                                                 | As `auto`                    |
| A limit                  | The style value         | The item's content                                                 | The style value              |
| Exact                    | The style value         | The style value if the height is definite, else the item's content | The style value              |

- **Contribution**
  ([css-flexbox-1 §9.9.1](https://www.w3.org/TR/css-flexbox-1/#intrinsic-main-sizes)):
  the size of the content, capped by the basis if the item cannot grow and
  floored by it if it cannot shrink. A column is sized from its items' bases, as
  in browsers, so there it is the basis. In a container whose style sets
  `max-content` the content is not capped.
- **The content of a column item** is what the item holds: its `height` is not
  it ([§7.2.3](https://www.w3.org/TR/css-flexbox-1/#flex-basis-property)). Where
  the column's height is indefinite, that `height` does not make the item's main
  size definite either, so percentages in the item do not resolve against it.
  `PercentHeightAgainstIndefiniteOwner` still resolves them. A row counts the
  item's `width` where its percentage basis does not resolve, as `auto` would.
- **`flex: <number>`** stands for a basis of `0%`
  ([§7.1.1](https://www.w3.org/TR/css-flexbox-1/#flex-common)), so it counts as
  the content where a percentage does. With `WebFlexBasis` it stands for `0px`,
  except under web defaults: see [the `flex` shorthand](flex-shorthand.md).
- **Definite** ([§9.8](https://www.w3.org/TR/css-flexbox-1/#definite-sizes)): a
  width given to the container is definite. Its height is definite if the
  container is laid out at an exact height and, when it is a flex item of a
  column, it has its own height or basis or the column's height is definite. An
  item of a grid container (`grid`, or `grid-lanes` with its experimental feature
  on) is no item of a column, whatever the container's `flex-direction`: its
  height is its own or that of its area
  ([css-grid-1 §11](https://www.w3.org/TR/css-grid-1/#layout-algorithm)).
  `PercentHeightAgainstIndefiniteOwner` changes how percentage heights resolve,
  not this.

With the erratum `FlexBasisKeptBetweenPasses`, which `Classic` and `All` have, a
container keeps the basis a pass stored:

- A pass with no main size stores the item's content, and later passes keep it.
- With `ContentSizedPercentWidthUnresolved` too, it is kept until the item is
  marked dirty, also when the container's size changes. Without it, a percentage
  basis, and a length basis of an item with percentage padding, are resolved
  again in every layout.
- A percentage basis of a column resolves against the height given, definite or
  not. One that does not resolve takes the item's `height`, and `flex: <number>`
  stands for `0px`.

Tests: `tests/YGFlexBasisRequestTest.cpp`,
`tests/generated/YGFlexBasisDefiniteTest.cpp`, `tests/YGRelayoutTest.cpp` and
`nacar/oracle/test/FlexBasisHistoryTest.cpp`.
