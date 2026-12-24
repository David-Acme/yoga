# Laying out only the children that changed

> **Dated study.** Date: 2026-12-22. Base commit: `27af0062`.
>
> **Still valid:** all of it.
>
> **Overtaken:** nothing yet.
>
> The prototype, its tests and `nacar-bench-relayout` are not in the repository.
> The plan to merge it in steps is in the [roadmap](../plans/2026-12-21-roadmap.md).

## Question

One child of a container with many children changes. Can the engine lay the
container out again without taking every other child through all the steps, and
give exactly the same bits? This is design D of
[fewer visits](2026-12-21-fewer-visits.md#recommended-work-in-order).

## Verdict

Yes, for a container with one line, no flexible children where there is an exact
main size, and an exact cross size. A relayout of 10,000 rows costs 64 to 81%
fewer instructions, and every check against the base gives equal bits. It is
**not ready to merge as it is**: a first layout costs up to 1.3% more
instructions, and captured screens up to 1.8% more. Those screens have few long
containers, so they pay and do not gain.

The target of 0.1 ms for a flat tree is not met. More than half of what is left
is pixel rounding.

## Design

The prototype keeps one loop over the children and makes it light. A clean child
is moved, not laid out. A child that changed goes through the ordinary steps, one
at a time. All float sums are added in the order of the ordinary pass.

A clean child keeps its last result when all of this holds.

- The container is asked the same as when it last visited its children: the same
  width and owner width, bit for bit. In a column the height may differ.
- Nothing visited the child since. The generation of the child equals the
  generation in which the container last laid its children out.
- No cached measurement was dropped, so each lookup finds the entry it found then.
- The measured main size is the flex basis, bit for bit, and it is the size of
  the final layout. So the child did not flex.
- The child has no `order`, percentage main size, `max-content` size, aspect
  ratio, relative offset or percentage margin.
- If the height of the column differs, the basis comes from a height in points or
  from a cached measurement that answers the new question. A child that can both
  grow and shrink does not qualify: the only flexible item of a column with an
  exact height has a basis of zero.

The container qualifies when it has one line, left-to-right direction, a main
axis that is not reversed, an exact cross size, no baseline alignment, no
`display: contents` child and no event subscriber. With an exact main size no
child may flex or have an auto margin, and the content starts at the main start.
Without one, the container has no minimum or maximum main size and no percentage
gap, and a scroll container that is asked to fit is refused.

What is stored: the generation of the last visit (4 bytes in padding of `Node`),
why the node is dirty (itself, or only its children), whether a measurement was
dropped, whether the last layout request is stale, and the unrounded position (8
bytes). `LayoutResults` grows from 396 to 400 bytes. `Node` stays at 664.

## Figures

Instructions under cachegrind, GCC, Release. `nacar-bench-relayout`, 10,000 rows.

| List                  | Change          |       Base |  Prototype | Change |
| --------------------- | --------------- | ---------: | ---------: | -----: |
| `flat`, column        | first row       | 24,153,611 |  6,055,003 | -74.9% |
| `flat`                | middle row      | 24,153,688 |  6,110,080 | -74.7% |
| `flat`                | last row        | 24,153,648 |  6,165,001 | -74.5% |
| `flat`                | row inserted    | 24,161,494 |  6,116,100 | -74.7% |
| `flat`                | row removed     | 24,211,182 |  6,222,412 | -74.3% |
| `row`                 | middle row      | 24,483,762 |  6,540,209 | -73.3% |
| `fixed`, exact height | middle row      | 25,763,771 |  6,450,090 | -75.0% |
| `scroll`              | middle row      | 30,545,392 | 11,057,173 | -63.8% |
| `text`, in a scroll   | middle row      | 56,553,927 | 10,697,913 | -81.1% |
| `cards`, in a scroll  | card, same size | 37,866,175 | 17,558,559 | -53.6% |
| `cards`               | card resized    | 75,582,991 | 77,138,208 |  +2.1% |
| `flat`                | tree built      |  8,691,697 |  8,941,701 |  +2.9% |
| `flat`                | all rows dirty  |  3,220,431 |  3,230,416 |  +0.3% |

The `row`, `fixed`, `cards`, first, last and dirty rows were measured one commit
before the last one, which changed only insertion, removal and the margin flags.

Flat, middle row, by part: rounding takes 3.39 million instructions before and
after. The rest falls from about 20.8 to 2.7 million.

The [45 scenarios](../reference/benchmark.md#scenarios) and the captures:

| Scenario                           | Change           |
| ---------------------------------- | ---------------- |
| `flat`, one leaf                   | -73.9% to -74.7% |
| `nested`, one leaf resized         | -1.9% to +1.2%   |
| `text`, one leaf resized           | -2.7% to -5.8%   |
| First layout, `flat`               | +0.6%            |
| First layout, `nested`             | +1.2% to +1.3%   |
| First layout, `text`               | -3.3% to -3.9%   |
| Captures as captured, first layout | +0.4% to +1.7%   |
| Captures as captured, relayouts    | -1.3% to +1.8%   |

The gain on `text` comes from a flag for percentage margins, which saves a scan
of nine edges in every cache lookup. It does not need the rest of the design.

Removing the pass from the build removes about 0.35% of the 1.3% on `nested`. The
rest comes from the node state, the unrounded position and other inlining. These
were not told apart.

Resized cards do not gain because each card is measured again within the new
height of the list. That needs the
[record of whether a result depends on height](../plans/2026-12-21-layout-core-refactor.md).

## Designs that lost

Measured on the flat list, middle row, at `-O3`, without rounding. Only the first
row of the table is a correct engine; the others are floors.

| Design                                                      | Instructions |
| ----------------------------------------------------------- | -----------: |
| Light loop that checks each child                           |    2,139,471 |
| Light loop with one stored flag instead of the checks       |      964,457 |
| Stored running sums up to the first changed child           |      834,472 |
| Container summary that skips the children before the change |      539,550 |

- **Running sums** save little over a stored flag, because every child still gets
  `hasNewLayout`. They cost 4 bytes per node, and a sum cannot be found again from
  a position: the margin is already in it.
- **A summary** can skip the children before the first change only if those
  children stop reporting a new layout. That changes a public contract. The
  children after the change have to move in any design.
- **Finding the changed child without a walk** was not built. It saves nothing
  while each child gets `hasNewLayout`.

The next step for speed is the stored flag, not the sums.

## Other engines

Only what adds to [fewer visits](2026-12-21-fewer-visits.md).

- **Gecko** keeps the lines of a block and slides each clean line by the change
  before it
  ([`nsBlockFrame.cpp:4244-4253`](https://github.com/mozilla-firefox/firefox/blob/58d2c916b7bc1944b9cf34f0d74ce909fbe73e65/layout/generic/nsBlockFrame.cpp#L4244-L4253)).
  It still walks all lines. Its units are integers, so adding a difference is
  exact. With floats it is not, so we add the sums again.
- **Blink** has a pass that reuses the fragments of the children
  ([`simplified_layout_algorithm.cc:219-255`](https://github.com/chromium/chromium/blob/24617a8745f6ee4e803ae3daf442f9a4a916aaf5/third_party/blink/renderer/core/layout/simplified_layout_algorithm.cc#L219-L255)).
  It also visits each child, and gives up for a full layout when a child fails.
- **Flutter** calls layout on every child of a flex container
  ([`flex.dart:1211`](https://github.com/flutter/flutter/blob/eca4cad8/packages/flutter/lib/src/rendering/flex.dart#L1211)),
  and a clean child returns at once.
- **Servo and Taffy**: a search of their flex files found no path for clean
  siblings beyond the cache of each child.

None of the code read here skips the walk over the children of a flex container.

## Checks

- Determinism hashes, 2D and depth, with GCC and clang: equal to the recorded
  ones. With every Classic erratum forced: equal to the base.
- Oracle, 10,000 seeds, 30 steps, flex and grid: every seed equal to the base. The
  extended pass has the same counts and fingerprint.
- The test suite, GCC Debug. One allocation test changed: a relayout after one
  child of a long list allocates nothing, where it allocated one buffer.
- A fuzzer that compares all public results with the base after each step: 48,000
  histories, half of them lists in a scroll container, none different. It is not
  in the repository. 6,000 more under clang with ASan and UBSan were clean and equal.

The fuzzer found these faults in earlier versions of the prototype. Each has a
test in `tests/ChangedChildrenTest.cpp`, except the last.

- A partial sum was left behind when the pass gave up after some children.
- A scroll container that is asked to fit takes another limit.
- The only flexible item of a column has a basis of zero.
- A container laid out twice in one calculation has children whose position is
  not rounded yet.

Each condition was removed in turn, 62 changes in all. The fuzzer, with up to
40,000 seeds for each of its two kinds of tree, and the relayout tests noticed 40.
The other 22 conditions are either redundant or not covered, and which one is not
known. Among them are aspect ratio, percentage margins, `max-content` sizes,
minimum and maximum heights, reversed axes, `WebFlexBasis` and the
`StretchFlexBasis` erratum. Each needs a test of its own, or a reason to go,
before a merge.

One defect of the base showed up, and the prototype keeps it: when a child can
both grow and shrink, a relayout reports `hadOverflow` for a root that a new tree
does not report.

## Commands

```sh
valgrind --tool=cachegrind --cache-sim=no --instr-at-start=no \
  <build>/nacar/bench/nacar-bench-relayout <shape> 10000 <operation>
python3 nacar/bench/run_scenarios.py scenarios --bench <nacar-bench> --repeat 2 --out <dir>
python3 nacar/bench/run_scenarios.py compare --base <base dir> --head <head dir> --margin-percent 0.1
```

## Try again

- To merge it: when first layouts and captures are back within 0.1%, and cycles on
  hardware agree with the instructions.
- To reach 0.1 ms: when rounding handles only the children that moved, and one
  flag per child replaces the checks.
- To skip children before the change: only if `hasNewLayout` may stay false on a
  child that did not move.
