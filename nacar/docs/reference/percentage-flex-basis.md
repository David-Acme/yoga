# Percentage flex bases

A flex basis is computed from the request that the container is laid out for. No
pass or layout reads a basis that an earlier one stored
([decision](../decisions/draft-flex-basis-from-the-request.md)).

| Main size of the request | `flex-basis` in points  | `flex-basis` in percent                                               |
| ------------------------ | ----------------------- | --------------------------------------------------------------------- |
| None                     | The item's contribution | The item's content                                                    |
| A limit                  | The style value         | The style value                                                       |
| Exact                    | The style value         | The style value if the main size is definite, else the item's content |

- **Contribution**
  ([css-flexbox-1 §9.9.1](https://www.w3.org/TR/css-flexbox-1/#intrinsic-main-sizes)):
  the size of the content, capped by the basis if the item cannot grow and
  floored by it if it cannot shrink. A column is sized from its items' bases, as
  in browsers, so there it is the basis. In a container whose style sets
  `max-content` the content is not capped.
- **`flex: <number>`** stands for a basis of `0%`
  ([§7.1.1](https://www.w3.org/TR/css-flexbox-1/#flex-common)), so it counts as
  the content where a percentage does. With web defaults it stands for `auto`,
  and with `WebFlexBasis` for `0px`.
- **Definite** ([§9.8](https://www.w3.org/TR/css-flexbox-1/#definite-sizes)): a
  width given to the container is definite. Its height is definite if the
  container is laid out at an exact height and, when it is an item of a column,
  it has its own height or basis or the column's height is definite.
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
  not, and `flex: <number>` stands for `0px`.

Tests: `tests/YGFlexBasisRequestTest.cpp`,
`tests/generated/YGFlexBasisDefiniteTest.cpp`, `tests/YGRelayoutTest.cpp`.
