# 0051. Lanes are sized without the items that change nothing

Status: Accepted, 2026-12-24 (auditor).

## Context

A [grid lanes](../reference/grid-lanes.md) container sizes its tracks before it
places its items, so an item without a position counts in every track it could
take (css-grid-3 §3.4). The engine wrote that literally: one sizing item for each
item and each possible track. Time and memory grew as items times tracks. A
container of 16,000 items and 16,000 tracks ran out of memory
([study](../spikes/2026-12-23-growth-with-size.md)), and a gallery of 1,000 items
in 12 tracks took more than twice the time it took in 3.

The placement of each item also read all the tracks once for each track it spans.

## Decision

1. **An unplaced item does not count if another one covers it**, as the groups of
   css-grid-3 §3.4.2 allow. An unplaced item contributes the same to every track,
   and no track is smaller for a larger contribution. So the other one covers it
   if it spans as many tracks, has the same margins and contributes as much or
   more of each kind.
   An item that is alone of its span has nothing to be compared with, and one
   that spans every track has a single place, where leaving it out saves less
   than measuring it. Both count as before, and nothing is measured for them.
2. **Up to 8 uncovered items are followed.** An item that none of them covers,
   once the 8 are taken, counts in every track.
3. **An item is measured only for what some track takes from it.** With tracks of
   fixed sizes, no item that could cover another counts.
4. **The search for a lane takes the largest position of each span of tracks** by
   doubling the width, and then the smallest of those. The ties are broken as
   before.

The sizes and the places do not change, to the last bit.

## Consequences

- Instructions for each of 1,000 items of a whole first layout, GCC 16, before
  and after:

  | Tracks | `1fr`           | `auto`, items with text | `auto`, some items of two |
  | -----: | --------------- | ----------------------- | ------------------------- |
  |      3 | 5,017 to 3,267  | 5,563 to 3,212          | 5,835 to 3,241            |
  |      6 | 7,440 to 3,306  | 8,542 to 3,232          | 9,618 to 3,271            |
  |     12 | 12,282 to 3,382 | 14,503 to 3,275         | 17,202 to 3,335           |
  |     30 | 26,724 to 3,609 | 32,306 to 3,402         | 39,916 to 3,529           |

- With 2, 4 and 8 items in 3 tracks it is 3% to 33% less. A container of one
  track, or of one item, is no dearer than before.

- Still items times tracks: items with more than 8 combinations of span, margins
  and sizes where none covers another.
- The search for a lane still reads every track for each item, because every
  placement changes a position.
- There is no new allocation. The list of positions is twice as long.

## Options considered

- **Cover an item of several tracks only with one that contributes exactly the
  same.** Built first, because such items share the space beyond their tracks.
  Lost: a larger contribution makes no share smaller, and with some items of two
  tracks it cost 17,477 instructions for each item in 30 tracks.
- **Ignore the margins.** Lost: a limit applies to an item without its margin, and
  taking the margin off and adding it again can end a float above the limit. Of
  60,000 containers with sizes a few floats apart 11 differed, by 1.5e-5 at most.
- **Measure every unplaced item before the sizing.** Built. Lost: 4 of 80,000
  random trees changed in the last digit, because a measurement that no track
  needed changed what the layout cache held.
- **One sizing item for each group with the largest contributions**, as
  css-grid-3 §3.4.2 describes. Lost: the track sizing takes nodes, not numbers,
  and measures them again with other constraints.
- **A tree of the smallest positions.** Lost: it needs memory for each layout, and
  the tracks of a real container are few.

Reopen if a container with more kinds of item than those shows in a profile.

## Confirmation

`tests/grid/GridGrowthTest.cpp` fails if the cost of one item grows with the
number of tracks. It also compares random containers with a grid that has an
item in every place the lanes item could take.

The code before and after gave the same boxes, bit for bit, for 200,000 random
trees of lanes containers with 16 million items, some with sizes a float apart,
at errata 0 and 8184.

The tests catch 15 of 17 changes made on purpose to the rule and to the search
for a lane. Of the two that pass, one drops a condition and changed no layout in
100,000 random trees, and the other also measures items in tracks of fixed
sizes, which changed 7 of them through the layout cache.

## Sources

- `yoga/algorithm/grid/GridLanesLayout.cpp`, `yoga/algorithm/grid/TrackSizing.cpp`.
- [css-grid-3 §3.4](https://www.w3.org/TR/css-grid-3/#track-sizing).
