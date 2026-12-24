# 0029. A container's entry depends on the owner its item limits read

Status: Accepted, 2026-12-22 (auditor).

## Context

With the default errata, bit 7 (`FlexItemPercentMinMaxAgainstContainerOwner`)
resolves the percentage limits of a flex item against the owner of its
container. The cache compared the owner size only when the container's own style
read it. A container could keep items limited by another width: a live tree
differed from a fresh one.

## Decision

One byte of the entry says which owner sizes its result depends on. The node
keeps the byte of its next entry as the visit runs, and the store copies it.
The flex line walk already reads every item it
lays out, so it collects what their limits read
([reference](../reference/measurement-cache.md#matching)). A content-sized
wrapping row reads its items before any line, and records them there.

The byte also holds what the hit used to read from the style and the child
list, so a hit tests one byte and reads no style.

It fixes history dependence, and one layout measures a node several times, so
some fresh layouts change too. A change of fresh output needs an erratum
([policy](0003-errata-policy.md)): `CacheReusesNearbySizes` (bit 22) restores
the old reuse, and `Classic` does not change.

## Consequences

- A container with such an item is laid out again when its owner is resized.
- Every way of changing an item (a setter, insert, swap, clone) drops the
  entry that recorded it, because the node is dirtied.
- Changing the errata of a child's own configuration does not dirty its parent,
  as before.
- `CachedMeasurement` keeps its 28 bytes and `Style` its 176.

## Options considered

- **Compare the owner size for every flex container under bit 7.** Lost: every
  nested container would miss after a resize, in trees with no percentage limit.
  Reopen: not expected.
- **Look at the items on each hit whose owner size differs.** Lost: it cost 25
  instructions on a container hit in seven arrangements, and every hit still
  read styles ([study](../spikes/2026-12-22-cache-check-cost.md)). Reopen: not
  expected.
- **Build the byte at store time**, from the style, the child list and what the
  visit found. Lost: more instructions on each store and each hit than keeping
  it ([study](../spikes/2026-12-22-cache-check-cost.md)). Reopen: not expected.
- **A style flag on the container, set when a child gains a percentage limit.**
  Lost: every setter, insert, swap and clone would have to keep it, and one
  missed path is this defect again. Reopen: not expected, the entry is dropped
  by the same changes.
- **No erratum.** Lost: fresh output changes, and the policy keeps the old
  behaviour available. Reopen: no.

## Confirmation

`tests/YGPercentBoundsOwnerSizeTest.cpp` compares live and fresh trees, and
checks that containers with no such item keep their result. The oracle counts
fall, those of the clone sessions too.
