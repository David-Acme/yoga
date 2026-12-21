# nacar's Yoga fork

This repository is the layout engine of [nacar](https://github.com/David-Acme/nacar),
a fork of [react/yoga](https://github.com/react/yoga). It tracks upstream `main`
and adds the correctness, determinism and performance work nacar needs. The
license is unchanged: MIT, see [LICENSE](LICENSE).

## Branches

- `main` mirrors `react/yoga` `main`. It only moves by fast-forward to an
  upstream commit. Nothing of ours is committed there.
- `nacar` is the default branch and nacar's line. It starts at upstream
  `b38f9324` (2026-12-10). Upstream `main` is merged into it regularly, with a
  merge commit, after the oracles below pass on the merge result.
- `integrate` collects finished work before it reaches `nacar`.
- Releases that nacar consumes are signed tags `nacar-v<upstream base>-<n>` on
  `nacar`. nacar's Conan recipe pins the tag's source archive by SHA-256. No
  tag has been made yet, so nacar still builds upstream 3.2.0.

## Goals

1. Correctness.
   - The layout of a tree does not depend on its history: laying out after any
     sequence of changes gives the same bits as laying out a fresh copy.
   - No NaN or infinite value reaches a computed layout.
   - Layouts match the CSS specifications, checked against a browser through
     `gentest`.
2. Determinism across devices. The same tree gives the same bits on x86-64
   and arm64, with GCC, Clang and MSVC, at every optimisation level.
3. Performance.
   - Instructions per layout, measured with the `benchmark/` captures.
   - Relayout cost that follows the changed nodes, not the tree size.
   - Bytes per node: upstream `Node` is 688 bytes on LP64.
4. Modern layout. CSS Grid and the newer flexbox behaviour from upstream, and
   what nacar's UI vocabulary needs.
5. Legacy support.
   - The C API stays source compatible.
   - Upstream errata flags keep old behaviour available.
   - The toolchains nacar supports keep building.

## Rules for changes

- Every fix comes with a test that fails without it. Every change keeps the
  upstream suite, the differential fuzzer and the determinism checks green.
- Performance changes report before and after instruction counts from the
  benchmark captures.
- A change updates the documentation it makes wrong, in the same commit.
- Code follows upstream style: `.clang-format`, `.clang-tidy` and the file
  layout. Upstream files keep their copyright headers. New files carry an MIT
  header naming nacar's contributors.
- Each upstream issue or pull request that we apply is named in the commit
  message, for example `Fixes react/yoga#2019`.
- Classic keeps legacy geometry for stable features; experimental features
  (GridLanes) and keywords the old code ignored (max-content, fit-content,
  stretch) are exempt.

## Upstreaming

Upstream requires the Meta CLA and a DCO `Signed-off-by` trailer. Commits here
do not carry `Signed-off-by`. Sending a change upstream is the repository
owner's decision, case by case.

## Documentation

Start at the [documentation index](nacar/docs/README.md): decisions, how things
work today, guides, dated studies and the work ahead. The
[changelog](nacar/CHANGELOG.md) says what changes for users of the engine. The
fork's tools live under `nacar/`.
