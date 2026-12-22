# Allocations under MSVC's debug standard library

> **Dated study.** Date: 2026-12-21. Base commit: `1959db36`, then
> [`5c672834`](#merge-with-5c672834) and, on 2026-12-22,
> [`7a01af0d`](#merge-with-7a01af0d).
>
> **Still valid:** the causes and the iterator designs.
>
> **Overtaken:** by the later sections, both attributes of
> [inlining](#inlining) and the earlier stack figures. Current facts are in
> [layout algorithm](../reference/layout-algorithm.md#allocations). The decision
> is [record 0014](../decisions/0014-child-walks-without-containers.md).

## Question

Why does a layout allocate under MSVC Debug, and how can the children be walked
without it, at no instruction cost on the other builds?

## MSVC's debug proxies

On `1d467184` and on `1959db36`, the fork's CI failed the same 12 tests in the
MSVC Debug jobs, on x64 and arm64: eleven allocation tests and one lifecycle
leak test (run 50846662908: 12 of 1,716). Release passed.

In microsoft/STL, `_ITERATOR_DEBUG_LEVEL` 0 uses an empty `_Container_base0`
(`stl/inc/xmemory`). Above 0, a container allocates a proxy when it is built,
even when it stays empty: `vector()` (`stl/inc/vector`), `forward_list()`
(`stl/inc/forward_list`) and `basic_string()` (`stl/inc/xstring`,
`_Construct_empty`) call `_Alloc_proxy`.

The layout child iterator held a `std::forward_list` for `display: contents`, so
every walk of a node's children allocated. The first layout of a wrapped row
made 16 allocations where 0 were expected. libstdc++ and libc++ allocate nothing
there, so no other build showed it.

After the iterator stopped holding a container, three tests still failed:

- Two "one buffer" tests expected 2 allocations and got 1. Their probe built a
  `std::vector` that `OrderedChildren` no longer builds, so the probe paid a
  proxy that Yoga did not. The probe now builds its vector only when it sorts.
- The grid leak test, below.

With the final code, MSVC Debug passed every test on x64 and arm64 (the fork's
CI, run 50917782246). macOS arm64 passed in the same run.

## Six blocks in the grid leak test

`grid_track_lists_and_areas_are_released` ended with 6 more live blocks than it
started with. `GridStyleStorage::defaults()` holds a function-local
`static const GridStyle`, built on first use and kept until the process exits.
It has six containers: four track lists, the list of areas and the `area`
string. Each holds one proxy.

A print inside `defaults()` showed that the test builds it after its first
count, while it styles its grid items. So the blocks were not a leak. The lifecycle tests now build the default before
they count. The MSVC run above confirmed it.

## Iterator designs

The iterator must keep its way back up through `display: contents` parents, and
build no container unless it enters one.

- **`std::forward_list`** (the base). Fails the requirement.
- **`std::optional<std::forward_list>`**, engaged on the first
  `display: contents` child (`28710d85`), and the same with `skipContentsNodes`
  never inlined (`02501a3c`).
- **Climb through `getOwner()`** and search the owner's children (`7aef628c`).
  It keeps no storage. It is wrong: a clone shares its children, and a shared
  `display: contents` child still has the original as its owner. A walk of the
  clone then continues in the original tree
  (`tests/YGLayoutableChildrenCloneTest.cpp`, `f7c59183`).
- **A linked stack of the fork's own** (`9d415577`, `900620a3`). One pointer, as
  libstdc++'s `forward_list` is, and no container. This is the design in use.

### Instruction cost

Method: each design's `LayoutableChildren.h` on the same tree, built in Release
with GCC 16.2, then the
[45 scenarios](../reference/benchmark.md#scenarios) under cachegrind against
`1959db36`, margin 0.1%. "With" means with the two attributes of the next
section. "Sum" is the instructions of all 45 rows.

| Design                             | Without: failed rows | Without: sum | With: failed rows | With: sum |
| ---------------------------------- | -------------------: | -----------: | ----------------: | --------: |
| `std::forward_list`                |                    0 |      +0.015% |                23 |   +0.158% |
| Optional list                      |                   36 |      +0.720% |                36 |   +0.839% |
| Optional list, out of line descent |                   23 |      +0.310% |                 8 |   -0.182% |
| Owner climb                        |                   34 |      +0.376% |                14 |   -0.177% |
| Linked stack                       |                   27 |      +0.250% |                 0 |   -0.372% |

The attributes are not a gain by themselves: with the base's iterator they fail
23 rows.

### Inlining

With the linked stack and no attribute, the loops over children cost what they
did before. The failed rows came from two inlining decisions of GCC that moved,
in functions that the stack does not touch:

- `justifyMainAxis` has one call site. GCC stopped inlining it because
  `calculateLayoutImpl` reached `large-function-growth` (from
  `-fdump-ipa-inline-details`).
- `calculateLayout` inlines `hasChildWithPercentageOfWidth`, which walks the
  children. That changed the register allocation of the cached path, by 3
  instructions.

| Linked stack                                          | Failed rows of 45 |
| ----------------------------------------------------- | ----------------: |
| Without `always_inline` on `justifyMainAxis`          |                18 |
| Without `noinline` on `hasChildWithPercentageOfWidth` |                 9 |
| With both                                             |                 0 |

With both, the flat full layouts run 1.6% fewer instructions and the largest
rise is +0.078%. Cachegrind's estimated cycles (instructions, plus 10 for each
first-level miss and 90 for each last-level miss) rise by 0.1% to 0.81% in 13
nested and text rows.

## Unsorted `order`

Children out of `order` were copied into a `std::vector` and stable sorted on
every layout: 2 allocations and 48 bytes for four children with libstdc++, 1
allocation with libc++. Up to 16 children are now sorted by insertion in an
inline array (`7dd7ee63`). Above 16 the copy stays.

Recorded at that commit, against `6a022db7`: no row above the margin, the largest flat
rise +0.006%, and 34 rows improved. Memcheck reported no error on the GCC Debug
suite without the allocation tests. Peak resident size did not move. Three
mutants (an allocation on the inline path, the threshold set to 0, and an
unstable comparison) each failed a test.

The [memory baseline](2026-12-17-memory-baseline.md) says that the transient
peak of nested and text 10,000 is 320 bytes before and after its item 0. It is 0
after, because that layout allocates nothing.

## Stack per level

Method: a chain of single-child containers, flex or grid, with a measure
function on the leaf. The measure function records the address of a local. The
figure is the difference between depths 10 and 60, divided by 50. Compiled
against each build's `libyogacore.a`.

| Build             | Flex before | Flex after | Grid before | Grid after |
| ----------------- | ----------: | ---------: | ----------: | ---------: |
| GCC 16.2, `-O2`   |       1,584 |      1,712 |       2,864 |      3,008 |
| Clang 23.1, `-O2` |       1,184 |      1,328 |       2,448 |      2,592 |
| GCC 16.2, Debug   |       1,664 |      1,920 |       3,088 |      3,344 |

The growth is the price of the inline array of 16 pointers. MSVC was not
measured.

## Gates

On `900620a3`, on Linux:

- GCC Debug and Clang Release with `-Wextra`: no warning, 1,736 of 1,736 tests.
- Clang ASan and UBSan without the oracle passes: 1,724 of 1,724.
- libc++, and MinGW under Wine: `yogatests`, 1,724 of 1,724 each.
- Determinism, GCC and Clang: `c542720f…`, and `f7168004…` with Classic forced.
- Oracle, 10000 seeds, 30 steps, flex and grid, `--per-seed`: output identical
  to the base.
- Mutants of the stack (empty copy, reversed copy, dropped push, move assignment
  or destructor that does not free, move that shares the list): each fails a
  test or a sanitizer. The copy that frees a partial list when `new` throws has
  no test.

## Verdict

The linked stack and the inline array are in use. Try another design only with
the clone tests and the bench gate. Look at the two attributes again after a
compiler upgrade or a large change to `CalculateLayout.cpp`.

## Merge with `5c672834`

The merged branch failed the bench gate against `5c672834`, which adds the style
change that resolves width and height when a style is set. 10 of 45 rows failed:
every `no-change` row, by 2 instructions, and `text-2000-leaf-size`, by 0.122%.
The same code passed against `1959db36`.

Both causes were found by comparing each function's instruction count and its
disassembly in the two Release builds (GCC 16.2):

- `calculateLayout` saved five registers where the base saves four. The
  measurement of a root with percentage-width children was inline in it, and a
  cached layout never runs it.
- The constructor of `OrderedChildren` held the sort and the flattening. Its
  common path saved three registers where the base's saves one, which was 972
  instructions on `text-2000-leaf-size`.

Failed rows of 45 against `5c672834`:

| Change on the merged tree                                    | Failed rows |
| ------------------------------------------------------------ | ----------: |
| None                                                         |          10 |
| Root measurement out of line                                 |           1 |
| Flattening and sort out of line                              |           9 |
| Both                                                         |           0 |
| Both, without `always_inline` on `justifyMainAxis`           |          18 |
| Both, without `noinline` on the walk                         |           9 |
| Both, one function for the walk and the measurement (in use) |           0 |

`gnu::cold` on the flattening and the sort also gave 0 failed rows. It is not
used: it optimizes for size a sort that runs on every layout of a container with
`order`.

### Stack per level after the merge

Same method as above.

| Build             | Flex `5c672834` | Flex with the branch | Grid `5c672834` | Grid with the branch |
| ----------------- | --------------: | -------------------: | --------------: | -------------------: |
| GCC 16.2, `-O2`   |           1,520 |                1,664 |           2,832 |                2,976 |
| Clang 23.1, `-O2` |           1,168 |                1,328 |           2,432 |                2,592 |
| GCC 16.2, Debug   |           1,664 |                1,920 |           3,088 |                3,344 |

### Hardware cycles

The first merge with `5c672834` was measured on hardware over 8 random function
orders. Change against `5c672834`, with two standard errors: nested 10,000 full
+1.4% (1.4), nested 10,000 leaf-size +1.3% (2.1), nested 200 root-resize +1.7%
(1.5), flat 10,000 full -0.9% (2.4), text 10,000 full +1.8% (2.2), text 10,000
leaf-size +2.0% (3.0). Instructions fell there, and cycles did not.

Three causes were looked for without hardware counters:

- **Larger frame.** `calculateLayoutImpl` uses 144 more bytes of stack. The
  first-level data misses that cachegrind simulates differ by less than 0.6%
  between the base, that merge and the current code.
- **Store-to-load forwarding.** `calculateLayoutImpl` has 12 vector loads from
  the stack, both in the base and in the current code. This is a static count.
- **Instruction cache.** First-level instruction misses that cachegrind
  simulates, mean of 8 function orders (`lld --shuffle-sections`), with the
  lowest and highest order.

| Case                    | `5c672834`                   | First merge                  | Current code                 |
| ----------------------- | ---------------------------- | ---------------------------- | ---------------------------- |
| nested 10,000 full      | 192,386 (54,253 to 412,191)  | 263,620 (153,396 to 430,356) | 205,860 (160,970 to 277,147) |
| nested 10,000 leaf-size | 20,994 (1,569 to 51,333)     | 27,735 (10,585 to 51,308)    | 25,442 (11,849 to 39,254)    |
| nested 200 root-resize  | 3,031 (1,840 to 4,496)       | 3,605 (2,408 to 5,128)       | 3,099 (2,517 to 3,656)       |
| text 10,000 full        | 509,886 (376,862 to 742,313) | 617,690 (495,316 to 840,276) | 436,149 (344,274 to 525,256) |
| text 10,000 leaf-size   | 38,482 (21,423 to 75,323)    | 51,432 (31,482 to 73,897)    | 30,553 (20,727 to 45,704)    |

No cause is established. The first merge has the highest mean in all five rows,
but the orders of one build differ by more than the builds do. The cycles of the
current code were not measured.

### Gates on the merge with `58443809`

`integrate` then added the block for rarely used node data (`58443809`). The
branch with that commit merged in, against it:

- GCC Debug and Clang Release with `-Wextra`: no warning, 1,767 of 1,767 tests.
- Clang ASan and UBSan without the oracle passes: 1,764 of 1,764, no report.
- libc++, and MinGW under Wine: `yogatests`, 1,753 of 1,753 each.
- Determinism, GCC and Clang: `c542720f…`, and `1f3a0fd5…` with
  `--errata-or 2147483646`.
- Oracle, 10000 seeds, 30 steps: flex, grid and extended output identical to
  `58443809`. Type sizes are identical.
- Bench: no failed row of 45, 29 improved, and the largest rise is +0.040%.
- The stack per level is the same as in the table above.

The audit's mutants and four of this branch's own were run on the code before
this last merge. Each one failed a test.

## Merge with `7a01af0d`

The branch drops `always_inline` from `justifyMainAxis` (`ec112ed7`).

### Cycles without `always_inline`

The auditor measured hardware cycles of the branch with the attribute
(`ed8d5461`) and without it. GCC 16.2, change against `1626767e`, with two
standard errors.

| Case                    | With attribute | Without (in use) | Function orders |
| ----------------------- | -------------: | ---------------: | --------------: |
| nested 10,000 full      |  -0.64% (0.62) |    -2.42% (0.55) |              60 |
| nested 10,000 leaf-size |  -0.36% (0.97) |    -1.69% (1.02) |              36 |
| nested 200 root-resize  |  -0.67% (0.85) |    -2.47% (0.79) |              36 |
| flat 10,000 full        |  -1.15% (1.38) |    -1.69% (1.47) |              36 |
| flat 10,000 leaf-size   |  +2.31% (1.57) |    +0.63% (1.14) |              36 |
| text 10,000 full        |  +1.06% (1.25) |    +0.57% (1.27) |              30 |
| text 10,000 leaf-size   |  +0.92% (1.99) |    +0.51% (1.76) |              30 |

Instructions go the other way. Against the same commit, the branch passes the
gate with the attribute. Without it, 18 of 45 rows rise above 0.1%, by at most
0.93% (`text-2000-leaf-size`).

The likely reason is the frame of `calculateLayoutImpl`, which recurses, while
`justifyMainAxis` does not: its `sub rsp` is 0x428 with the attribute and 0x358
without it (0x398 on the base). This cause is not proved.

Clang 23.1 inlines the function by itself, with or without the attribute: same
code size and instruction count. Forced out of line (`noinline`), it costs time
there. Nested 10,000 full over 40 orders: inline -0.52% (0.56), out of line
+0.63% (0.78). So neither attribute is used.

### Instructions against `7a01af0d`

No row of 45 is above the gate, and all 45 run fewer instructions: flat full
-1.8%, nested 10,000 full -1.1%. GCC 16.2 keeps `justifyMainAxis` out of line in
`7a01af0d` too, so the 18 rows above do not fail against this commit.

### Cycles against `2909eb54`

`2909eb54` is `7a01af0d` with one test file changed. Measured by the auditor at
the merge: GCC 16.2, change against the base, with two standard errors.

| Case                    |        Cycles | Instructions | Function orders |
| ----------------------- | ------------: | -----------: | --------------: |
| nested 10,000 full      | -0.76% (1.12) |       -1.12% |              30 |
| nested 10,000 leaf-size | -0.75% (0.82) |       -0.66% |              24 |
| nested 200 root-resize  | -0.40% (0.69) |       -0.71% |              30 |
| flat 10,000 full        | -1.63% (1.48) |       -1.77% |              24 |
| flat 10,000 leaf-size   | -0.79% (1.82) |       -0.08% |              30 |
| text 10,000 full        | -0.04% (1.43) |       -0.26% |              30 |
| text 10,000 leaf-size   | -0.98% (2.73) |       -0.33% |              24 |

No case runs more cycles. The gain of 2% on nested trees did not carry over to
this base, where the frame of `calculateLayoutImpl` was already smaller.

### Children in reverse `order`

No bench row has `order`. This is the nested tree of 2,000 nodes, 8 children per
container, with the children of each container in reverse `order`. Instructions
under cachegrind, GCC 16.2, Release. The layout hashes are equal.

| Operation   | `7a01af0d` |     Branch | Change | Allocations on `7a01af0d` | On the branch |
| ----------- | ---------: | ---------: | -----: | ------------------------: | ------------: |
| full        | 16,541,345 | 15,855,677 |  -4.1% |     3,130 (150,184 bytes) |             0 |
| root-resize |  8,908,481 |  8,554,528 |  -4.0% |      1,870 (89,720 bytes) |             0 |
| leaf-size   |  2,338,263 |  2,274,232 |  -2.7% |        344 (16,512 bytes) |             0 |

### Stack per level against `7a01af0d`

Same method as above.

| Build             | Flex `7a01af0d` | Flex with the branch | Grid `7a01af0d` | Grid with the branch |
| ----------------- | --------------: | -------------------: | --------------: | -------------------: |
| GCC 16.2, `-O2`   |           1,184 |                1,472 |           2,480 |                2,768 |
| Clang 23.1, `-O2` |           1,168 |                1,312 |           2,432 |                2,576 |
| GCC 16.2, Debug   |           1,664 |                1,792 |           3,088 |                3,216 |

With GCC at `-O2` the frame of `calculateLayoutImpl` grows by the same 288 bytes
(0x238 to 0x358): the inline array, and other inlining choices in that function.

### Depth tests on MSVC Debug

On `integrate` the fork's CI failed 14 allocation tests in MSVC Debug (run
50969352661): the 12 above, and `depth_layout_allocates_nothing` and
`depth_of_a_flat_tree_allocates_the_root_record_once`. The walks of
`CalculateDepth.cpp` use `getLayoutChildren`, so each one built a
`forward_list`.

Emulation with GCC Debug: `7a01af0d`, with a member in the iterator that
allocates one block when it is built, as MSVC's proxy does, fails both depth
tests. The branch passes them. MSVC itself was not run on this merge.

`MaxContent.cpp` walks children with the same iterator and builds no container.
The double sums of `FlexLine.cpp` add none.

### Gates on the merge with `7a01af0d`

- GCC Debug and Clang Release with `-Wextra`: no warning, 1,945 of 1,945 tests.
- Clang ASan and UBSan without the oracle passes: 1,940 of 1,940, no report.
- Determinism, GCC and Clang: `549d6ce4…`, and `943b7c26…` with Classic forced,
  as on `integrate`.
- Bench: no failed row of 45. Layout hashes and measure calls are equal in all 45. Type sizes are identical.
- The oracle, run at the merge: flex, grid and the extended pass give the same
  results as `2909eb54`, seed by seed.
