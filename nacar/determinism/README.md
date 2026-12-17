# Determinism program

`nacar_determinism` lays out a fixed corpus of trees through the C API and
prints SHA-256 digests of every node's layout floats, as IEEE bit patterns,
little-endian. Equal output on every platform and toolchain is goal 2 of
[NACAR.md](../../NACAR.md).

## Corpus

480 trees from one splitmix64 stream seeded with `nacar`. The generator uses
integers only, so the corpus is the same on every platform. A tree has 1 to 48
nodes: leaves with measure functions, the rest flex containers. Point scale
factors cycle through 1, 1.5, 2, 2.625 and 3, 96 trees each. Fractions are
dyadic, so every input is exact.

Trees 0 to 239 are the original corpus and are built exactly as before, so
their per-tree hashes are unchanged. Trees 240 to 479 add the features in the
table below. Half of them are grid trees, with 8 to 48 nodes each.

Known defect in trees 0 to 239. `build()` adds a non-leaf node to the pool of
parents before it picks the node's parent, so a node can pick itself.
`YGNodeInsertChild(n, n)` then detaches the subtree from the root, and Yoga
never lays it out. In trees 0 to 239, 2758 of the 5800 nodes are detached this
way. Their layout values stay at the initial NaN (`YGUndefined`). They are still
hashed, as canonical NaN, so the hashes are deterministic, but those nodes test
nothing. Trees 240 to 479 pick parents among earlier nodes only, so they have
no detached nodes. Fixing the legacy path changes trees 0 to 239 and therefore
the published hashes, so it is left for a separate decision.

## Output

    trees 480
    tree 0 scale 1 nodes 15 sha256 <hex>
    ...
    feature <name> trees <n> nodes <m>
    ...
    detached-nodes <count>
    nan-or-inf <count>
    total sha256 <hex>

- `feature`: `trees` counts the trees where a laid-out node has the feature at
  a non-default value. `nodes` counts the laid-out nodes that have it. For most
  features, non-default means the value differs from a fresh node in the same
  config. `errata` is non-default when it differs from the config's initial
  errata, and `point-scale` when the scale is not 1. `grid-auto-placement`
  counts grid items with auto lines on both axes and no named area, which is
  the default placement and so is a coverage marker, not a changed value.
- `nan-or-inf`: the number of NaN and infinite layout values (left, top,
  right, bottom, width, height, raw width and height, and the margin, padding
  and border on each edge) of laid-out nodes, counted before canonicalisation.
  The first 20 offenders go to stderr as `nan-or-inf tree T node N field F value V`.
- `detached-nodes`: nodes Yoga does not lay out (see the defect above). They
  are not counted in `feature`, and not in `nan-or-inf`.
- `total sha256` is the last line. CI parses only that line.

The program first checks its SHA-256 against the FIPS 180-4 vectors and exits
with status 1 if they fail. The implementation was also checked against
`sha256sum` at 22 lengths around the padding boundaries.

## Features

Counts from the GCC 16.2.1 Release build. The last two columns split the tree
count between the original trees and the added ones.

| Feature | Trees | Nodes | Trees 0-239 | Trees 240-479 |
|---|---:|---:|---:|---:|
| direction | 429 | 2348 | 193 | 236 |
| flex-direction | 471 | 7136 | 232 | 239 |
| flex-wrap | 438 | 3113 | 204 | 234 |
| justify-content | 480 | 9379 | 240 | 240 |
| align-items | 472 | 8028 | 232 | 240 |
| align-self | 480 | 9379 | 240 | 240 |
| align-content | 478 | 9018 | 238 | 240 |
| align-baseline | 455 | 5191 | 217 | 238 |
| flex-grow | 468 | 6144 | 230 | 238 |
| flex-shrink | 470 | 6277 | 231 | 239 |
| flex-basis | 438 | 3125 | 204 | 234 |
| flex-basis-percent | 386 | 1570 | 167 | 219 |
| size | 470 | 7007 | 230 | 240 |
| size-percent | 420 | 2232 | 189 | 231 |
| min-size | 449 | 3929 | 212 | 237 |
| min-percent | 451 | 3923 | 214 | 237 |
| max-size | 455 | 3927 | 218 | 237 |
| max-percent | 446 | 3991 | 211 | 235 |
| min-max-keyword | 233 | 1540 | 0 | 233 |
| aspect-ratio | 444 | 3102 | 209 | 235 |
| box-sizing | 236 | 2111 | 0 | 236 |
| overflow | 234 | 2122 | 0 | 234 |
| position-absolute | 418 | 1897 | 190 | 228 |
| position-static | 230 | 1564 | 0 | 230 |
| position-relative-insets | 466 | 4786 | 227 | 239 |
| inset-left-top-right-bottom | 470 | 7124 | 230 | 240 |
| inset-start-end | 228 | 1256 | 0 | 228 |
| inset-horizontal-vertical-all | 236 | 1846 | 0 | 236 |
| margin | 473 | 7492 | 233 | 240 |
| margin-auto | 232 | 1547 | 0 | 232 |
| padding | 468 | 6518 | 228 | 240 |
| border | 462 | 5546 | 225 | 237 |
| gap | 459 | 5166 | 222 | 237 |
| gap-percent | 404 | 1605 | 177 | 227 |
| display-none | 206 | 710 | 0 | 206 |
| display-contents | 217 | 813 | 0 | 217 |
| display-grid-lanes | 70 | 318 | 0 | 70 |
| baseline-func | 121 | 1505 | 0 | 121 |
| measure | 429 | 2341 | 197 | 232 |
| grid-container | 125 | 581 | 0 | 125 |
| grid-tracks | 125 | 581 | 0 | 125 |
| grid-track-minmax | 121 | 468 | 0 | 121 |
| grid-auto-tracks | 107 | 327 | 0 | 107 |
| grid-auto-repeat | 105 | 247 | 0 | 105 |
| grid-auto-flow | 119 | 427 | 0 | 119 |
| grid-template-areas | 118 | 435 | 0 | 118 |
| grid-area | 104 | 364 | 0 | 104 |
| grid-line | 117 | 697 | 0 | 117 |
| grid-span | 118 | 576 | 0 | 118 |
| grid-auto-placement | 85 | 156 | 0 | 85 |
| web-defaults | 111 | 2130 | 52 | 59 |
| point-scale | 384 | 7442 | 192 | 192 |
| errata | 240 | 6337 | 0 | 240 |
| exp-web-flex-basis | 72 | 1906 | 0 | 72 |
| exp-fix-flex-basis-fit-content | 72 | 1905 | 0 | 72 |
| exp-grid-lanes | 72 | 1935 | 0 | 72 |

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
| GCC 16.2.1, Debug, `-ffp-contract=off` | `8891e68c1c002044c5bb49df1180f921c76b07774bba9d78a537d4b2259ae0c1` |
| GCC 16.2.1, Release, `-ffp-contract=off` | same |
| Clang 23.1.5, Debug, `-ffp-contract=off` | same |
| Clang 23.1.5, Release, `-ffp-contract=off` | same |
| Clang 23.1.5, Debug, ASan and UBSan, `-ffp-contract=off` | same, no sanitizer report |
| GCC 16.2.1, Release, `-ffp-contract=fast -march=x86-64-v3` | `d2435a369867f830d411585b2dcdfccad09df790a3091cc5f8845bbd6e290ced` |

All four optimisation and compiler combinations agree on every per-tree line,
and `nan-or-inf` is 0 in each.

With contraction on and FMA enabled, the total changes and 70 of 480 trees
differ. The first 240 trees: scale 1 has 9, 1.5 has 4, 2 has 7, 2.625 has 11
and 3 has 6, so 37, which matches the earlier measurement. Trees 240 to 479:
scale 1 has 9, 1.5 has 4, 2 has 7, 2.625 has 5 and 3 has 8, so 33. Among the
trees that contain a feature, the share that differs runs from 4.2%
(`exp-grid-lanes`, `display-grid-lanes`) to 17.1% (`gap-percent`), against
14.6% over all trees. No single feature accounts for the difference. Which
engine operations contract was not traced. This is not fixed here. The engine
decision belongs to a later task. CI pins contraction off so that the decision
stays visible in one place.

The Clang builds above used libstdc++, because libc++ is not installed on the
development machine. CI builds Clang on Linux with libc++, as upstream does.

## Not in the corpus

Width, height and flex-basis keyword values (`max-content`, `fit-content`,
`stretch`); percent insets, margins and paddings beyond the original corpus;
`YGNodeSetIsReferenceBaseline`; `YGNodeSetNodeType`; min-content measure
functions; and item placement inside grid-lanes containers.
