# Lessons

Mistakes made in this work, and what prevents each one now. "Nothing automated"
means that only care prevents it.

## Layout

| Mistake                                                                            | What prevents it now                                                                          | Source                                                                                                                    |
| ---------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| A zeroed hidden subtree was skipped although a node in it was dirty                | The oracle counts layouts that leave a dirty node, and requires 0 in the flex and grid passes | `5d9aa7db`, `d8db357a`                                                                                                    |
| A flex basis kept from an earlier layout is reused at another size. **Still open** | Nothing fixes it yet. A disabled test holds the case, and the ratchets stop it from spreading | [root causes](spikes/2026-12-17-oracle-root-causes.md#rc-1-stale-length-flex-basis-survives-a-relayout-webflexbasis-gate) |
| A smaller cache looked like a safe memory saving, and it changed results           | The oracle fingerprints                                                                       | [experiments](spikes/experiments.md#four-measurement-cache-entries)                                                       |

## Tests and gates

| Mistake                                                                                        | What prevents it now                                                                                                                               | Source                                                                   |
| ---------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------ |
| A CI bench job ran no test and passed                                                          | `ctest --no-tests=error`, and the job fails if repeated counts differ                                                                              | `8c041fb0`                                                               |
| The grid pass was outside the label that CI ran                                                | Every oracle test has the `oracle` label                                                                                                           | `e179a1c7`                                                               |
| Corpus nodes chose themselves as parent and were never laid out                                | The determinism program exits with an error on an unlaid node                                                                                      | `9dea7950`, `4126a596`                                                   |
| The oracle's inputs depended on the compiler's argument order                                  | CI runs the oracle with GCC and Clang against one fingerprint                                                                                      | `a3039e06`, [findings](spikes/2026-12-17-oracle-findings.md#determinism) |
| A printed reproduction compared only the last layout and passed                                | Each layout is compared, and a test checks it                                                                                                      | `cbf87dbc`                                                               |
| A shrunk reproduction also failed on the base and showed nothing                               | `--against` keeps only what the change introduced                                                                                                  | `37b0a25a`                                                               |
| Exact allocation counts held for one standard library only                                     | Counts are built from probes in the same binary                                                                                                    | `db38e4c7`                                                               |
| The extended pass baseline went up                                                             | It did so once, because the check became stricter, and the commit says so. A baseline is [never raised to pass](decisions/0005-oracle-ratchets.md) | `d766e37a`                                                               |
| A value read with relaxed order on two threads passed every test on x86-64 and failed on arm64 | CI runs the tests on arm64. A change to an atomic value also needs a stress run on arm64: x86-64 hides the order. Nothing automated                | `19a81c21`                                                               |

## Measurement

| Mistake                                                                              | What prevents it now                                                                                                                                                   | Source                                                                              |
| ------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Instructions fell while instruction cache misses rose                                | A cache simulation for changes that inline code. Nothing automated                                                                                                     | `4e024b50`, [guide](guides/measure-a-performance-change.md#3-look-for-hidden-costs) |
| Release figures were read as `-O3` when the build was `-O2`                          | [Build flags](reference/build.md#flags) states it                                                                                                                      | layout core study, `30d2be5b`, not published                                        |
| Cumulative bytes were reported as a transient peak                                   | `nacar-footprint` prints requested bytes and peak apart                                                                                                                | [memory baseline](spikes/2026-12-17-memory-baseline.md#corrections-to-perf-planmd)  |
| A compiler cache returned an object built from other source, and a clean tree failed | Verification builds set `CCACHE_DISABLE=1`, and mutants are built in a separate tree. The incident happened in nacar's own work; this repository holds no record of it | gate notes in merge `1d467184`                                                      |

## Process

| Mistake                                                                                                       | What prevents it now                              | Source         |
| ------------------------------------------------------------------------------------------------------------- | ------------------------------------------------- | -------------- |
| Dependency updates to JavaScript files each ran the full C++ matrix, and GitHub disabled the fork's workflows | The C++ workflow ignores those paths              | `afe87323`     |
| Quick routes came back as defects                                                                             | [Decision 0008](decisions/0008-no-quick-route.md) | nacar ADR 0031 |
