# Pixel snapping: what else would bring Yoga closer to Chromium? (2026-12-21)

Still holds: all three variants below are rejected. The decision that uses these
figures is [pixel rounding](../decisions/draft-pixel-rounding.md). None of the
variants is in a merged branch.

## Question

[react/yoga#2215](https://github.com/react/yoga/issues/2215) is a one pixel
difference from Chromium. Rounding from unrounded absolute edges does not close
it. Which further change would, and at what cost?

## Base and method

- Chromium snaps with
  [`LayoutUnit`](https://source.chromium.org/chromium/chromium/src/+/main:third_party/blink/renderer/platform/geometry/layout_unit.h):
  it truncates every length to 1/64 px before layout, rounds ties up, and never
  snaps a box larger than 4/64 px to zero.
- Variants: 1/64 truncation and ties-to-even on base `7eadb2a4`, the one pixel
  minimum on base `3b8031b5`.
- Corpus: [browser parity](../../browser-parity/README.md), 239 fixtures, 10878
  boxes, scales 1, 1.25, 1.5, 2 and 3, Chromium 157.0.8103.38.
- Cost: `run_scenarios.py scenarios --repeat 2`, then
  `compare --margin-percent 0.1`.

## Figures

Whole-pixel mismatches with Chromium out of 43512 rows at each scale:

| Variant                            | 1  | 1.25 | 1.5  | 2 | 3  |
| ---------------------------------- | -- | ---- | ---- | - | -- |
| Earlier pass                       | 4  | 863  | 539  | 4 | 8  |
| Unrounded edges (chosen)           | 1  | 761  | 498  | 2 | 9  |
| Chosen, plus 1/64 truncation       | 0  | 761  | 496  | 2 | 6  |
| Earlier pass, ties to even         | 59 | 7132 | 1420 | 8 | 57 |

- 1/64 truncation fixes 6 of 1271 rows. Applied where lengths resolve, 16 of 45
  scenarios go over the margin, `text-10000-full` by 5.74 %. Applied when a style
  is set, no scenario does, but the style getters then return other values than
  were set and `Node` needs 24 more bytes.
- The one pixel minimum changes no box of the corpus at any scale. 32 of 45
  scenarios go over the margin, `nested-2000-leaf-style` by 2.66 %.

## Verdict

Rejected, all three.

## Try again when

- 1/64: it fits in the resolve path within 0.1 % with no stored state.
- One pixel minimum: a real fixture loses a box, and the rule costs no more than
  0.1 %.
- Ties to even: Chromium or CSS changes its tie rule.
