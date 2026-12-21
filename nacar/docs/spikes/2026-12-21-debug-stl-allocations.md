# Allocations under MSVC's debug standard library

> **Dated study.** Date: 2026-12-21. Base commit: `1959db36`.
>
> **Still valid:** all of it.
>
> **Overtaken:** nothing yet. Current facts are in
> [layout algorithm](../reference/layout-algorithm.md#allocations). The decision
> is a [draft record](../decisions/draft-child-walks-without-containers.md).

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
