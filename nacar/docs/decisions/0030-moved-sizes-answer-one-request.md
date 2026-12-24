# 0030. A measurement moved by a limit answers one request

Status: Accepted, 2026-12-22 (auditor).

## Context

A measured node's entry can answer a request with another size: a `StretchFit`
request for the computed size, or a `FitContent` request the computed size fits.
Both take the computed size for the size the content was measured at. A minimum
raised above the offer breaks that, and text kept the height of a narrower
width. A maximum, a minimum above a maximum and a word wider than the offer do
the same.

## Decision

The measure step records when the computed size is not the size the content was
measured at, or is wider than the offer. Such an entry answers only its own
request. The erratum `CacheReusesNearbySizes` (bit 22) restores the old reuse,
because the change alters fresh layouts ([policy](0003-errata-policy.md)).

It changes fresh layouts too, because one layout asks a node for several sizes.
With reuse switched off, the old and new libraries give the same output. With
the [item limits](0029-item-limits-in-the-cache-key.md) and the
[exact sizes of containers](0031-containers-exact-sizes.md), 39 of the 480
determinism trees change, all to that output: the integration branch at
`f1255c32` differs from it on 46 trees, this branch on 7.

## Consequences

- A node with a limit that moves its size is measured again for another request.
- The same request is still answered without measuring.
- A measure function whose width depends on the height offered can still see a
  difference when its content is taller than the offer.

## Options considered

- **Never reuse such an entry.** Lost: the same request would measure again on
  every layout. Reopen: not expected.
- **Drop the size rules for every node with a limit.** Lost: most limits move
  nothing, and their nodes would measure again. Reopen: not expected.
- **Treat a height above the offer like a width.** Lost: it breaks
  `issue_1651_measured_items_freeze_at_lower_bound`, where a text is offered a
  negative height and the second measurement rounds differently. Text does not
  depend on the height it is offered. Reopen: a measure function that does.
- **No erratum.** Lost: the fresh output of `Classic` would change. Reopen: no.

## Confirmation

`tests/YGBoundedMeasurementTest.cpp`: five live and fresh pairs, and two cases
that must still reuse.
