# Rounding of measured text nodes

With a point scale factor, the size of a text node counts as a whole number of
pixels when it is the float nearest to a whole pixel. A size rounded in one
layout therefore keeps its value in later ones, also in a cached subtree and at
large scale factors.

Tests: `tests/YGRoundingMeasureFuncTest.cpp`.
