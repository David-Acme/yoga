# Instruction cost of the `max-content` and percentage basis branches

Status: 2026-12-21. Design 1 is applied.

## Question

Can a layout that uses neither `max-content` nor the percentage flex basis fix
cost at most 0.1% more instructions than before react/yoga#2188 and #2228?

## Setup

- Base of the designs: commit `3ccd760d`. Compared with: `1959db36`.
- To expose the cost, the call sites of react/yoga#2054 and #2200 are reverted,
  since their savings are larger than the cost.
- `nacar/bench/run_scenarios.py scenarios`, 45 rows, GCC Release,
  `-ffp-contract=off`, instructions counted by Cachegrind.

## Figures

| Build    | Rows above +0.1%    | Largest row | `no-change` rows |
| -------- | ------------------- | ----------- | ---------------- |
| Before   | 26                  | +0.439%     | +4 instructions  |
| Design 1 | 9                   | +0.436%     | +4 instructions  |
| Design 2 | not run on all rows |             | +12 instructions |
| Design 3 | not run on all rows |             | +4 instructions  |

- Design 1 removes the second path for `max-content` items from the children
  loop. The one test of the keyword moves next to the measurement, after the
  cheap cases, and the erratum is read only for a percentage basis. The nine
  rows above the limit are the `no-change` rows. No other row rises by more
  than 0.025%. With the call sites of #2054 and #2200 in place, no row costs
  more than before design 1.
- Design 2 adds to design 1 one out-of-line call for the root `max-content`
  block, with the sizes passed by reference.
- Design 3 adds to design 1 an earlier read of the generation count.

Design 1 gives the same determinism hashes as `3ccd760d`, unforced and with
Classic forced, under GCC and Clang.

## Verdict

Design 1 is accepted. The cost that grew with the tree is gone, and the change
removes code. The 4 instructions left are paid once per call and do not grow with
the tree. With the savings of react/yoga#2054 and #2200 in place, no row costs
more than the base, so the 0.1% gate holds.

## At the merge

On `53dfb8f6`, which has the changes of `Style` and `Node` that came in between,
the rows that measure text again run more instructions: eight by 0.12% to 0.86%
and `text-200-leaf-size` by 0.06%. Every other row runs fewer: 2.4% to 3.1% on
the flat tree, 1.1% to 13% on the nested one, leaving out `no-change`. Cycles
decide ([0013](../decisions/0013-measure-cycles-over-several-links.md)). GCC
Release, 40 function orders, change against the base and two standard errors:

| Row                   | Cycles         | Instructions |
| --------------------- | -------------- | ------------ |
| text 2000 root-resize | -0.56% (0.99%) | +0.87%       |
| text 2000 full        | -0.86% (0.86%) | +0.66%       |
| text 200 root-resize  | -0.74% (1.21%) | +0.43%       |

No row of the three takes more cycles, so the change was accepted.

## Try again when

The root entry of layout is rewritten, or a flag that the root already loads can
carry the `max-content` test.
