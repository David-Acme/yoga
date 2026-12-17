# Determinism program

`nacar_determinism` lays out a fixed corpus of trees through the C API and
prints SHA-256 digests of every node's layout floats, as IEEE bit patterns,
little-endian. Equal output on every platform and toolchain is goal 2 of
[NACAR.md](../../NACAR.md).

## Corpus

240 trees from one splitmix64 stream seeded with `nacar`. The generator uses
integers only, so the corpus is the same on every platform. A tree has 1 to 48
nodes: leaves with measure functions, the rest flex containers. The corpus
varies direction, wrap, justify and align; width, height, min and max in points
and percent; flex grow, shrink and basis; margin, padding and border;
absolute and relative position; row, column and all gaps; aspect ratio; RTL and
LTR; web defaults on and off. Point scale factors cycle through 1, 1.5, 2,
2.625 and 3. Fractions are dyadic, so every input is exact.

Output, one line per tree and a total over every node of every tree:

    trees 240
    tree 0 scale 1 nodes 15 sha256 <hex>
    ...
    total sha256 <hex>

The program first checks its SHA-256 against the FIPS 180-4 vectors and exits
with status 1 if they fail. The implementation was also checked against
`sha256sum` at 22 lengths around the padding boundaries.

## Build

    cmake -S . -B build/det -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_FLAGS=-ffp-contract=off -DCMAKE_CXX_FLAGS=-ffp-contract=off \
      -DNACAR_DETERMINISM=ON
    cmake --build build/det --target nacar_determinism
    build/det/nacar/determinism/nacar_determinism

`NACAR_DETERMINISM` is OFF by default. `.github/workflows/nacar-ci.yml` builds
the program on every platform with the flags set in its `env` block:
`-ffp-contract=off` for GCC and Clang, `/fp:precise` for MSVC. Each job uploads
its total, and the last job fails if the totals differ.

## Floating-point findings

The engine calls only exact libm functions: `round`, `floor`, `ceil`, `trunc`
and `copysign` (`yoga/algorithm/PixelGrid.cpp`, `grid/AutoRepeat.cpp`). Basic
arithmetic is correctly rounded under IEEE 754. So fused multiply-add
contraction is the one known source of cross-compiler differences.

Measured locally, 2026-12-17, with GCC 16.2.1, Clang 23.1.5 and CMake 3.31.6,
on x86-64 with FMA:

| build | total sha256 |
|---|---|
| GCC 16.2.1, Debug, `-ffp-contract=off` | `cc1e0882a3d528ba60c9fffa5b4a7f8e2aca9e41ba3caa0aaeded6974cc24566` |
| GCC 16.2.1, Release, `-ffp-contract=off` | same |
| Clang 23.1.5, Debug, `-ffp-contract=off` | same |
| Clang 23.1.5, Release, `-ffp-contract=off` | same |
| GCC 16.2.1, Release, `-ffp-contract=fast -march=x86-64-v3` | `947718044d5264baf5591de560117763b53172cf6e0c8232b452511b25aa138d` |

With contraction off, GCC and Clang agree at both optimisation levels. With
contraction on and FMA enabled, the totals differ. 37 of 240 trees change: scale
1 has 9, 1.5 has 4, 2 has 7, 2.625 has 11, 3 has 6. So Yoga's layout results
depend on whether the compiler fuses multiply-add. This is not fixed here. The
engine decision belongs to a later task. CI pins contraction off so that the
decision stays visible in one place.

The Clang builds above used libstdc++, because libc++ is not installed on the
development machine. CI builds Clang on Linux with libc++, as upstream does.
