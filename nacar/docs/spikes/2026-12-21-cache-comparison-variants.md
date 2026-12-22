# What does an erratum in the measurement cache comparison cost?

Verdict: a test inside the comparison is never free, in instructions or in
cycles. Choose the comparison when the errata change.

## Question

The comparison runs for every cache entry of a node with a measure function. How
can the erratum `CacheReusesNearbySizes` cost the default configuration
nothing?

## Method

Base `1959db36`. GCC Release, the 45 rows of the scenario benchmark under
cachegrind. The control is the chosen design with a direct call to the exact
comparison, so it has no erratum at all.

```sh
python3 nacar/bench/run_scenarios.py scenarios --bench <nacar-bench> --repeat 2 --out <dir>
python3 nacar/bench/run_scenarios.py compare --base <base dir> --head <head dir> --margin-percent 0.1
```

## Figures

Instructions on three text rows. The budget is 0.1% over the control.

| Design                                                  | text-200-root-resize | text-2000-full | text-10000-leaf-size |
| ------------------------------------------------------- | -------------------: | -------------: | -------------------: |
| Base, rounded comparison only                           |            1,767,420 |     44,483,448 |           27,042,566 |
| Errata read in each size comparison, legacy code inline |            1,649,910 |     43,880,111 |           26,979,815 |
| Legacy code out of line                                 |            1,645,300 |     43,777,067 |           26,914,491 |
| Size comparison as a template argument                  |            1,636,709 |     43,695,255 |           26,871,719 |
| Two instantiations of the size comparison               |            1,629,959 |     43,453,197 |           26,709,361 |
| Legacy comparison as a tail call                        |            1,647,866 |     43,906,922 |           26,993,335 |
| Comparison chosen per node visit                        |            1,597,587 |     42,809,790 |           26,245,060 |
| **Comparison held by the configuration**                |            1,580,121 |     42,390,180 |           25,989,340 |
| Control, no erratum                                     |            1,581,398 |     42,412,691 |           26,006,155 |

The chosen design has 0 failed rows against the base and against the control,
with the same layout hashes, measure calls and allocations as the base.

## Cycles

Fewer instructions can still take longer, so the chosen design was compared in
cycles with the plain one: one function, one `hasErrata` test per lookup and no
pointer in the configuration. Base `1626767e`, GCC Release flags. Each library
was linked 36 times with shuffled function order and run on one core with user
mode hardware counters while other builds were frozen. The control here is the
chosen design; cycle differences carry two standard errors.

| Case                   | Chosen, cycles per node | Plain, cycles | Plain, instructions | `1626767e`, cycles | `1626767e`, instructions |
| ---------------------- | ----------------------: | ------------: | ------------------: | -----------------: | -----------------------: |
| text 10000 root-resize |                  5777.5 | +4.07% ± 1.37 |              +5.47% |     +11.00% ± 1.24 |                  +11.91% |
| text 200 root-resize   |                  2328.5 | +3.74% ± 1.13 |              +5.00% |     +11.19% ± 1.19 |                  +12.13% |
| nested 10000 full      |                  3560.4 | +0.04% ± 0.81 |              +0.07% |            not run |                  not run |
| nested 200 root-resize |                  1363.7 | -0.03% ± 0.67 |              +0.12% |            not run |                  not run |

The plain form is slower by more than two standard errors, so the pointer stays.

- The `nested` trees have no measure function and never call the comparison.
  They only show that nothing else moved.
- The text run lasted longer than the freeze. Its cycle figures use only its
  first round, 36 paired links measured with the other builds stopped. Its
  instruction figures use the whole run.
- The other designs in the table above were not compared in cycles.

## The owner size comparison

The owner size is compared only for a style with a percentage against it, and no
scenario has one, so the 45 rows are identical with and without its errata read.
It was measured apart: 500 rows of 4 measure leaves with a percentage padding,
50 layouts whose root width alternates, instructions under callgrind, base
`5c672834`.

| Form                                            | Instructions | Over the control |
| ----------------------------------------------- | -----------: | ---------------: |
| Base                                            |  380,635,659 |                  |
| Control, no errata read                         |  344,878,670 |                  |
| **Errata, then one of two comparisons**         |  346,094,670 |           +0.35% |
| Equal finite sizes tested first                 |  345,766,434 |           +0.26% |
| Sizes 0.0001 apart rejected first               |  348,902,467 |           +1.17% |
| Errata read only where the comparisons disagree |  351,030,434 |           +1.78% |
| Bit read once per node visit and passed down    |  351,487,168 |           +1.92% |

The simplest form was kept: the fast path saves 0.09% for a second statement of
the rule. The layouts were identical.

## Why the others cost

Any legacy call or extra live value inside `canUseCachedMeasurement` makes the
default path save registers, and it does so on every comparison.

## Try again

If the comparison moves into its caller, or the erratum is removed.
