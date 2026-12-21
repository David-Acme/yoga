# Yoga memory and allocation baseline (Phase A)

Phase A of the memory track for nacar's Yoga fork. Measured on branch `memory`
created from `5dceaa77`. No file under `yoga/` changed. Phase B has not
started. It waits for the auditor's review of this report and for the
upstream-PR branch to land.

The tests and tools are:

- `tests/util/AllocationCounter.{h,cpp}`: counting global `operator new` and `operator delete`.
- `tests/YGAllocationTest.cpp`: exact allocation counts per operation, with `DISABLED_` twins for Phase B.
- `tests/YGLifecycleLeakTest.cpp`: create, clone, reset, free and callback flows that must leave the live allocation count unchanged.
- `nacar/bench/Footprint.cpp` (target `nacar-footprint`): type sizes, heap per tree, layout allocations and transient peak.
- `nacar/bench/valgrind-ldso.supp`: memcheck suppressions for the stripped `ld.so` of this machine.

## Summary

- A `YGNode` is 688 bytes (GCC 16.2, x86-64). A built tree costs about 696
  bytes per node on the heap. 252 of the 688 bytes are the measurement caches.
  10 000 nested nodes take 6.96 MB, and 10 000 flat nodes take 7.01 MB.
- A flat tree makes one 80 KB allocation per layout. A nested or text tree makes
  one allocation per flex line of each container: 11 739 for nested 10 000 and
  17 368 for text 10 000 on a full layout. A relayout with no change allocates
  nothing. A relayout after a leaf restyle allocates once per flex line of each
  wrapped container (react/yoga#2232).
- Two allocation sources were not in `perf-plan.md`: the grid pass (17
  allocations per grid relayout) and the sorted copy of children for an unsorted
  `order` (3 allocations per layout). A fifth fractional style value on a node
  costs 3 more allocations.
- Correction to the perf-plan: its "751 KB transient" is cumulative requested
  bytes over one layout. The peak above the built tree is 320 bytes for nested
  and text 10 000. See [Corrections](#corrections-to-perf-plannmd).
- Leaks and undefined behaviour: the whole suite passes under Clang 23.1 ASan+UBSan
  (libstdc++, `-fno-sanitize-recover=all`, LeakSanitizer on), 1 711 of 1 711 tests and 0
  sanitizer reports. Valgrind memcheck with `--leak-check=full --errors-for-leak-kinds=definite,indirect`
  reports 0 errors and no leaks over the upstream suite.
- Tests: 1 671 upstream tests pass and 1 is skipped, as in the baseline. The
  new tests add 40 enabled tests and 6 `DISABLED_` twins. GCC Debug runs 1 711
  passing tests with 0 failures.

## Environment

| Item     | Value                                                                |
| -------- | -------------------------------------------------------------------- |
| OS       | Linux 6.18.63-2-lts, glibc 2.44 (stripped `ld.so`, see Valgrind)     |
| GCC      | `g++ (GCC) 16.2.1 20260810`                                          |
| Clang    | `clang version 23.1.5`, libstdc++ (libc++ headers are not installed) |
| CMake    | `cmake version 3.31.6`, Ninja `1.13.2`                               |
| Valgrind | `valgrind-3.28.1`, built from source (see Valgrind)                  |
| Prettier | 3.9.4, from the npm tarball under `build/scratch-memory/prettier`    |

Flags follow `.github/workflows/nacar-ci.yml`: Ninja, `-ffp-contract=off`,
`CCACHE_DISABLE=1`, `nacar-capped cmake --build` with no `-j`, and
`ctest -j 2`. Build directories:

| Directory             | Compiler     | Build type | Options                                                                    |
| --------------------- | ------------ | ---------- | -------------------------------------------------------------------------- |
| `build/gcc-debug`     | GCC 16.2.1   | Debug      | `NACAR_BENCH=ON`, `NACAR_ORACLE=ON`                                        |
| `build/gcc-release`   | GCC 16.2.1   | Release    | `NACAR_BENCH=ON` (footprint)                                               |
| `build/clang-release` | Clang 23.1.5 | Release    | `NACAR_BENCH=ON`                                                           |
| `build/asan-ubsan`    | Clang 23.1.5 | Debug      | `-fsanitize=address,undefined -fno-sanitize-recover=all` (C, C++ and link) |

Not built: libc++ (not installed here) and MSVC STL.

googletest is the pinned v1.18.0 archive (`tests/CMakeLists.txt`). The build
directories take it from `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`, pointing at
`build/scratch-memory/googletest-src-1.18.0`. That copy is byte-identical to
<https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip> (sha256
`63b9c77751a5b8f492486005f67533fdc58682b67476fcb91650be5958d5195a`, checked with
`diff -rq`). The directories were first configured against a copy in another
worktree that was removed while the runs were in progress, which broke the
configure and the Clang build. All four directories were reconfigured to the
local copy, so their test objects were rebuilt.

## Method

### Counting allocator

`tests/util/AllocationCounter.cpp` replaces the global `operator new` (all
forms) and `operator delete` (sized and unsized). Each call adds to three
counters: allocations, requested bytes and deallocations. `countAllocations(f)`
returns the deltas for one call of `f`. Nodes are created before the snapshot,
so a count covers only the operation under test. The tests are single-threaded,
so plain counters are enough.

The replacement covers the plain, array, nothrow and sized forms of `operator new`
and `operator delete`. The nothrow forms are required: gtest's `stable_sort` buffer
comes from the nothrow `operator new`. Without a replacement there, ASan's own nothrow
`new` feeds the `free` in the sized `operator delete`, and ASan reports an
alloc-dealloc mismatch in every test process (see New findings, item 7). Over-aligned
forms (`align_val_t`) are not replaced.

### Standard library probes

Every expected count in `tests/YGAllocationTest.cpp` is Yoga's own allocations,
written as a literal (one `Node`, one overflow block when a style needs one),
plus the cost of the standard library operations Yoga performs at that point.
The cost is measured in the same binary by probes, so the count is correct for
the standard library under test:

- `probeEmptyChildList` and `probeChildListCopy` build and destroy a
  `std::vector<Node*>` the way `Node` does. A vector object costs one allocation
  per object under MSVC debug iterators (the container proxy) and none under
  libstdc++ or libc++.
- `probeInsertAtEnd(n)` inserts into a list that already holds `n` children, with
  the same inserts as `Node::insertChild`, so its capacity matches Yoga's list.
- `probeOverflowPush` mirrors the overflow block of `SmallValueBuffer<4>`: one
  `make_unique` and one `push_back` into each of its two vectors.
- `probeGridStyleBlock` and `probeTrackResize` mirror the first grid setter.
- `probeFlexLineList` mirrors the list `calculateFlexLine` builds for one line.
- `probeSortedChildren` mirrors `OrderedChildren`: a copy and a `stable_sort`,
  made only when the children are out of `order`.

A probe runs the standard library operation and the control flow that selects
it, never Yoga's code. So an allocation added inside Yoga is not absorbed by a
probe: it fails the exact assertion on every platform. The planted-allocation
check in "Results" shows this.

The probes do not know how many vector objects a Yoga operation builds. That
count is read from the source and is in the test comments: `Node` has one
(`children_`), `OrderedChildren` has one (`copy_`), each flex line has two (the
local list and the list moved into `FlexLine`). Layout counts were confirmed with
gdb breakpoints on `OrderedChildren::OrderedChildren` and `calculateFlexLine`,
bracketed by the `totalAllocationCount` calls of each measurement window (one
`OrderedChildren` per flex pass, one `calculateFlexLine` per line, none on a
cache-hit relayout).

The grid pass has about thirty vector sites, with the vector-object count not
enumerated. Its exact counts (the 17-allocation relayout) are therefore asserted
only under libstdc++ and libc++ (`kGridCountsVerified`); elsewhere the test is
skipped, not passed. The grid twin stays disabled until Phase B.

Other rows are STL-independent: removals, inline values, percent and gap setters,
and the grid track resizes (exact in every standard library).

### Footprint tool

`nacar/bench/Footprint.cpp` replaces `operator new` and stores a 16-byte header
with the requested size, so live bytes are exact. It reports:

- `sizeof` and `alignof` of the public types.
- Live heap bytes of a built tree, split into node objects (`sizeof(Node)` times
  the node count), child-list capacity (`capacity() * sizeof(Node*)`, summed over
  the tree) and other. "Other" is the remainder and is 0 here.
- Allocations and requested bytes of one full layout, and the peak live bytes
  during the layout above the built tree.

The tree shapes are: `flat` (one container of N-1 leaves), `nested` (fan-out 8,
alternating column and row), and `text` (`nested` with every leaf a text leaf
with a measure function). Heights and widths are the same as in the bench.

### Valgrind

Valgrind 3.25.1 (system) and 3.28.1 (toolchain copy) both fail at startup on
this machine with `must-be-redirected function memcmp in ld-linux-x86-64.so.2
was not found`. The glibc here has a stripped `ld.so`: its dynamic symbols have
no `memcmp`, and there is no `.symtab`.

The fix is the one from [sims1253/robigo#500](https://github.com/sims1253/robigo/issues/500):
build Valgrind from source with `GLIBC_MANDATORY_STRLEN_REDIRECT` undefined in
`config.h`. Steps, all without sudo, from
[the 3.28.1 tarball](https://sourceware.org/pub/valgrind/valgrind-3.28.1.tar.bz2):

```text
cd build/scratch-memory/valgrind-src && tar -xjf valgrind-3.28.1.tar.bz2 && cd valgrind-3.28.1
./configure --prefix=<worktree>/build/scratch-memory/valgrind-install
sed -i 's|^#define GLIBC_MANDATORY_STRLEN_REDIRECT 1$|/* #undef GLIBC_MANDATORY_STRLEN_REDIRECT */|' config.h   # line 87
nacar-capped make && make install
```

The tarball is the one above. `<worktree>` is the worktree root.
`config.h` is written by `configure`, and the `sed` comments out line 87 (the
`/* ... (nacar: stripped glibc 2.44 ld.so) */` comment in the built copy marks it).

With the redirect removed, `ld.so`'s own string functions run unredirected. They
do word-sized reads, which memcheck reports as "Conditional jump or move depends
on uninitialised value(s)" with the innermost frame in
`/usr/lib/ld-linux-x86-64.so.2`. `nacar/bench/valgrind-ldso.supp` suppresses
exactly those errors (four kinds, innermost frame in `ld-linux`). Nothing in yoga,
the tests or the C++ runtime matches.

Memcheck replaces `operator new`, so the counting tests read zero under it
(41 failures). The memcheck run therefore excludes `YGAllocation*` and runs them
natively. The lifecycle tests run under memcheck.

### Sanitizers

The ASan build is `build/asan-ubsan`: Clang 23.1 Debug with
`-fsanitize=address,undefined -fno-sanitize-recover=all` in the C, C++ and link flags,
libstdc++, run with `ASAN_OPTIONS=detect_leaks=1`. The whole suite runs under it, the
new tests included: 1 711 of 1 711 pass, with no sanitizer report in the log
(`build/scratch-memory/final2-asan-ctest.log`, 198.70 s).

## Footprint

### Type sizes

Release, x86-64, LP64. Offsets and the field breakdown are in `perf-plan.md`.

| Type              | GCC 16.2 size / align | Clang 23.1 size / align |
| ----------------- | --------------------: | ----------------------: |
| Node              |               688 / 8 |                 688 / 8 |
| Style             |               160 / 8 |                 160 / 8 |
| LayoutResults     |               396 / 4 |                 396 / 4 |
| CachedMeasurement |                28 / 4 |                  28 / 4 |
| StyleValuePool    |                40 / 8 |                  40 / 8 |
| StyleValueHandle  |                 2 / 1 |                   2 / 1 |
| Config            |                48 / 8 |                  48 / 8 |
| GridStyleStorage  |                 8 / 8 |                   8 / 8 |
| GridStyle         |               256 / 8 |                 256 / 8 |
| GridTrackSize     |                16 / 4 |                  16 / 4 |

Measurement caches inside `LayoutResults`: 8 entries of 28 bytes, plus
`cachedLayout` (28), so 252 bytes per node.

### Node breakdown (GCC, 688 bytes)

| Part                                                                                                         | Bytes |
| ------------------------------------------------------------------------------------------------------------ | ----: |
| Flags (bit fields, padded to 8)                                                                              |     8 |
| Callbacks and context: `context_`, `measureFunc_`, `minContentMeasureFunc_`, `baselineFunc_`, `dirtiedFunc_` |    40 |
| Min-content width and height                                                                                 |     8 |
| `style_` (`Style`, of which `pool_` is 40)                                                                   |   160 |
| `layout_` (`LayoutResults`, of which measurement caches are 252)                                             |   396 |
| Padding before `lineIndex_`                                                                                  |     4 |
| `lineIndex_`                                                                                                 |     8 |
| `contentsChildrenCount_`                                                                                     |     8 |
| `owner_`                                                                                                     |     8 |
| `children_` (vector header)                                                                                  |    24 |
| `config_`                                                                                                    |     8 |
| `processedDimensions_`                                                                                       |    16 |
| Total                                                                                                        |   688 |

### Heap of a built tree (GCC 16.2)

| Shape  |  Nodes | Live heap bytes | Node objects | Child lists (capacity) | Other | Heap per node | Child-list bytes per node |
| ------ | -----: | --------------: | -----------: | ---------------------: | ----: | ------------: | ------------------------: |
| flat   |    200 |         139 648 |      137 600 |                  2 048 |     0 |         698.2 |                      10.2 |
| flat   | 10 000 |       7 011 072 |    6 880 000 |                131 072 |     0 |         701.1 |                      13.1 |
| nested |    200 |         139 200 |      137 600 |                  1 600 |     0 |         696.0 |                       8.0 |
| nested | 10 000 |       6 960 000 |    6 880 000 |                 80 000 |     0 |         696.0 |                       8.0 |
| text   |    200 |         139 200 |      137 600 |                  1 600 |     0 |         696.0 |                       8.0 |
| text   | 10 000 |       6 960 000 |    6 880 000 |                 80 000 |     0 |         696.0 |                       8.0 |

Clang 23.1 (Release, `build/clang-release`): identical to GCC in every column (the footprint output diffs equal to GCC's, `build/scratch-memory/final2-footprint-clang-release.md`).

Of each node, 252 bytes are measurement caches (2.52 MB at 10 000 nodes). That
is 37 % of `Node`. The flat child list is 16 384 slots for 9 999 children, which is
why it is larger than the nested one.

### Layout allocations and transient peak (one full layout, GCC 16.2)

| Shape  |  Nodes | Allocations | Requested bytes | Peak above the built tree |
| ------ | -----: | ----------: | --------------: | ------------------------: |
| flat   |    200 |           1 |           1 592 |                     1 592 |
| flat   | 10 000 |           1 |          79 992 |                    79 992 |
| nested |    200 |          92 |           5 848 |                       192 |
| nested | 10 000 |      11 739 |         751 208 |                       320 |
| text   |    200 |         130 |           8 272 |                       192 |
| text   | 10 000 |      17 368 |       1 111 480 |                       320 |

The GCC allocation counts equal the perf-plan's region allocations for
the full layouts. Clang 23.1 gives the same numbers (`build/scratch-memory/final2-footprint-clang-release.md`).

## Allocation counts per operation

These counts are the Phase A baseline. Item 0 (`71bb0cbc`) changes the flex-line rows; see
[Item 0](#item-0-flex-line-items-commit-71bb0cbc).

Each row is an exact assertion in `tests/YGAllocationTest.cpp` under GCC
16.2 with libstdc++ (GCC Debug). "Bytes" is the requested total. Frees are the
deallocations inside the measured region.

| Operation                                              | Test                                                                 |   Allocations |                                Bytes | Frees |
| ------------------------------------------------------ | -------------------------------------------------------------------- | ------------: | -----------------------------------: | ----: |
| `YGNodeNew`                                            | `node_new_allocates_one_node`                                        |             1 |                                  688 |     0 |
| `YGNodeNewWithConfig`                                  | `node_new_with_config_allocates_one_node`                            |             1 |                                  688 |     0 |
| `YGConfigNew`                                          | `config_new_allocates_one_config`                                    |             1 |                                   48 |     0 |
| `YGNodeFree` (leaf)                                    | `free_of_a_leaf_frees_one_node`                                      |             0 |                                    0 |     1 |
| `YGNodeFreeRecursive` (6 nodes, 2 child lists)         | `free_recursive_frees_every_node_and_child_list`                     |             0 |                                    0 |     8 |
| `YGNodeInsertChild` into an empty parent               | `insert_into_empty_parent_allocates_one_slot`                        |             1 |                                    8 |     0 |
| `YGNodeInsertChild`, second child                      | `second_and_third_insert_grow_the_child_list`                        |             1 |                                   16 |     1 |
| `YGNodeInsertChild`, third child                       | `second_and_third_insert_grow_the_child_list`                        |             1 |                                   32 |     1 |
| `YGNodeRemoveChild`                                    | `remove_child_allocates_and_frees_nothing`                           |             0 |                                    0 |     0 |
| Integer points (setters)                               | `integer_points_are_stored_inline`                                   |             0 |                                    0 |     0 |
| Four fractional values (setters)                       | `first_four_fractional_values_are_stored_inline`                     |             0 |                                    0 |     0 |
| Fifth fractional value (style overflow)                | `fifth_fractional_value_allocates_the_style_overflow`                |             3 |                  76 (libstdc++ only) |     0 |
| Fractional padding on 4 edges, then width              | `fractional_padding_on_four_edges_then_width_allocates_the_overflow` |             3 |                         not asserted |     0 |
| Percent and auto values                                | `percent_and_auto_allocate_nothing`                                  |             0 |                                    0 |     0 |
| Gap                                                    | `gap_allocates_nothing`                                              |             0 |                                    0 |     0 |
| First grid column (count, then track)                  | `first_grid_column_setter_allocates_style_and_list`                  |             2 |                   256 + 3 × 16 = 304 |     0 |
| Grid track setters after the count                     | `grid_track_setters_after_the_count_allocate_nothing`                |             0 |                                    0 |     0 |
| Grid rows after grid columns                           | `grid_rows_after_grid_columns_allocate_one_list`                     |             1 |                                   32 |     0 |
| First layout, one flex line of 10                      | `first_layout_of_one_flex_line_allocates_one_list`                   |             1 |                                   80 |     1 |
| First layout, wrapped row (12 children, 6 lines)       | `first_layout_of_wrapped_row_allocates_once_per_line`                |             6 |                                  576 |     6 |
| Relayout, no change                                    | `relayout_without_change_allocates_nothing`                          |             0 |                                    0 |     0 |
| Relayout after a leaf restyle, wrapped row             | `relayout_after_leaf_restyle_allocates_one_list_per_line`            |             6 |                                  576 |     6 |
| Relayout after a leaf restyle, one line of 3           | `relayout_after_single_line_leaf_restyle_allocates_one_list`         |             1 |                                   24 |     1 |
| `YGNodeMarkDirty` on a measured leaf                   | `mark_dirty_allocates_nothing`                                       |             0 |                                    0 |     0 |
| Relayout after a leaf remeasure (text leaf)            | `relayout_after_leaf_remeasure_allocates_one_list_per_line`          |             2 |                                   80 |     2 |
| First layout, children in reverse `order`              | `unsorted_order_copies_the_children_on_every_layout`                 | 3 (libstdc++) |                       80 (libstdc++) |     3 |
| Relayout, children in reverse `order`                  | `unsorted_order_copies_the_children_on_every_layout`                 | 3 (libstdc++) |                       80 (libstdc++) |     3 |
| Grid relayout after one item restyle (6 items, 3 cols) | `grid_relayout_after_item_restyle_allocates_tracks`                  |            17 | about 904 (from the call-site trace) |    17 |
| `YGNodeClone` of a leaf                                | `clone_of_a_leaf_allocates_one_node`                                 |             1 |                                  688 |     0 |
| `YGNodeClone` of a container with 12 children          | `clone_of_a_container_copies_its_child_list`                         |             2 |                             688 + 96 |     0 |
| `YGNodeFree` of a shared clone                         | `free_of_a_shared_clone_frees_its_child_list`                        |             0 |                                    0 |     2 |

The grid row's byte total is not asserted. It is the sum of the 17 request sizes
in `build/scratch-memory/sites.txt`: 48, 144, 288, 84, 56, 8, 48, 96, 12, 8, 8,
12, 48, 8, 8, 16 and 12.

The libstdc++ values in these rows are the composed counts of the probes. The
unsorted-order rows show the STL difference: under libstdc++ the sort of four
children makes a 16-byte buffer, which is the third allocation. Under libc++ the
same layout makes two allocations (the copy and the flex line), with no sort
buffer. The probes measure that difference, so both values are asserted, each on
its own standard library. The 76-byte style overflow (a 64-byte block, a 4-byte
value list and an 8-byte bit list under libstdc++) is the probe
`probeOverflowPush`, asserted as a whole.

Clang 23.1 with libstdc++ (Release, `build/clang-release`): the same test file, the same exact counts (see Results for the final run).

## Phase B targets: `DISABLED_` twins

Four of the six twins were enabled by item 0 (commit `71bb0cbc`), and the unsorted twin by
item 4: they now assert zero allocations and pass. One remains disabled. Run it with
`--gtest_also_run_disabled_tests`. The columns are the counts at `71bb0cbc`, each twin run
alone. The libc++ column is the zig libc++ build (see Gates).

| Test                                                          | At `71bb0cbc`, libstdc++ (GCC) | At `71bb0cbc`, libc++ (zig) | Target | Item |
| ------------------------------------------------------------- | -----------------------------: | --------------------------: | -----: | ---: |
| `DISABLED_grid_relayout_after_item_restyle_allocates_nothing` |                             17 |                          17 |      0 |    2 |

Closed by item 0 (now enabled, 0 under both libraries): first layout of a wrapped row,
relayout after a leaf restyle, relayout after a single-line leaf restyle, relayout after a
leaf remeasure. Before item 0 they read 6, 6, 1 and 2 under libstdc++.

## Item 0: flex-line items (commit `71bb0cbc`)

Phase B item 1 (flex-line item storage). It is productionised from the architecture
prototype P1 (`arch-proto-flexline-buffer`, commit `4254873e`, read in the arch worktree),
rebased onto `integrate` (`6a022db7`).

Review of P1:

- Correctness: each `FlexLine` is declared inside the line loop and is dead before the next
  line is collected. No vector of lines exists. `calculateLayoutImpl` and
  `contentSizedRowWidth` each make their own buffer, so recursion into children does not
  share one.
- Bounds: the buffer is sized from `getLayoutChildCount()`, which is the number of entries
  `OrderedChildren` yields both with and without `display: contents`. `calculateFlexLine`
  writes one entry per in-flow child, and an assert checks the capacity (compiled out in
  Release). P1 had the unchecked write; this is the change in review.
- The 80 KB flat buffer: the one line of a flat container holds all 10 000 children, so
  the buffer must hold them whatever sizing rule is used. The line count is not known until
  the loop ends, and the longest line is the child count. A persistent per-tree buffer would
  keep 80 KB resident between layouts, so the buffer is per flex pass and freed with it. The
  base also allocated 80 KB per flat layout (one `reserve` per line), so the flat count and
  peak are unchanged.
- Thread safety: no static or shared state. Every buffer belongs to one call.
- Stack: the `calculateLayoutImpl` frame grows from `sub $0x2f8,%rsp` (760 bytes) to
  `sub $0x398,%rsp` (920 bytes), the +160 bytes estimated in the arch document. The deep-chain
  lifecycle test stays at 100 levels.
- Peak RSS: `ru_maxrss` of `nacar-bench nested 10000 full`, three samples: base 13 968,
  13 992 and 13 972 KB; head 14 000, 14 016 and 14 000 KB, so about +30 KB (0.2 %). The
  extra code in the binary is the likely cause; the heap is not. The footprint transient
  peak of nested and text 10 000 is 320 bytes at base and 0 once the layout allocates
  nothing. An earlier draft said 320 bytes both before and after; that was wrong and is
  corrected in the item 4 section.

Changes:

- `yoga/algorithm/FlexLine.h`: `FlexLineItems` holds 16 inline slots and a heap buffer above 16. It is neither copyable nor movable. `FlexLine::itemsInFlow` is a span over it.
- `yoga/algorithm/FlexLine.cpp`: writes each in-flow child to the buffer, with an assert on
  the capacity.
- `yoga/algorithm/CalculateLayout.cpp`: one `FlexLineItems` per flex pass and per
  `contentSizedRowWidth` call.
- `yoga/algorithm/OrderedChildren.h`: `copy_` is a `std::optional<std::vector>`, so a sorted
  container constructs no vector. Under MSVC Debug each vector object costs a container
  proxy, so this matters there, not under libstdc++.
- `tests/YGAllocationTest.cpp`: the flex-line list probe is replaced by a buffer probe. Four
  twins are enabled. Steady-state tests cover a nested tree (2000 nodes, fanout 8, columns and
  rows alternating by depth), a text tree of the same shape, and a flat container of 40
  children.

An earlier attempt kept the buffer's size as a member and wrote through `push_back`. It read
and wrote that member for every child, and flat rows rose by 0.15 percent, above the 0.1
percent margin. The local-count write of P1 brings flat back to +0.004 percent.

Results (`build/scratch-memory/item0/gates/`, driver `build/scratch-memory/item0/gates.sh`):

| Gate                                                               | Command                                                                                                                                                                  | Result                                                                                                                                                                                                                                 |
| ------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| GCC Debug build, all targets                                       | `nacar-capped cmake --build build/gcc-debug`                                                                                                                             | rc 0, 0 compiler warnings (one ninja log line)                                                                                                                                                                                         |
| GCC Debug ctest                                                    | `ctest --test-dir build/gcc-debug -j 2 --output-on-failure --no-tests=error`                                                                                             | 100 % passed, 0 failed out of 1 724                                                                                                                                                                                                    |
| Oracle                                                             | `ctest --test-dir build/gcc-debug -L oracle --no-tests=error -j 2`                                                                                                       | 100 % passed, 0 failed out of 8                                                                                                                                                                                                        |
| `-Wextra`, GCC and Clang                                           | `python3 build/scratch-memory/wextra.py <build> yoga/algorithm/FlexLine.cpp yoga/algorithm/CalculateLayout.cpp tests/YGAllocationTest.cpp tests/YGLifecycleLeakTest.cpp` | rc 0, 0 warnings for all four files under both compilers                                                                                                                                                                               |
| Clang Release build and ctest                                      | `nacar-capped cmake --build build/clang-release`, `ctest --test-dir build/clang-release/tests -j 2 ...`                                                                  | 0 compiler warnings; 100 % passed, 0 failed out of 1 716                                                                                                                                                                               |
| ASan+UBSan, LeakSanitizer                                          | `ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build/asan-ubsan/tests -j 2 ...`                                                                                           | 100 % passed, 0 failed out of 1 716, rc 0                                                                                                                                                                                              |
| libc++ (zig 0.17.1)                                                | `build/libcxx-zig/tests/yogatests`                                                                                                                                       | 1 716 passed, 3 disabled, rc 0                                                                                                                                                                                                         |
| Determinism                                                        | `nacar_determinism` in `build/bench-head` (`NACAR_DETERMINISM=ON`, Release, `/usr/bin/c++`, `-ffp-contract=off`)                                                         | `total sha256 c542720fffbe5ce42486add7f662c020de9ab3eb4bc2eb8273f36a58b8206cf7`                                                                                                                                                        |
| Bench compare, 45 rows, two repeats                                | `run_scenarios.py scenarios --valgrind <patched> --repeat 2`, then `compare --base <arch scen> --head ...` at 0.1 %                                                      | 0 failed; 11 rows within the margin; 34 improved; no allocation count rose. Flat maximum +0.004 %. Nested 10 000 full -0.63 %, root-resize -0.73 %                                                                                     |
| Memcheck, gtest nested, text, flat and lifecycle                   | `valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect --error-exitcode=1 --suppressions=... yogatests --gtest_filter=...`                                | 20 tests passed, 0 errors (6 suppressed in `ld.so`), all heap blocks freed                                                                                                                                                             |
| Memcheck, bench `nested 2000 root-resize`, `text 2000 root-resize` | same flags on `nacar-bench`                                                                                                                                              | 2 errors each, both "Mismatched free() / delete / delete []" in `main`, from the bench harness's `malloc`/`free` hook (`nacar/bench/Scenarios.cpp:48-59`). The base binary at `6a022db7` reports the same two. No yoga frame in either |
| clang-format                                                       | `clang-format --dry-run --Werror` on the changed `yoga/algorithm/FlexLine.{h,cpp}`, `OrderedChildren.h` and the two tests                                                | exit 0. `CalculateLayout.cpp` has 10 violations at `6a022db7` as well, none in the changed lines (not fixed here)                                                                                                                      |
| Planted allocation                                                 | `static_cast<void>(new char[16]);` after `items.clear()` in `calculateFlexLine`                                                                                          | 19 tests fail, including the four steady-state tests and the first-layout tests. File restored and its sha256 checked                                                                                                                  |
| Footprint, GCC Release                                             | `build/gcc-release/nacar/bench/nacar-footprint`                                                                                                                          | nested and text 10 000: layout allocations 11 739 and 17 368 to 0, transient peak 320 bytes unchanged                                                                                                                                  |

Not run for item 0: MinGW under Wine (the MinGW tree was not rebuilt), MSVC (not built), and
Clang footprint. The full-suite memcheck was not rerun for this change; the subset above
covers the changed code and the lifecycle tests.

Allocation counts after item 0 (the Phase A tables below are the baseline before it):
a relayout of a built tree allocates nothing for nested, text and single-line containers of
up to 16 children. A flat container of more than 16 children allocates one buffer per flex
pass, 8 bytes per child, the same as the base's one line.

## Item 4: unsorted `order` (Phase B item 4, this branch)

Before this change, `OrderedChildren` copied the children of an unsorted container into a
`std::vector` and stable-sorted the copy, on every layout. Under libstdc++ that was 2
allocations (48 bytes) per relayout of a four-child container; under libc++ 1. Now up to 16
children are sorted in an inline array of 16 pointers, with a stable insertion sort (equal
`order` keeps document order). Above 16 the copy and `stable_sort` remain, and so does the
copy for `display: contents`, which still flattens the children.

Changes:

- `yoga/algorithm/OrderedChildren.h`: `std::array<yoga::Node*, 16> inline_`. For unsorted
  children with at most 16 of them, the insertion sort writes `inline_` and `children_` is a
  span over it. The class is not copyable and declares no move, so that span cannot dangle.
  Above 16, the copy path is unchanged.
- `tests/YGAllocationTest.cpp`: the composed test that copied on every layout is replaced by
  four tests. `unsorted_order_within_inline_capacity_allocates_nothing` (4 children: the first
  layout and the relayout allocate and free nothing) takes over the disabled twin.
  `unsorted_order_at_inline_capacity_allocates_nothing` (16 children) pins the upper boundary.
  `unsorted_order_past_inline_capacity_copies_and_sorts` (17 children) pins the lower one and
  matches the probe. `equal_order_keeps_document_order_when_sorted_inline` checks the layout
  positions of equal `order` values. `probeSortedChildren` copies only above 16.

The expected counts are zero on every standard library: the inline path has no container at
all. Recorded at `71bb0cbc`, the unsorted twin read 2 (libstdc++) and 1 (libc++); now 0 and 0.

Cost: the `OrderedChildren` object grows by 128 bytes. The `calculateLayoutImpl` frame grows
from `sub $0x398` (920 bytes at `71bb0cbc`) to `sub $0x418` (1 048 bytes); the base is
`sub $0x2f8` (760 bytes), so the frame is 288 bytes larger than base. The deep-chain lifecycle
test stays at 100 levels.

Results (commands run in `build/gcc-debug`, `build/clang-release`, `build/asan-ubsan`,
`build/libcxx-zig`, `build/bench-head`, and `build/scratch-item4/base-build` for the base):

| Gate                                                      | Command                                                                                                                                 | Result                                                                                                         |
| --------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------- |
| Allocation and lifecycle tests, GCC Debug, after mutants  | `yogatests --gtest_filter='YGAllocation*:YGLifecycle*'`                                                                                 | 48 passed                                                                                                      |
| GCC Debug build, all targets                              | `nacar-capped cmake --build build/gcc-debug`                                                                                            | rc 0; the yoga and tests targets build with `-Wall -Werror`                                                    |
| GCC ctest, all labels                                     | `ctest --test-dir build/gcc-debug -j 2 --output-on-failure --no-tests=error`                                                            | 100 % passed, 0 failed out of 1 727 run (8 oracle tests run; 3 tests disabled in all)                          |
| `-Wextra`, GCC                                            | `g++ ... -Wextra -fsyntax-only` on `FlexLine.cpp`, `CalculateLayout.cpp`, `Baseline.cpp`, `YGAllocationTest.cpp`                        | 0 warnings, 0 errors                                                                                           |
| `-Wextra`, Clang                                          | same, with the `build/clang-release` commands                                                                                           | 0 warnings, 0 errors                                                                                           |
| Clang Release ctest                                       | `ctest --test-dir build/clang-release/tests -j 2 --output-on-failure --no-tests=error`                                                  | 100 % passed, 0 failed out of 1 719 (2 disabled)                                                               |
| ASan, UBSan, LeakSanitizer                                | `ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build/asan-ubsan/tests -j 2 ...`                                                          | 100 % passed, 0 failed out of 1 719                                                                            |
| libc++ (zig 0.17.1)                                       | `build/libcxx-zig/tests/yogatests`                                                                                                      | 1 719 passed, 2 disabled, rc 0                                                                                 |
| Determinism                                               | `build/bench-head/nacar/determinism/nacar_determinism`                                                                                  | `total sha256 c542720fffbe5ce42486add7f662c020de9ab3eb4bc2eb8273f36a58b8206cf7`                                |
| Bench compare, 45 rows, two repeats, margin 0.1 %         | `run_scenarios.py scenarios --valgrind <patched> --repeat 2`, then `compare --base <arch scen>`                                         | 0 failed; largest flat increase +0.006 % (flat 200, leaf-size); 34 rows improved; no allocation rise           |
| Memcheck, GCC Debug suite minus `YGAllocation*`           | `valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect --error-exitcode=1 --suppressions=nacar/bench/valgrind-ldso.supp` | 1 682 passed, 0 errors (6 suppressed in `ld.so`), rc 0                                                         |
| Memcheck, bench `nested 2000` and `text 2000` root-resize | same flags on `nacar-bench`                                                                                                             | 2 errors each, "Mismatched free() / delete" in `main`; the base binary shows the same 2                        |
| Peak RSS, `nacar-bench nested 10000 full`, KB, three runs | `ru_maxrss` of the child                                                                                                                | base (built from `6a022db7`, same machine): 13 564, 13 720, 13 720. Head: 13 564, 13 728, 13 728               |
| Footprint, nested and text 10 000                         | `nacar-footprint`                                                                                                                       | 0 allocations, unchanged since item 0 (11 739 and 17 368 at base); flat 1 allocation (79 992 bytes), as before |
| clang-format                                              | `clang-format --dry-run --Werror` on `OrderedChildren.h` and `YGAllocationTest.cpp`                                                     | rc 0                                                                                                           |

Mutants, each built into `build/gcc-debug` and reverted (the header was compared with a
saved copy after each revert; `build/scratch-item4/mutate.sh`):

| Mutant                                                                  | Tests that fail                                                                                                  |
| ----------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| Planted allocation on the inline path (`std::vector` with `reserve(1)`) | `unsorted_order_within_inline_capacity_allocates_nothing`, `unsorted_order_at_inline_capacity_allocates_nothing` |
| Threshold `kInlineCapacity` check replaced by `size() <= 0`             | the same two                                                                                                     |
| Insertion comparison `<` changed to `<=` (stability)                    | `equal_order_keeps_document_order_when_sorted_inline`                                                            |

Not run for item 4: the MinGW and Wine pass (the branch pass after item 8), MSVC, and the
Clang footprint. The base binary is a `git archive` of `6a022db7` built in
`build/scratch-item4/base-build`, because the binary from the arch worktree did not survive
the reboot.

## Lifecycle and leak tests

`tests/YGLifecycleLeakTest.cpp` records the live allocation count
(`liveAllocations()`, allocations minus deallocations) at the start of each
test and checks it again after the flow. These 11 tests cover:

- `shared_children_survive_clone_layout_and_free`: a clone is laid out, its
  children stay owned by the clone, and the clone and the original are freed in
  both orders.
- `clone_freed_before_the_original_is_laid_out`.
- `reset_releases_grid_and_pool_storage`: `YGNodeReset` on a node with grid
  storage, template areas and style overflow.
- `config_freed_after_its_nodes` and `node_moved_to_another_config_outlives_the_first`.
- `deep_chain_is_freed_recursively` (300 levels) and
  `wide_tree_with_shared_lines_is_freed_recursively` (20 by 20 wrapped tree).
- `callbacks_and_contexts_are_released_with_nodes`: measure, min-content,
  baseline, dirtied and context.
- `grid_track_lists_and_areas_are_released`: track templates, `minmax`,
  `fit-content`, `auto`, template areas, grid areas and `CopyStyle`.
- `set_children_and_remove_all_release_the_children` and
  `freeing_children_one_by_one_empties_the_parent`.

Results:

- GCC Debug, `ctest`: passed, including all 11 (`YGLifecycleLeakTest.*`).
- Clang ASan+UBSan, LeakSanitizer: all 11 pass (`build/scratch-memory/final2-asan-ctest.log`).
- Valgrind memcheck, see Gates.

## Gates

Commands are relative to the worktree root. Outputs of the blocker run are in
`build/scratch-memory/blocker/gates/`, driven by `build/scratch-memory/blocker/gates.sh`.
Every build uses `CCACHE_DISABLE=1`, `nacar-capped cmake --build` without `-j`, and
`ctest -j 2`.

| Gate                                                | Command                                                                                                                                                                                                                                         | Result                                                                                                                                                                                                                                                                                                                                                                                                                  |
| --------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| GCC Debug build                                     | `nacar-capped cmake --build build/gcc-debug --target yogatests`                                                                                                                                                                                 | rc 0, 0 compiler warnings. The one `warning:` line in the log is ninja's "premature end of file; recovering" message (`gates/gcc-build.log`)                                                                                                                                                                                                                                                                            |
| GCC Debug tests                                     | `ctest --test-dir build/gcc-debug -j 2 --output-on-failure --no-tests=error`                                                                                                                                                                    | 100 % passed, 0 failed out of 1 716, including the 5 oracle tests (`gates/gcc-ctest.log`)                                                                                                                                                                                                                                                                                                                               |
| Oracle                                              | `ctest --test-dir build/gcc-debug -L oracle --no-tests=error -j 2`                                                                                                                                                                              | 100 % passed, 0 failed out of 5 (`gates/gcc-oracle.log`)                                                                                                                                                                                                                                                                                                                                                                |
| Clang Release build                                 | `nacar-capped cmake --build build/clang-release --target yogatests`                                                                                                                                                                             | rc 0, 0 compiler warnings (`gates/clang-build.log`)                                                                                                                                                                                                                                                                                                                                                                     |
| Clang Release tests                                 | `ctest --test-dir build/clang-release/tests -j 2 --output-on-failure --no-tests=error`                                                                                                                                                          | 100 % passed, 0 failed out of 1 711 (`gates/clang-ctest.log`)                                                                                                                                                                                                                                                                                                                                                           |
| libc++ build                                        | `nacar-capped cmake --build build/libcxx-zig --target yogatests`, compiler `build/scratch-memory/libcxx/bin/zig-c++` (zig 0.17.1, libc++, Debug)                                                                                                | rc 0, 0 compiler warnings (`gates/libcxx-build.log`)                                                                                                                                                                                                                                                                                                                                                                    |
| libc++ tests                                        | `build/libcxx-zig/tests/yogatests`                                                                                                                                                                                                              | 1 711 passed, 0 failed, 7 disabled, rc 0 (`gates/libcxx-run.log`)                                                                                                                                                                                                                                                                                                                                                       |
| MinGW tests under Wine                              | `build/scratch-memory/mingw/wine-run.sh build/mingw-yogatests/tests/yogatests.exe` (llvm-mingw 20261202, libc++, UCRT, static, Debug; Wine 11.23)                                                                                               | 1 711 passed, 0 failed, 7 disabled, rc 0, default 1 MB stack (`build/scratch-memory/mingw/wine-full.log`)                                                                                                                                                                                                                                                                                                               |
| ASan+UBSan, LeakSanitizer                           | `ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build/asan-ubsan/tests -j 2 --output-on-failure --no-tests=error`                                                                                                                                 | 100 % passed, 0 failed out of 1 711, rc 0, 0 sanitizer reports (`gates/asan-ctest.log`)                                                                                                                                                                                                                                                                                                                                 |
| Valgrind memcheck, upstream minus `YGAllocation*`   | `build/scratch-memory/valgrind-install/bin/valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect --error-exitcode=1 --suppressions=nacar/bench/valgrind-ldso.supp build/gcc-debug/tests/yogatests --gtest_filter=-YGAllocation*` | 1 682 passed, 0 errors (6 suppressed, all in `ld-linux`), all heap blocks freed, rc 0 (`gates/memcheck-patched.log`)                                                                                                                                                                                                                                                                                                    |
| `-Wextra` on the new tests                          | `python3 build/scratch-memory/wextra.py <build> tests/YGAllocationTest.cpp tests/YGLifecycleLeakTest.cpp`, `<build>` = `build/gcc-debug` and `build/clang-release`                                                                              | rc 0, 0 warnings under GCC and Clang (`gates/wextra-gcc.log`, `gates/wextra-clang.log`)                                                                                                                                                                                                                                                                                                                                 |
| clang-format                                        | `clang-format --dry-run --Werror` on `tests/YGAllocationTest.cpp`, `tests/YGLifecycleLeakTest.cpp`, `tests/util/AllocationCounter.{h,cpp}`, `nacar/bench/Footprint.cpp`                                                                         | exit 0 (clang-format 23.1.5)                                                                                                                                                                                                                                                                                                                                                                                            |
| Footprint, GCC Release                              | `build/gcc-release/nacar/bench/nacar-footprint`                                                                                                                                                                                                 | `gates/footprint-gcc.txt`                                                                                                                                                                                                                                                                                                                                                                                               |
| Footprint, Clang Release                            | `build/clang-release/nacar/bench/nacar-footprint`                                                                                                                                                                                               | `gates/footprint-clang.txt`                                                                                                                                                                                                                                                                                                                                                                                             |
| clang-tidy with the repo's `.clang-tidy` (advisory) | Clang Release compile commands, `clang-tidy` on the four new `.cpp` files                                                                                                                                                                       | 0 diagnostics in the allocator, the counter header and the test files. Five in `nacar/bench/Footprint.cpp`, not fixed: two `reinterpret_cast` (Yoga's context-pointer idiom, as in `Scenarios.cpp`), two `printf` varargs (as in `Scenarios.cpp`) and one `using namespace facebook::yoga;` (as in `Scenarios.cpp`). The config also names a deprecated check, `performance-faster-string-find`, which is a config note |
| Bench instruction gate (`run_scenarios.py compare`) | not run                                                                                                                                                                                                                                         | no `yoga/` or `nacar-bench` change, so counts cannot move                                                                                                                                                                                                                                                                                                                                                               |
| Determinism hash                                    | not run (`NACAR_DETERMINISM=OFF` in every build)                                                                                                                                                                                                | not run                                                                                                                                                                                                                                                                                                                                                                                                                 |

### Memcheck

Memcheck runs on the GCC Debug suite binary, minus `YGAllocation*` (which reads zero
under memcheck). The blocker run used the patched Valgrind 3.28.1 at
`build/scratch-memory/valgrind-install/bin/valgrind` (see Method):

```text
[  PASSED  ] 1682 tests.
==2435006== All heap blocks were freed -- no leaks are possible
==2435006== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 6 from 3)
rc=0
```

The system Valgrind 3.25.1 fails at startup on this glibc (`gates/memcheck.log`), so that
log is not a result. Without the suppression file, the lifecycle tests show 6 errors from 3
contexts, all with the innermost frame in `ld-linux-x86-64.so.2`
(`build/scratch-memory/vg-lifecycle-nosupp.log`). Those are the errors the suppression
file covers. They do not come from yoga, the tests or the C++ runtime.

### Blocker results

- Planted allocation: `static_cast<void>(new char[16]);` added after `new yoga::Node` in
  `YGNodeNewWithConfig` (`yoga/YGNode.cpp`), GCC Debug. The run is
  `build/scratch-memory/blocker/plant-final-run.log`: 27 passed, 13 failed. The two
  `node_new` tests fail with 2 allocations against 1 and 704 bytes against 688. The 11
  lifecycle tests fail on their live-allocation counts. `YGNode.cpp` was restored from
  `build/scratch-memory/blocker/YGNode.cpp.orig`, and `git diff -- yoga/` is empty.
- The DISABLED_ twin values are in the table above. Under libc++ only the unsorted twin
  differs from libstdc++ (2 against 3, the sort buffer).
- Clang Release: an unused probe vector is removed, so the probe allocations vanish and
  six layout tests read 0 where 6 were expected. `keepAlive` (an asm barrier on GCC and
  Clang, a volatile sink elsewhere) keeps the probe allocations. After it, Clang Release
  passes 40 of 40 allocation and lifecycle tests.
- Deep chain: under Wine, the 300-level `deep_chain_is_freed_recursively` exits with
  status 1 on the 1 MB default stack. Relinking with an 8 MB stack passes
  (`build/scratch-memory/mingw/deep-stack.log`, `relink-stack.log`). The test uses 100
  levels, which passes on the default stack. The MSVC default stack is also 1 MB, so the
  300-level version would fail on Windows CI.
- Wine test discovery: CMake's `gtest_discover_tests` has a 5-second default timeout, and
  listing 1 711 tests under Wine exceeds it. The discovery step fails while linking and
  the direct run succeed, so this is a tooling limit, not a test failure.

## Corrections to perf-plan.md

- **Item 3, "transient bytes 751 KB to 0 (nested)"**: 751 208 bytes is the
  cumulative requested bytes over one full layout, not a peak. The peak above
  the built tree is 320 bytes for nested and text 10 000. Item 3 removes allocator
  calls and churn, not peak memory. The flat peak of 79 992 bytes is real.
- **Item 4, "6.88 MB to 5.20 MB, or 5.48 MB with the overflow blocks"**: 5.20 MB
  is node objects only. With the child lists (80 000 bytes) and the overflow
  blocks of the 1 241 nested nodes that need entry 3 or later (6 entries of 28
  bytes, 176 bytes per malloc chunk, about 218 000 bytes), the total is about
  5.50 MB, from 6.96 MB (-21 %). Text: about 5.38 MB, from 6.96 MB (-23 %).
  These are computed, not measured.
- Everything else in the perf-plan memory section matches the measurements:
  `Node` 688, `LayoutResults` 396, `Style` 160, `CachedMeasurement` 28, the
  252-byte caches and the 11 739 and 17 368 region allocations.

## New findings

1. **Grid pass allocates 17 times per relayout.** A six-item, three-column grid
   with one item restyled allocates 17 times (about 904 bytes), and frees them
   at the end of the pass. The sites are `createGridTracks` (84 and 56 bytes),
   `AutoPlacement::performAutoPlacement` (144), `ResolvedAutoPlacement::resolveGridItemPlacements`
   (288), `TrackSizing::fixedRowSizes` (8), the two
   `accommodateSpanningItemsCrossingContentSizedTracks` reserves (48 each),
   `accommodateSpanningItemsCrossingFlexibleTracks` (96), two `baseSizes` reserves (12 and 8),
   two `vector<bool>` (8 each), and two offset vectors in `calculateGridLayoutInternal` (16 and 12).
   Source: `build/scratch-memory/sites.txt`.
2. **Unsorted `order` copies the child list on every layout.** `OrderedChildren`
   builds a sorted copy when `order` is not sorted. Under libstdc++ that is 3
   allocations per layout: the copy (32 bytes), the `stable_sort` buffer (16 bytes,
   libstdc++ only) and the flex line (32 bytes). The flex line is item 1 below.
3. **A fifth fractional style value costs 3 allocations.** The first four fractional
   values of a node are inline in `SmallValueBuffer<4>`. The fifth allocates the
   overflow: an `Overflow` block, a value list and a bit list, 3 allocations
   (76 bytes under libstdc++). A sixth value adds 1 allocation of 8 bytes.
   A node with fractional padding on four edges and a fractional width reaches the
   overflow. Test: `fractional_padding_on_four_edges_then_width_allocates_the_overflow`.
4. **Grid style block.** The first grid property allocates `GridStyle` (256 bytes),
   and each track adds 16 bytes. A three-column grid costs 304 bytes.
5. **Measurement cache use per node** (from the perf-plan): flat has 1 of 8
   entries in use. Nested averages 1.53 entries, and 1 241 nested nodes (12.4 %) use
   entry 3 or later. Text averages 2.07, and 576 text nodes (5.8 %) use entry 3 or later.
6. **Patch 0002 shares one vector between flex lines.** The patch makes
   `FlexLine::itemsInFlow` a reference to a per-node vector that
   `calculateFlexLine` clears on each call (`yoga/algorithm/FlexLine.h` in
   `conan/recipes/recipes/yoga/all/patches/0002-flex-line-items-per-node.patch`
   in the audit-r4 worktree). Both call sites (`CalculateLayout.cpp:1819` and
   `:2293`) consume each line before the next call, so it is correct today. A
   future caller that keeps lines would read the wrong items. Phase B must keep
   that rule, or assert it.

7. **The allocator replacement must cover the nothrow forms.** The ASan run found it.
   gtest's `stable_sort` buffer comes from the nothrow `operator new`. With only the
   plain forms replaced, ASan's nothrow `new` allocates that buffer and our sized
   `operator delete` frees it with `free`. ASan then reports an alloc-dealloc mismatch
   in every test process, before any test body runs. Without ASan, libstdc++'s nothrow
   `new` calls the replaced `operator new`, so the GCC and Clang Release runs did not
   show it. The fix adds the nothrow forms in `tests/util/AllocationCounter.cpp` and
   `nacar/bench/Footprint.cpp`. Phase B checks must run under ASan too.

## Phase B plan (ranked; items 0 and 4 done, the rest not started)

Ranking: first the per-frame allocations that break the nacar budget, then bytes
per node, then small or conditional gains. "Expected" values are computed from
the measurements above unless marked "est." (from profile shares, as in
`perf-plan.md`). Every item must keep results bit for bit. Each check is run
before the change is accepted.

|   # | Change                                                                                                                                                         | Expected gain                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | Cost and risk                                                                                                                                                                                                                                                                                                                                                                                                                                           | Check that proves results unchanged                                                                                                                                                                                |
| --: | -------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
|   1 | Done in `71bb0cbc` (item 0): flex-line item storage, perf-plan item 3. Either the patch 0002 port (per-node `std::vector<Node*>`) or a per-pass scratch buffer | Region allocations: nested full 11 739 to 0, nested leaf-size 1 895 to 0, flat 1 to 0, text full 17 368 to 0. Requested bytes per layout 751 208 to 0 (nested). Peak 320 bytes to 0. est. instructions -0.4 % to -1 % (malloc and free share).                                                                                                                                                                                                                                                                                                                                                               | Patch 0002: `Node` 688 to 712 bytes (+24 per node, +0.24 MB per 10 000), plus child-list capacity kept per container (8 bytes per child, +0.08 MB nested). Scratch buffer: 0 bytes per node, one buffer sized to the largest child count. Recommendation: measure both with `nacar-footprint`, default to scratch unless the per-node list is faster.                                                                                                   | Relayout `DISABLED_` twins reach 0. `first_layout_of_wrapped_row` goes to 0 or 1 (buffer). `nacar-bench` layout hashes and region allocation counts for all 45 scenarios. Oracle gate. LeakSanitizer and memcheck. |
|   2 | Grid pass lists kept per pass (new finding 1)                                                                                                                  | 17 allocations (about 904 bytes) to 0 per grid relayout. Instructions not measured; baseline grid-dashboard relayout 333 437 and grid-gallery 186 577 instructions (GCC, as captured).                                                                                                                                                                                                                                                                                                                                                                                                                       | Medium. Seventeen sites in TrackSizing, AutoPlacement, GridLayout and createGridTracks. Lists must reset per pass, not per node.                                                                                                                                                                                                                                                                                                                        | `DISABLED_grid_relayout_after_item_restyle_allocates_nothing` reaches 0. Grid captures and grid scenarios with unchanged hashes. Oracle `GridPass`, exact.                                                         |
|   3 | Measurement cache: 2 entries inline, entries 3 to 8 in an overflow block (perf-plan item 4)                                                                    | `LayoutResults` 396 to 228, `Node` 688 to 520 (-168 bytes, -24 %). Nested 10 000 total heap 6.96 MB to about 5.50 MB (-21 %). Text about 5.38 MB (-23 %). Instructions about 0.                                                                                                                                                                                                                                                                                                                                                                                                                              | Medium. The ring of 8 must evict in the same order. The overflow block is allocated when a node first needs entry 3 or later, and kept. The first layout allocates about 1 241 blocks (nested) and a relayout can allocate when a node first needs more entries. This is the one place where the zero-allocation budget needs an explicit exception, or the block is pre-sized at build (which costs the 168 bytes per container and removes the gain). | Layout hash and region measure calls for all 45 scenarios. A new test: fill and evict 8 or more entries in a fixed sequence and check the measure counts. Oracle gate.                                             |
|   4 | Done in item 4 (below): `OrderedChildren` copy for unsorted `order` (new finding 2)                                                                            | Copy and `stable_sort` buffer (2 allocations, 48 bytes) per layout of an unsorted container to 0. Zero for sorted trees.                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | Low. Sort the indices in a stack buffer for small child counts, or cache the sorted order with the layout generation.                                                                                                                                                                                                                                                                                                                                   | `DISABLED_unsorted_order_relayout_allocates_nothing` reaches 0. Upstream `order` tests. Layout hash.                                                                                                               |
|   5 | Style overflow in one allocation (new finding 3)                                                                                                               | A fifth fractional value: 3 allocations to 1, bytes about the same (est.). Inline eight slots instead: +16 bytes per `Style` (+16 per node, from `SmallValueBuffer` 40 to 56 bytes before item 7) with no allocation up to eight values. Decide from real trees before choosing.                                                                                                                                                                                                                                                                                                                             | Low. Changes `SmallValueBuffer` and its `Overflow` block.                                                                                                                                                                                                                                                                                                                                                                                               | Fractional tests (`fifth_...`, `fractional_padding_...`), `Style` getter round-trips, layout hash.                                                                                                                 |
|   6 | Cold callbacks side table (perf-plan item 7, refined)                                                                                                          | Full move as in perf-plan: -32 bytes per node without callbacks (-0.32 MB per 10 000). But a text leaf then pays a side-table allocation (about 40 bytes plus 16 for the malloc header): net +16 bytes and +1 allocation per text leaf. In a fan-out-8 tree 87.5 % of nodes are leaves (8 750 of 10 000), so the full move loses on text. Refined: keep `measureFunc_` and `context_` inline, move `minContentMeasureFunc_`, `baselineFunc_` and `dirtiedFunc_` (24 bytes) behind one 8-byte pointer: -16 bytes per node with none of the three set, and no allocation for text leaves that do not set them. | Low. Setters keep their meaning.                                                                                                                                                                                                                                                                                                                                                                                                                        | Footprint numbers. A test that sets and clears each callback and checks the layout. Lifecycle leak tests. Layout hash.                                                                                             |
|   7 | Pack fields (perf-plan item 8)                                                                                                                                 | -20 bytes per node: `Node` 688 to 680, `LayoutResults` 396 to 392, `SmallValueBuffer` 40 to 32 (`Style` 160 to 152). -3 %.                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | Low.                                                                                                                                                                                                                                                                                                                                                                                                                                                    | `static_assert` on the sizes, `nacar-footprint`, layout hash.                                                                                                                                                      |
|   8 | `GridStyle` block size (new finding 4)                                                                                                                         | Grid containers only: 256 bytes and 16 bytes per track. Needs a grid shape in the footprint tool first, since none of the six shapes has grid styles.                                                                                                                                                                                                                                                                                                                                                                                                                                                        | Low.                                                                                                                                                                                                                                                                                                                                                                                                                                                    | Grid style tests, footprint for a grid shape, grid captures' hashes.                                                                                                                                               |

Items 1, 2, 5, 6, 9 and 10 of `perf-plan.md` are instruction work, not
memory. They stay in that plan and are not repeated here.

Phase B starts after the auditor reviews this report and the upstream-PR branch
lands.

## MSVC Debug failures (CI logs `audit-shared/ci-logs/ci-156932633380.log`, `ci-156932633415.log`, `ci-dirty-156990778589.log`)

Symptom: on windows-x64 and windows-arm64 Debug, the same 12 tests fail:
eleven `YGAllocationTest` tests (the first layout, the flat and nested relayouts,
the text relayouts, and `unsorted_order_copies_the_children_on_every_layout`)
and `YGLifecycleLeakTest.grid_track_lists_and_areas_are_released`. Release is not
among the failing tests in these logs.

MSVC STL source (microsoft/STL, `stl/inc/xmemory`, `vector`, `forward_list`):

- `xmemory`: at `_ITERATOR_DEBUG_LEVEL 0`, `_Container_base0::_Alloc_proxy` is
  empty. At levels 1 and 2, `_Container_base12::_Alloc_proxy` and
  `_Reload_proxy` allocate a `_Container_proxy` with `allocate(1)`.
- `vector`: `vector()` and `vector(const _Alloc&)` call `_Alloc_proxy` with no
  `#if` guard. `vector(count)` builds a `_Container_proxy_ptr` before it checks
  the count, so it allocates even for zero elements.
- `forward_list`: `forward_list()` and the copy constructor call `_Alloc_proxy`
  with no guard. Assignment calls `_Reload_proxy`, which allocates a new proxy
  and frees the old one. The destructor frees the proxy only under
  `#if _ITERATOR_DEBUG_LEVEL != 0`.

So at debug level every default-constructed `std::vector` or `std::forward_list`
costs one heap block, even when empty. Release and libstdc++ charge nothing.

On the non-grid layout path, the only container constructed per call was
`LayoutableChildren::Iterator`'s `std::forward_list` (display: contents
backtrack stack), one per iterator. Each `for (auto child :
node->getLayoutChildren())` loop constructs two iterators and can assign them.
`OrderedChildren` holds a `std::optional<std::vector>` (`yoga/algorithm/OrderedChildren.h:88`)
that is engaged only for nodes with display: contents children (line 40) or
when the children must be reordered (line 62), so an ordinary node constructs
none. `FlexLine` uses `std::allocator` directly. `Node::children_` is
constructed with the node, outside the layout-time counts.

The grid files are not covered by that statement. `TrackSizing`,
`GridLanesLayout`, `AutoPlacement`, `GridLayout` and `AutoRepeat` have about 46
container-related lines on the grid layout path. Whether any of them construct a
container on every grid layout call has not been checked. It is the first place
to look for the grid lifecycle residual below.

Model check (GCC Debug, `first_layout_allocates_nothing`, gdb breakpoints on
`LayoutableChildren<Node>::Iterator` constructors and `operator=`): 12
constructions plus 4 assignments = 16. CI reported 16 allocations, balanced by 16
deallocations. CI also shows 16-byte extra blocks in two other failures: 352 - 176
= 11 x 16 (the past-inline test, 13 vs 2 allocations) and 240 - 48 = 12 x 16 (the
flat relayout test, 14 vs 2). Those figures come from the CI byte and allocation
counts. The iterator probe was run only on the first test.

Not resolved: `YGLifecycleLeakTest.grid_track_lists_and_areas_are_released`
reports 6 net live allocations under MSVC Debug. Iterator constructions and
assignments balance. The grid path has no function-local static containers.
Grid style containers (`SmallValueBuffer`, `GridStyle`, `GridTemplateAreas`)
are freed with their nodes. The source of the six blocks needs MSVC-side
instrumentation, and the grid layout files above are the next place to look.

Commits on `memory` (later ones supersede earlier ones):

- `28710d85`: iterator backtrack list constructed only when a display: contents
  subtree is entered. Fixes the Debug allocations; regresses instructions 0.2%
  to 1.6% through changed inlining in `CalculateLayout`.
- `02501a3c`: `skipContentsNodes` marked `gnu::noinline`. Flat improves; text
  still regresses.
- `7aef628c`: no backtrack list. An exhausted display: contents subtree resumes
  in its owner, found by a search of the owner's children. The iterator holds the
  root, the current node and the index: no container, no destructor, no copy
  operations. Costs O(children of the owner) per display: contents exit.
- `feb7806e`: `gtest_discover_tests(... DISCOVERY_TIMEOUT 120)` for `yogatests`
  and `nacar_oracle_test`.

Gates on `feb7806e` (merged with 1959db36 through `f91e27c0`):

- GCC Debug build: 0 warnings. ctest 1732 of 1732 passed.
- Clang Release ctest: 1720 of 1720 passed.
- ASan/UBSan ctest: 1720 of 1720 passed.
- Determinism: `c542720fffbe5ce42486add7f662c020de9ab3eb4bc2eb8273f36a58b8206cf7`.
- MinGW under Wine: allocation, lifecycle and layoutable-children tests, 48 of
  48 passed.

Performance, `7aef628c` against integrate 1959db36 (45 scenarios, 2 repeats,
0.1% margin, `build/scratch-fix/compare3.txt`): 34 fail, 9 improved, no rise in
allocations. Flat -2.0% to -2.1%. Nested -1.2% to +0.4%. Text +0.4% to +1.0%.
The `no-change` scenarios rise 972 to 974 instructions. Storage representation
does not explain the text cost: the variants tried (a `unique_ptr` list at +0.42%
text, an intrusive frame list at +0.63%, a frame list with a lighter destructor at
+0.78%, the owner climb at +0.83% to +0.87%) all regress text. Callgrind attributes
the cost to inlining decisions in `CalculateLayout` (`justifyMainAxis`,
`computeMarginForAxis`, `resolveLength` and `isCachedForOwnerSize` move between
inlined and out-of-line). The perf gate is open.

Limits: libstdc++ allocates nothing for an empty `forward_list`, so the Linux
suite does not exercise this failure. The red evidence is the MSVC CI logs. This
branch was not built with MSVC locally.

## Not verified and limits

- MSVC STL was not built or run. The probes are written to hold under MSVC Debug, whose
  vector proxy they count, but that is not verified.
- Grid counts are asserted only under libstdc++ and libc++ (`kGridCountsVerified`). Other
  standard libraries skip them.
- CTest discovery does not run under Wine (5 s timeout), so the Windows test list is not
  checked by CTest.
- Layout recursion needs more than 1 MB of stack at 300 levels. The lifecycle test uses
  100 levels. Reducing recursion depth is not part of Phase A.
- The determinism hash and the bench instruction compare were not run. No `yoga/` file
  changed in the blocker run, so instruction counts cannot move.
- The expected gains for Phase B are computed from the measured counts and the profile
  shares in the perf-plan. Instruction effects are not measured.
- Valgrind is patched for this glibc (see Method). The suppressions cover only `ld.so`
  frames.

## Reproduce

```text
nacar-capped cmake --build build/gcc-debug --target yogatests        # CCACHE_DISABLE=1, no -j
ctest --test-dir build/gcc-debug -j 2 --output-on-failure --no-tests=error
ctest --test-dir build/gcc-debug -L oracle --no-tests=error -j 2
build/gcc-debug/tests/yogatests --gtest_also_run_disabled_tests --gtest_filter='*DISABLED_*:YGAllocation*'
nacar-capped cmake --build build/gcc-release --target nacar-footprint
build/gcc-release/nacar/bench/nacar-footprint
build/scratch-memory/valgrind-install/bin/valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect \
  --error-exitcode=1 --suppressions=nacar/bench/valgrind-ldso.supp \
  build/gcc-debug/tests/yogatests --gtest_filter=-YGAllocation*
ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build/asan-ubsan/tests -j 2 --output-on-failure --no-tests=error
nacar-capped cmake --build build/libcxx-zig --target yogatests      # zig-c++ from build/scratch-memory/libcxx/bin
build/libcxx-zig/tests/yogatests
build/scratch-memory/mingw/wine-run.sh build/mingw-yogatests/tests/yogatests.exe
```
