# The engine against upstream (2026-12-22)

> **Dated study.** Upstream is `b38f9324` (2026-12-10), the commit this fork
> started from. Head is `81b11008` on `integrate`, 565 commits later. The figures are
> overtaken by [a later run of one command](2026-12-23-upstream-report.md), which
> also explains the differences; the cycles here are of a later commit. What changed
> and why is in [changes from upstream](../changes-from-upstream.md).

## Question

Each change was measured against the commit before it. What do they add up to?

## Speed

`nacar/bench/Scenarios.cpp` of head, built against each engine with the same
flags (GCC 16, `-O2`, x86-64), under cachegrind. The figures are instructions
inside the layout call.

Of 103 scenarios, 102 take fewer. The geometric mean of all of them is 29%
fewer, and 31% without the one that takes more.

| Operation                        | Rows | Median | Best | Worst |
| -------------------------------- | ---: | -----: | ---: | ----: |
| First layout of a tree           |   18 |   -16% | -20% |   -4% |
| One leaf changes its style       |   15 |   -32% | -83% |   -6% |
| One leaf changes its size        |   15 |   -26% | -43% |   -6% |
| One leaf changes in a clone      |   18 |   -19% | -24% |   -5% |
| The root changes its size        |   15 |   -24% | -94% |   -4% |
| Nothing changed                  |   15 |   -26% | -26% |  -22% |
| Growing list, whole pixels       |    3 |   -61% | -62% |  -53% |
| Growing list, fractional factors |    3 |   -44% | -45% |  -40% |

`percent-200-owner-noise` goes from 1,014 instructions to 16,619. The owner's
size moves by less than the tolerance of upstream's cache, which answers with the
result for the other size. Head computes the exact one, by
[decision](../decisions/0031-containers-exact-sizes.md). `CacheReusesNearbySizes` brings the old answer
back.

## Time

Added later the same day, with `a2b13787` as head: 99 commits further, with the hot
functions [flattened](../decisions/0038-inline-shape.md). Core cycles per node on
one core of a Ryzen 7 5825U with other builds frozen. Each engine was linked in 14
different orders, so that a lucky placement of the code does not decide the result, and
the two took turns. The last column is two standard errors of the change in cycles.

| Scenario                | Upstream |  Head | Cycles | Instructions | Error |
| ----------------------- | -------: | ----: | -----: | -----------: | ----: |
| list, 2000, first       |    1,311 | 1,096 |   -16% |         -19% |  1.4% |
| flat, 2000, first       |    1,062 |   841 |   -21% |         -21% |  2.4% |
| nested, 2000, first     |    2,916 | 2,483 |   -15% |         -19% |  0.9% |
| text, 2000, first       |    7,253 | 5,685 |   -22% |         -21% |  1.0% |
| flat, 2000, one leaf    |      712 |   478 |   -33% |         -34% |  1.6% |
| nested, 2000, one leaf  |      410 |   251 |   -39% |         -45% |  0.8% |
| text, 2000, one leaf    |      721 |   487 |   -32% |         -32% |  1.2% |
| text, 2000, root's size |    6,967 | 5,060 |   -27% |         -27% |  1.3% |

Time follows the instructions within a few points. Where it falls short, in
nested and list trees, the rest is likely time spent waiting for memory, which this
run did not separate.

## Results

| Check                                                             |       Upstream |          Head |
| ----------------------------------------------------------------- | -------------: | ------------: |
| Random flex trees that match Chrome 159, of 8,000, `YGErrataNone` |  5,830 (72.9%) | 7,267 (90.8%) |
| Random flex histories with a layout unlike a new tree, of 40,000  | 12,940 (32.4%) |  1,091 (2.7%) |
| The same with the default errata                                  | 14,791 (37.0%) |  1,115 (2.8%) |
| Random grid histories, of 40,000                                  |  9,322 (23.3%) |    996 (2.5%) |
| The same with the default errata                                  |  9,819 (24.5%) |  1,024 (2.6%) |

A history is a tree of 3 to 9 nodes, eight layouts, and one change of a style or of
the owner's size before each layout after the first. It counts if any result of any
layout has other bits than the same styles on a new tree. So it includes
differences in the last bit. The program that draws them is not in the repository;
`nacar/oracle/test/ReuseRandomTest.cpp` draws similar ones.

## Memory

| Type            | Upstream | Head |
| --------------- | -------: | ---: |
| `Node`          |      688 |  680 |
| `Style`         |      160 |  176 |
| `LayoutResults` |      396 |  412 |
| `Config`        |       48 |   64 |

Bytes, x86-64. `Node` holds a style and a layout, and is smaller because data that
few nodes use moved to a [separate block](../reference/node-storage.md).

## Not measured

- Cycles of the other 95 scenarios, and cache misses on their own.
- Clang and MSVC.
- Memory of a built tree beyond the types above.
