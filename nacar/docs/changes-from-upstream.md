# Changes from upstream

Everything merged into `integrate` that makes the fork differ from upstream
`b38f9324`, where it started. Work that is not merged is not listed.

## Library changes

None of them adds an [erratum](reference/errata.md).

### Dirty flags under `display: none`

- **Wrong:** zeroing a hidden subtree left its nodes dirty, and a zeroed subtree
  was skipped even with a dirty node inside. A node restyled there stayed dirty
  while its ancestor was clean. Later changes did not reach the root, and a child
  inserted there could end up with a NaN size.
- **Changed:** zeroing clears the flag of every node it visits, and never skips a
  dirty node (`yoga/algorithm/CalculateLayout.cpp`).
- **Commits:** `5d9aa7db`, test `f7925d86`, merge `1959db36`.
- **Upstream:** no issue or pull request recorded.
- **Effect:** oracle, 10000 seeds. Flex mismatch steps and seeds 14334 / 3530 to
  14281 / 3513, non-finite 64 / 33 to 21 / 8. Grid mismatch 14929 / 3744 to
  14887 / 3729, non-finite 48 / 26 to 15 / 5. No seed that passed now fails. The
  instruction effect is not recorded.

### Four `Node` accessors inline

- **Slow:** flex sizing reads `processDimensions`, `resolveFlexGrow`,
  `resolveFlexShrink` and `isNodeFlexible` for each child in several passes,
  and each read was a call into another file.
- **Changed:** the bodies moved from `yoga/node/Node.cpp` to `Node.h`, unchanged.
- **Commits:** `df236e98`, merge `4e024b50`.
- **Upstream:** none.
- **Effect:** 45 scenarios against `6a022db7`, GCC: instructions -2.71% in
  total, `nested-10000 full` -4.93%, linked benchmark text +5,496 bytes. Layout
  hashes and allocations unchanged. At the merge, instruction cache misses rose
  on nested trees (12,675 to 19,780 on `nested-2000 full`), while estimated
  cycles still fell. The library text grew by 6,966 bytes.

### Flex-line items in an inline buffer

- **Slow:** every flex line of every container allocated a list.
- **Changed:** one buffer for each flex pass, inline for up to 16 items
  (`FlexLineItems`). The sorted child list is built only when `order` needs it.
- **Commits:** `71bb0cbc`, merge `1d467184`.
- **Upstream:** fixes the report in react/yoga#2232.
- **Effect:** a relayout of 2000-node nested and text trees allocates nothing. A
  `nested-10000` layout goes from 11,739 allocations to 0. A line of more than 16
  items still allocates one buffer. Instructions fall by up to 0.7% on nested
  trees. The stack frame of `calculateLayoutImpl` grows by 160 bytes.

### Children walked without containers

- **Slow:** children out of `order` were copied into a list on every layout.
  MSVC's debug standard library also allocated on every walk of a node's
  children, because the iterator held a `std::forward_list`.
- **Changed:** up to 16 children are sorted in an inline array
  (`OrderedChildren.h`). The iterator keeps its own linked stack
  (`LayoutableChildren.h`). Flattening, sorting and the measurement of a root
  with percentage-width children are functions that are never inlined, and
  `justifyMainAxis` is always inlined.
- **Commits:** `7dd7ee63`, `9d415577`, `900620a3`, `d69bdd26`.
- **Upstream:** none recorded.
- **Effect:** no layout change: the determinism hash and the oracle output are
  the same. A layout with up to 16 children out of `order` no longer allocates,
  and MSVC Debug passes the allocation tests. 45 scenarios against `58443809`:
  none above the 0.1% gate, flat full layouts -1.7%. A level of recursion uses
  144 to 256 more bytes of stack
  ([layout algorithm](reference/layout-algorithm.md#stack)).

### A fixed type for the C enums in C++

- **Wrong:** outside Apple, the complement of an erratum flag was not a valid
  value of its enum, which is undefined behaviour in C++17.
- **Changed:** in C++, the public enums have the type `int`
  (`yoga/YGMacros.h`). Size, alignment and calling convention do not change. C is
  unchanged.
- **Commits:** `50059847`.
- **Upstream:** none recorded.
- **Effect:** no layout change. A constant expression with the complement now
  compiles with Clang.

### Width and height resolved when the style changes

- **Slow:** layout worked out the processed width and height of every node, from
  the size and its limits, each time it visited the node.
- **Changed:** `Style` keeps both values, and its three setters for size, minimum
  and maximum update them ([style](reference/style.md)).
- **Commits:** `0371283b`, `4751f9a9`.
- **Upstream:** none recorded.
- **Effect:** 45 scenarios against `edf72b66`, GCC: 0.9% to 8.4% fewer
  instructions, none slower. Cycles on hardware: 2.4% fewer on average and up to
  8.9% on nested trees; flat relayouts and first layouts of text are unchanged
  within the noise. Results are identical. `Style` grows from 160 to 176 bytes
  and `Node` stays at 688.
- **Decision:** [0010](decisions/0010-processed-dimensions-in-style.md).

### Rarely used node data in a block of its own

- **Heavy:** every node carried three callbacks and two min-content sizes that
  few nodes set.
- **Changed:** they moved to a block allocated when one of them is first set
  ([node storage](reference/node-storage.md)).
- **Commits:** `ab941064`, tests `309c3cec` and `815bf07f`.
- **Upstream:** none.
- **Effect:** `Node` goes from 688 to 664 bytes. A node that sets one of the
  values pays one allocation of 32 bytes. 45 scenarios against `5c672834`: GCC
  -0.02% to +0.04% instructions, Clang 0.00% to +0.02%. Cycles on hardware do
  not change beyond the noise. Results are identical.
- **Decision:** [0011](decisions/0011-rare-node-data.md).

## Other upstream files the fork edits

These can conflict on an upstream merge.

| Files                                                         | Change                                                             | Commits                                                    |
| ------------------------------------------------------------- | ------------------------------------------------------------------ | ---------------------------------------------------------- |
| `CMakeLists.txt`                                              | The [fork options](reference/build.md#fork-options)                | `dad71808`, `2c7abf67`, `6858b3b4`, `2ec6934d`             |
| `gentest/src/cli.ts`                                          | Scratch HTML goes to the system temporary directory                | `504fa966`                                                 |
| `gentest/src/emitters/CppEmitter.ts`, one generated grid test | A disabled fixture gets the `DISABLED_` prefix, which MSVC accepts | `7f6534cb`                                                 |
| Several files in `tests/`                                     | Tests free what they allocate                                      | `a3d817ba`                                                 |
| Several files in `tests/`                                     | Float literals in errata conditions                                | `e82b6b6b`                                                 |
| `tests/`                                                      | New allocation, leak, enum, hidden-subtree and clone tests         | `f40ac538`, `db38e4c7`, `50059847`, `f7925d86`, `f7c59183` |
| `tests/CMakeLists.txt`                                        | Test discovery may take 120 s, for slow CI runners                 | `feb7806e`                                                 |
| `tests/YGLayoutableChildrenTest.cpp`                          | Tests that copy and replace child iterators, also out of memory    | `b00f0ef4`, `ef346905`                                     |
| `tests/YGOrderTest.cpp`, `tests/util/AllocationCounter.*`     | Order at the inline capacity; an allocation that fails on request  | `ef346905`                                                 |
| `.github/dependabot.yml`, `.github/workflows/nacar-ci.yml`    | The fork's CI and update settings                                  | `1061dc54`, `afe87323`                                     |
