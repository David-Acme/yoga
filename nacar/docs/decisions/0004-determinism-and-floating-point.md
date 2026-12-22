# 0004. The same bits everywhere, with contraction off

Status: Accepted, 2026-12-17 (`NACAR.md`; merge `2b4aea3f`).
[0012](0012-library-sets-fp-contract.md) replaces its first consequence and the
flags that CI passes.

## Context

nacar needs the same layout on every device. The engine calls only exact math
library functions, and IEEE 754 rounds basic arithmetic correctly. The one known
source of difference is fused multiply-add contraction, which a compiler may
apply or not.

## Decision

- The same tree gives the same bits on x86-64 and arm64, with GCC, Clang and
  MSVC, at every optimisation level.
- CI builds with `-ffp-contract=off` for GCC and Clang and `/fp:precise` for
  MSVC.
- A [determinism program](../../determinism/README.md) hashes the layouts of a
  fixed set of trees on every platform.
- A NaN is hashed the same whatever its sign bit (`7d56db82`).

## Consequences

- The guarantee holds only for builds that pass the flag. The library's CMake
  files do not set it ([build](../reference/build.md#flags)).
- A change that alters the hash is either a spec fix, named tree by tree, or a
  defect.

## Options considered

- **Leave contraction on.** With `-ffp-contract=fast` and FMA, part of the
  corpus differs
  ([figures](../../determinism/README.md#floating-point-findings)). Rejected.
  Reopen: not recorded.
- **Make the engine independent of contraction.** Left to a later task
  ([determinism](../../determinism/README.md#floating-point-findings)). Reopen:
  not recorded.
- **Integer (fixed-point) layout units.** Studied, not built. Results would
  change ([plans](../plans/2026-12-21-roadmap.md)). Reopen: when the owner
  accepts changed results.

## Confirmation

CI's `core` job runs the program on 17 builds, and the `determinism` job fails if
the hashes differ.

## Sources

- `NACAR.md`, goal 2.
- `dad71808`, `1061dc54`, `7d56db82`, merges `2b4aea3f` and `c4fd01a5`.
