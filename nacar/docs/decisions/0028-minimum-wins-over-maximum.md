# 0028. A minimum above the maximum is the size

Status: Accepted, 2026-12-22 (auditor).

## Context

CSS applies the maximum first and then the minimum, so a minimum above the
maximum wins
([CSS2 §10.4](https://www.w3.org/TR/CSS2/visudet.html#min-max-widths)). The
bounding function in `yoga/algorithm/BoundAxis.cpp` returned as soon as it had
applied the maximum. Bounding a size once gave the maximum, and bounding the
result again gave the minimum. Most paths did it twice and hid the fault. A
measured leaf with an automatic width did it once: content of 200 with a minimum
of 150 and a maximum of 100 got 100, where Chromium and Firefox give 150.

The maximum is also read without that function, to limit the space that content
is measured in or distributed over: the root, a flex line, an absolute box and
`constrainMaxSizeForMode`.

## Options considered

- **Correct the bounding function only.** Lost: the box gets the right size, but
  its content is still measured or distributed in the maximum. Text wraps too
  early, justification uses the wrong free space, and an absolute box with an
  aspect ratio gets no width. 14 of the 68 `min_above_max` tests fail with this option.
  Reopen with a layout core that bounds every size in one place, before content
  is measured.
- **Make the style getters return the minimum as the maximum.** Lost: a maximum
  only limits the space on offer. Where less space is offered than the minimum,
  content would still be measured in the smaller space. Every reader of a
  maximum would also resolve the minimum, and `Style` cannot see the errata of a
  configuration. Not built.
- **Make the winning minimum the size for percentages too.** Lost: a percentage
  can resolve against another base on another path, or against nothing. A box
  with `height: 135px`, `min-height: 205%` and `max-height: 110%` in a parent of
  automatic height is 135 high in Chromium, and this option gives 277. Reopen if
  each percentage is resolved once, against one base.
- **Make the winning minimum the size whenever the minimum is a length, with a
  percentage maximum too.** It would measure content in the minimum in a
  container narrower than it, as Chromium does: 841 of 300,000 random trees
  with mixed units differ from the chosen option. Lost: whether the two limits
  conflict then depends on the base of the percentage, and a minimum alone does
  not measure content again either. No tree was found where it gives a wrong
  size. Reopen when a minimum alone measures content in the minimum.
- **Make the winning minimum the size when both limits are lengths, and only
  limit by it otherwise.** Chosen.

## Decision

- The bounding functions apply the minimum after the maximum.
- Every other reader of a maximum takes the minimum where that is above it
  (`usedMaxDimension` and `minDimensionAboveMax` in `BoundAxis.h`).
- Where both limits are lengths, the minimum is the size before content is
  measured, even where less space is offered. With a percentage in either limit,
  the minimum only raises the limit on the space offered.
- The errata `MaxDimensionOverridesMinDimension` (bit 17, part of `Classic` and
  `All` only) keeps the old behaviour, as [decision 0003](0003-errata-policy.md)
  requires.

## Consequences

- A tree with a minimum above a maximum on one axis lays out differently. No
  other tree does.
- `min-width: 100%` with a maximum in points takes the width of its container as
  soon as that is above the maximum, in a first layout and in a later one.
- With lengths, content is measured in the minimum even where less space is
  offered. A minimum without a maximum does not do that, before or after this
  change.
- With a percentage in either limit, content is not measured again when the
  minimum is above the space offered: 200% and 100% in a container 80 wide give
  a box 160 wide with content wrapped at 80, where Chromium wraps it at 160. A
  minimum of 200% alone does the same.
- Equal limits also make a size definite for percentage children and aspect
  ratio. A minimum above the maximum does not, as a minimum alone does not.
- `Style`, `Node` and `LayoutResults` do not grow.

## Confirmation

`tests/generated/YGMinAboveMaxTest.cpp` holds the Chromium sizes, from
`gentest/fixtures/YGMinAboveMaxTest.html`. `tests/YGMinAboveMaxTest.cpp` covers
both sides of the errata, that bounding twice equals bounding once on random
values, and that relayouts of `min-width: 100%` and of `max-content` boxes equal
a fresh tree. The [determinism program](../../determinism/README.md) gives the
hash it gave before when bit 17 is set on every configuration.

## Sources

- [CSS2 §10.4, minimum and maximum widths](https://www.w3.org/TR/CSS2/visudet.html#min-max-widths)
