# 0018. A swap keeps the parent's cache only for a clean copy of the replaced child

Status: Accepted, 2026-12-22 (auditor).

## Context

`YGNodeSwapChild` put a child in place of another and did nothing else, as
[upstream does](https://github.com/react/yoga/blob/b38f93241eed496eeceeec049f4f9da6c4b86a86/yoga/YGNode.cpp):

- The replaced child kept pointing at its owner. Once the owner was freed, a
  style change on the child, or freeing it, used freed memory.
- The parent stayed clean, so its next layout could answer from the cache. A new
  child of another size was not laid out and read NaN, and two swaps that
  reordered children moved nothing.

The first has one answer: take the replaced child out as `YGNodeRemoveChild`
does, and leave a child that another node owns. The second needs a choice,
because of who calls the swap:

- React Native does not call it. It sets the owner, calls the C++
  [`Node::replaceChild`](https://github.com/facebook/react-native/blob/6699960b46e3160e54a15f8967942559760e2f85/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L266-L312)
  and [decides what is dirty itself](https://github.com/facebook/react-native/blob/6699960b46e3160e54a15f8967942559760e2f85/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L362-L422).
- The Java binding calls it from `swapChildAt` and from
  [`cloneWithChildren`](../../../java/com/facebook/yoga/YogaNodeJNIBase.kt),
  which puts a clone of each child into a clone of its parent, and relies on the
  clone keeping its cache.

## Options considered

Instructions for `cloneWithChildren` of a laid out tree and one layout of the
clone, with the flags of the benchmark, x86-64, GCC then Clang. The first tree
is 100 rows of 20 leaves:

| How the swap decides      | 2,101 nodes               | Chain of 65             | Chain of 513                |
| ------------------------- | ------------------------- | ----------------------- | --------------------------- |
| Never mark, wrong results | 1,068,119 and 1,184,212   | 45,108 and 48,661       | 351,463 and 378,760         |
| Always mark               | 6,682,371 and 7,750,415   | 639,723 and 776,130     | 5,173,856 and 6,281,002     |
| Compare subtrees          | 10,490,829 and 13,199,114 | 4,713,361 and 6,071,906 | 294,799,089 and 380,457,367 |
| Number every node         | 3,462,984 and 3,979,050   | 118,060 and 133,842     | 935,021 and 1,060,173       |
| Number, compare results   | 3,542,708 and 4,014,768   | 120,463 and 134,940     | 954,002 and 1,068,889       |
| Number until a layout     | 1,275,976 and 1,352,241   | 51,438 and 53,814       | 401,697 and 419,753         |

- **A number that `YGNodeClone` gives, good until the next layout ends
  (chosen).** A node has none until it is cloned: the clone numbers a clean
  source and its copy, and dirtying a node takes its number away. So two clean
  nodes with one number are copies of one state, and only a layout can have
  changed what they hold. The check compares no results and does not grow with
  the subtree, and a layout writes nothing to its nodes. Making a node and
  setting a style take no number: 386 and 89 instructions per call against 381
  and 88 without the change with GCC, 371 and 91 against 371 and 90 with Clang.
- **The same number, kept over layouts, with equal results and layout
  generation.** It keeps the cache when a layout ran between the clone and the
  swap. Lost: it gives wrong results. A layout answered from the cache still
  rounds the whole tree to pixels, so a subtree that only moved can get other
  sizes below its top node, while its clone keeps the old ones. Comparing the
  results also made up most of the cost of cloning a tree. Reopen if a caller
  has to keep a clone over a layout before it swaps it in.
- **A number for every node, given when it is made or dirtied.** Cloning is a
  little cheaper. Lost: every node made or dirtied pays an atomic add on a
  counter that all threads share, and an interface dirties nodes on every frame.
  On a shared x86-64 machine, so with noise, setting a style on a clean node
  took 12 to 14 ns without it and 18 to 24 ns with it in five of six pairs of
  runs with 1, 4 and 8 threads (12.8 against 14.3 in the sixth), and making a
  node was about 10% slower on 8 threads. It also gave the C++ copy of a dirty
  node the number of its source.
- **The same, with a block of numbers for each thread.** It removes the
  contention. Lost: every node made or dirtied still writes a number. Reopen if
  a copy that `YGNodeClone` does not make has to keep the cache.
- **Never mark the parent, as upstream.** Lost: wrong results.
- **Always mark it when the child changes.** Lost: a cloned tree lays out every
  node with children again. Reopen if no caller clones whole trees.
- **Compare the two subtrees: style, callbacks and results.** Lost: each level
  compares everything below it, so a clone costs the square of the depth, more
  than the layout it saves. Reopen if the number has to go.
- **A number given when a layout cleans a node.** It needs nothing in
  `YGNodeClone`. Lost: every layout pays, 10 instructions for each node laid
  out, which put five benchmark scenarios above 0.1%.
- **A 64-bit number.** It would never repeat. Lost: an atomic of 64 bits is
  aligned to 8 bytes, so `Node` would grow by 8. Reopen if 32 bits repeat in
  practice: a wrong match also needs both nodes numbered since the last layout.

## Decision

`YGNodeSwapChild` marks the parent dirty unless the new child lays out as the
replaced one. The
[reference](../reference/measurement-cache.md#a-child-replaced-by-ygnodeswapchild)
lists the conditions.

## Consequences

- A replaced child that only the parent owned has no owner, is dirty and has its
  results reset. Before, they stayed readable.
- The swap now calls the parent's dirtied function when it marks it.
- A change of either node since the clone, or a layout of any tree, on any
  thread, makes the swap mark the parent, also where the results would have been
  the same. That costs a layout, never a result.
- `Node` keeps its size. Making a node takes no number and dirtying one writes 0. The first clone of a clean node takes an atomic add and a compare-exchange
  and writes into the source, which `YGNodeClone` takes as `const`. The write is
  atomic, so threads may still clone one source, and they agree on its number.
  A clone costs about 40 instructions more with GCC, which no longer inlines the
  copy into `YGNodeClone`, and 15 with Clang.
- Each layout reads two counters that all threads share, and writes one if nodes
  were cloned since the last layout. A layout with nothing to do takes 10
  instructions more with GCC, 779 to 789 for a flat tree. That is above the 0.1%
  gate and accepted under
  [decision 0019](0019-a-fix-may-cost.md). No layout that visits a node rises by
  0.1%.
- The number repeats after 4,294,967,295 numbered nodes, as the layout
  generation does.
- A C++ copy of a node that `YGNodeClone` never numbered, or of a dirty one,
  counts as another node: the swap marks the parent. React Native copies nodes
  this way and does not call the swap.
- Below the new child, a context or function set on a laid out node without
  `YGNodeMarkDirty` goes unseen, as it does in place.
- The Java object of a replaced child still returns its old owner. The binding
  is not changed.
- This supersedes one consequence of
  [decision 0015](0015-depth-after-the-2d-layout.md): after `YGNodeSwapChild` the
  replaced node no longer has its old owner.

## Confirmation

`tests/YGNodeSwapChildTest.cpp`, run under AddressSanitizer: each condition of
the reference, ownership, lifetime and reordering. Its test with two threads
cloning the same sources was also run under ThreadSanitizer, which reports a
race when the number is not atomic. CI has no such job. The oracle's extended pass
swaps copies in during its clone sessions: mismatch steps of clones fall from 660
to 656 on three seeds, no seed is worse, and trees that are not cloned give the
same results.

A test outside the repository compared, over 480,000 random steps with about
58,000 swaps, each swapped tree with the same tree laid out from scratch, on a
build with the pixel rounding fixes. With the number kept over layouts 11 trees
were wrong. With this rule none is.

## Sources

- The upstream code and the React Native file linked above.
- `java/com/facebook/yoga/YogaNodeJNIBase.kt`.
