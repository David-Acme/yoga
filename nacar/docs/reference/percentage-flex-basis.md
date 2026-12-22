# Percentage flex bases

This depends on the `ContentSizedPercentWidthUnresolved` erratum of the
container. The default configuration sets it.

Without the erratum (for example `YGErrataNone`):

- A percentage `flex-basis` is resolved again in every layout, against the
  current size of the container.
- So is a `flex-basis` in points on an item with percentage padding.
- Any other `flex-basis` in points is stored and reused.

With the erratum, a stored flex basis is kept until the item is marked dirty,
also when the size of the container changes.

Tests: `tests/YGRelayoutTest.cpp`, `tests/generated/YGPercentageTest.cpp`.
