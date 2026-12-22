# Index arguments of the C API

An index out of range is a fatal error (`std::logic_error`), not undefined
behaviour:

- `YGNodeInsertChild` accepts an index up to the child count.
- `YGNodeSwapChild` accepts an index below the child count.
- The indexed `YGNodeStyleSetGridTemplate*` and `YGNodeStyleSetGridAuto*`
  setters accept an index below the current track count.

Tests: `tests/YGNodeChildTest.cpp`, `tests/YGGridTrackIndexTest.cpp`.
