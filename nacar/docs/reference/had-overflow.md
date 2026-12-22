# Flex line overflow and float rounding

`YGNodeLayoutGetHadOverflow` does not report a flex line whose items fit but
whose float sum exceeds the line by rounding.

A line with slightly negative free space is checked again: the items' final
sizes, margins and gaps are summed in double. A deficit of at most one float
step per item plus one triggers the check, and only an excess over one step is
reported. A larger deficit is always reported.

Tests: `tests/YGHadOverflowTest.cpp`.
