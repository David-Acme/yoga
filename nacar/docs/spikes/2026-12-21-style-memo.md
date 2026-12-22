# Memo of style-derived values

> **Dated study.** Date: 2026-12-18 to 2026-12-21. Figures are those of that
> time.
>
> **Still valid:** the reasons the memos in `Node` were rejected.
>
> **Overtaken:** what the engine does now is in the
> [style reference](../reference/style.md), and why in the
> [decision](../decisions/0010-processed-dimensions-in-style.md).

## Question

Layout reads the same style values many times per node. How many instructions
does keeping them save, and where should they be kept?

## Command

```sh
cmake -S . -B <build> -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DNACAR_BENCH=ON -DCMAKE_EXE_LINKER_FLAGS=-Wl,--gc-sections \
  "-DCMAKE_CXX_FLAGS=-ffp-contract=off -ffunction-sections -fdata-sections"
cmake --build <build> --target nacar-bench
python3 nacar/bench/run_scenarios.py scenarios \
  --bench <build>/nacar/bench/nacar-bench --repeat 2 --out <head>
python3 nacar/bench/run_scenarios.py compare \
  --base <base> --head <head> --margin-percent 0.1
```

GCC 16.2.1. The effective level is `-O2`, which
`cmake/project-defaults.cmake` appends.

## Figures

Instructions summed over the 45 benchmark scenarios, before (the base commit)
and after (the design).

| Design                                         | Base       |      Before |         After |   Change | Worst rows        | `Node`     |
| ---------------------------------------------- | ---------- | ----------: | ------------: | -------: | ----------------- | ---------- |
| v0: lazy memo of dimensions, basis and factors | `6a022db7` | 983,603,493 |   929,610,022 |  -5.489% | 3 at +1.49%       | 688 to 728 |
| v1: dimensions, cleared when dirtied           | `6a022db7` | 983,603,493 |   950,508,809 |  -3.365% | 3 at +0.116%      | 688        |
| v2: dimensions, set only on clean nodes        | `6a022db7` | 983,603,493 |   974,831,098 |  -0.892% | 27, up to +1.29%  | 688        |
| v3: computed in `updateStyle` and `setStyle`   | `4e024b50` | 952,460,413 |   920,353,918 |  -3.371% | none over +0.1%   | 688        |
| Lazy refresh: `style()` marks the node         | `1959db36` | 952,460,413 | 1,051,592,258 | +10.408% | 45, up to +21.47% | 688        |
| Kept in `Style` (chosen)                       | `1959db36` | 952,460,413 |   920,353,750 |  -3.371% | none over +0.1%   | 688        |

## Why each was rejected

- **v0.** In a flat tree each value is filled once and read once, so the memo
  only adds work. The cost was not removed.
- **v1.** The flag is cleared on every `markDirtyAndPropagate` and checked on
  every read. That is enough to fail three flat rows.
- **v2.** Full layouts run on dirty nodes, which never got the flag, so most of
  the gain went away.
- **v3.** It passed the benchmark, but `Node::style()` is mutable. Writes through
  it skipped the update, and Release has no check. React Native writes min and
  max this way.
- **Lazy refresh.** Layout calls the mutable `style()` on every visit, so nearly
  every read recomputed both axes.

## Instruction cache

Simulated with cachegrind for the chosen design against `1959db36`: instruction
cache misses rose 25.7% and estimated cycles fell 2.7%. With
`-falign-functions=64` on both sides, misses rose 5.1% and estimated cycles fell
2.9%. Code placement moves the miss count a lot. These are not hardware figures.

## Cycles on hardware

Added 2026-12-21. Base `effeb346`, head `5c672834`, user-mode counters, 8
function orders
([why](../decisions/draft-measure-cycles-over-several-links.md)). Change of the
mean, and two standard errors, in percent.

| Scenario                          | Change | 2 SE | Significant |
| --------------------------------- | -----: | ---: | ----------- |
| `nested` 10000, first layout      |   -7.1 |  1.1 | yes         |
| `nested` 10000, leaf resized      |   -7.7 |  0.7 | yes         |
| `nested` 200, root resized        |   -6.1 |  1.1 | yes         |
| `flat` 10000, first layout        |   -5.5 |  2.7 | yes         |
| `flat` 10000, leaf resized        |   -3.7 |  2.4 | yes         |
| `text` 10000, first layout        |   -2.3 |  1.9 | yes         |
| `text` 10000, leaf resized        |   -2.2 |  2.8 | no          |

An earlier figure from one link said 2.4% fewer on average, with flat relayouts
and first layouts of text unchanged. It is withdrawn.

## Try again

- v0: when the flat-tree cost is found and removed, and a larger `Node` is
  accepted.
- v1: only if the three flat rows are accepted.
- v3: only if `Node` stops handing out a mutable `Style`.
- Lazy refresh: if layout stops calling the mutable `style()`.

v0, v1, v2 and the lazy refresh were prototypes and are not in the history.
