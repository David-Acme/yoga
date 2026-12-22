# Determinism program

`nacar_determinism` lays out a fixed corpus of trees through the C API and
prints SHA-256 digests of every node's layout floats, as IEEE bit patterns,
little-endian. Equal output on every platform and toolchain is goal 2 of
[NACAR.md](../../NACAR.md). The 2D layout and the
[depth axis](../docs/reference/depth.md) each have a corpus and a total of their
own.

## Corpus

480 trees from one splitmix64 stream seeded with `nacar`. The generator uses
integers only, so the corpus is the same on every platform. A tree has 1 to 48
nodes: leaves with measure functions, the rest flex containers. Each node picks
its parent among the nodes created before it, so every node belongs to the
root's tree and Yoga lays out every node. Trees 0 to 239 changed because nodes
now choose earlier parents only; before, a node could pick itself, which
detached nodes from the root and left them unlaid. Point scale factors cycle
through 1, 1.5, 2, 2.625 and 3, 96 trees each. Fractions are dyadic, so every
input is exact.

Trees 240 to 479 add the features in the table below. Half of them are grid
trees, with 8 to 48 nodes each.

## Depth corpus

240 more trees from a second stream, seeded with `depth`, so that they change no
2D tree. A tree has 1 to 48 nodes with random depth styles, position types,
`display: none` and `contents` nodes and containing blocks, and lengths in
quarters, some negative. Each is laid out with `YGNodeCalculateLayout3D`, with
an `availableDepth` two times in three. The floats hashed are the depth and z of
every node.

## Output

    trees 480
    tree 0 scale 1 nodes 15 sha256 <hex>
    ...
    feature <name> trees <n> nodes <m>
    ...
    depth-trees 240
    depth-tree 0 nodes 7 sha256 <hex>
    ...
    depth sha256 <hex>
    unlaid-nodes <count>
    nan-or-inf <count>
    total sha256 <hex>

- `unlaid-nodes` counts nodes whose width and height are still the initial NaN
  after `YGNodeCalculateLayout`. It must be 0, and the program exits with
  status 1 otherwise. The rule applies to every node,
  display-none nodes included, with no exception: Yoga zeroes the layout of a
  display-none subtree under a laid-out parent (`zeroOutLayoutRecursively` in
  `yoga/algorithm/CalculateLayout.cpp`), so none stays NaN. A scratch copy
  that re-introduces the self-pick reports 5563 unlaid nodes.
- `nan-or-inf` counts the NaN and infinite layout values of every node, before
  canonicalisation: left, top, right, bottom, width, height, raw width, raw
  height, and the margin, padding and border on each edge, and the depth and z
  of the depth corpus. The first 20 offenders go to stderr as `nan-or-inf tree T node N field F value V`.
- `feature`: `trees` counts the trees where a node has the feature at a
  non-default value. `nodes` counts the nodes that have it. For most features,
  non-default means the value differs from a fresh node in the same config.
  `errata` is non-default when it differs from the config's initial errata,
  and `point-scale` when the scale is not 1. `grid-auto-placement` counts grid
  items with auto lines on both axes and no named area. That is the default
  placement, so it is a coverage marker, not a changed value.
- `depth sha256` is the total of the depth corpus.
- `total sha256`, the total of the 2D corpus, is the last line. CI parses these
  two totals.

The program first checks its SHA-256 against the FIPS 180-4 vectors and exits
with status 1 if they fail. The implementation was also checked against
`sha256sum` at 22 lengths around the padding boundaries.

## Features

Counts from the GCC 16.2.1 Release build. The last two columns split the tree
count between the original trees and the added ones.

| Feature                        | Trees | Nodes | Trees 0-239 | Trees 240-479 |
| ------------------------------ | ----: | ----: | ----------: | ------------: |
| direction                      |   455 |  3055 |         219 |           236 |
| flex-direction                 |   476 |  9226 |         237 |           239 |
| flex-wrap                      |   461 |  4035 |         227 |           234 |
| justify-content                |   480 | 12137 |         240 |           240 |
| align-items                    |   477 | 10288 |         237 |           240 |
| align-self                     |   480 | 12137 |         240 |           240 |
| align-content                  |   479 | 11664 |         239 |           240 |
| align-baseline                 |   473 |  6367 |         235 |           238 |
| flex-grow                      |   475 |  8014 |         237 |           238 |
| flex-shrink                    |   475 |  8104 |         236 |           239 |
| flex-basis                     |   456 |  4047 |         222 |           234 |
| flex-basis-percent             |   426 |  2066 |         207 |           219 |
| size                           |   478 |  9095 |         238 |           240 |
| size-percent                   |   446 |  2899 |         215 |           231 |
| min-size                       |   470 |  5144 |         233 |           237 |
| min-percent                    |   470 |  5134 |         233 |           237 |
| max-size                       |   473 |  5136 |         236 |           237 |
| max-percent                    |   462 |  5239 |         227 |           235 |
| min-max-keyword                |   233 |  1540 |           0 |           233 |
| aspect-ratio                   |   465 |  4073 |         230 |           235 |
| box-sizing                     |   236 |  2111 |           0 |           236 |
| overflow                       |   234 |  2122 |           0 |           234 |
| position-absolute              |   449 |  2543 |         221 |           228 |
| position-static                |   230 |  1564 |           0 |           230 |
| position-relative-insets       |   476 |  6266 |         237 |           239 |
| inset-left-top-right-bottom    |   478 |  9040 |         238 |           240 |
| inset-start-end                |   228 |  1256 |           0 |           228 |
| inset-horizontal-vertical-all  |   236 |  1846 |           0 |           236 |
| margin                         |   479 |  9694 |         239 |           240 |
| margin-auto                    |   232 |  1547 |           0 |           232 |
| padding                        |   477 |  8359 |         237 |           240 |
| border                         |   469 |  7133 |         232 |           237 |
| gap                            |   472 |  6709 |         235 |           237 |
| gap-percent                    |   443 |  2052 |         216 |           227 |
| display-none                   |   206 |   710 |           0 |           206 |
| display-contents               |   217 |   813 |           0 |           217 |
| display-grid-lanes             |    70 |   318 |           0 |            70 |
| baseline-func                  |   121 |  1505 |           0 |           121 |
| measure                        |   444 |  2903 |         212 |           232 |
| grid-container                 |   125 |   581 |           0 |           125 |
| grid-tracks                    |   125 |   581 |           0 |           125 |
| grid-track-minmax              |   121 |   468 |           0 |           121 |
| grid-auto-tracks               |   107 |   327 |           0 |           107 |
| grid-auto-repeat               |   105 |   247 |           0 |           105 |
| grid-auto-flow                 |   119 |   427 |           0 |           119 |
| grid-template-areas            |   118 |   435 |           0 |           118 |
| grid-area                      |   104 |   364 |           0 |           104 |
| grid-line                      |   117 |   697 |           0 |           117 |
| grid-span                      |   118 |   576 |           0 |           118 |
| grid-auto-placement            |    85 |   156 |           0 |            85 |
| web-defaults                   |   111 |  2756 |          52 |            59 |
| point-scale                    |   384 |  9615 |         192 |           192 |
| errata                         |   240 |  6337 |           0 |           240 |
| exp-web-flex-basis             |    72 |  1906 |           0 |            72 |
| exp-fix-flex-basis-fit-content |    72 |  1905 |           0 |            72 |
| exp-grid-lanes                 |    72 |  1935 |           0 |            72 |

## Build

    cmake -S . -B build/det -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DNACAR_DETERMINISM=ON
    cmake --build build/det --target nacar_determinism
    build/det/nacar/determinism/nacar_determinism

`NACAR_DETERMINISM` is OFF by default. `.github/workflows/nacar-ci.yml` builds
the program on every platform with no floating-point flag: the library's build
[sets its own](../docs/reference/build.md#floating-point-contraction). Each job
uploads its total, and the last job fails unless every total is the recorded
one.

## Recorded hashes

[`expected-sha256.txt`](expected-sha256.txt) holds the totals that every build
must print: `total` on its first line and `depth` on its second. CI compares
with them, and so does:

```sh
ctest --test-dir <build> -L determinism --output-on-failure
```

A change that alters a hash is a spec fix or a defect
([decision 0004](../docs/decisions/0004-determinism-and-floating-point.md)). To
record a new one on purpose:

1. Run the program before and after the change and compare the `tree` or
   `depth-tree` lines.
2. Explain every tree that changes, in the commit message.
3. Check that GCC and Clang, Debug and Release, print the same new total.
4. Write that total on its line of `expected-sha256.txt`, in the same commit as
   the change.

Do not copy a new total without step 2: the file exists so that a change of
results is never silent.

## Floating-point findings

The engine calls only exact libm functions: `round`, `floor`, `ceil`, `trunc`
and `copysign` (`yoga/algorithm/PixelGrid.cpp`, `grid/AutoRepeat.cpp`). Basic
arithmetic is correctly rounded under IEEE 754. So fused multiply-add
contraction is the one known source of cross-compiler differences.

Measured locally with GCC 16.2.1, Clang 23.1.5 and CMake 3.31.6, on x86-64 with
FMA:

| build                                                      | total sha256                                                       |
| ---------------------------------------------------------- | ------------------------------------------------------------------ |
| GCC 16.2.1, Debug, `-ffp-contract=off`                     | the [recorded hash](expected-sha256.txt)                           |
| GCC 16.2.1, Release, `-ffp-contract=off`                   | same                                                               |
| Clang 23.1.5, Debug, `-ffp-contract=off`                   | same                                                               |
| Clang 23.1.5, Release, `-ffp-contract=off`                 | same                                                               |
| Clang 23.1.5, Debug, ASan and UBSan, `-ffp-contract=off`   | same, no sanitizer report                                          |
| GCC 16.2.1, Release, `-ffp-contract=fast -march=x86-64-v3` | `0ab515820c9ee55f720dbc5595e4904606fee444d76f51b8144686be02e26c9b` |

All four non-FMA builds give the same output on every line, per tree and in
total, and `unlaid-nodes` and `nan-or-inf` are 0 in each.

This comparison is of 2026-12-17, when the recorded total was `c542720f...`.
Later changes to the layout moved the record; each one says which trees in
[changes from upstream](../docs/changes-from-upstream.md). The table's last row
is a library built without that option, before the library set it.

With contraction on and FMA enabled, 105 of 480 trees differ: 72 of the first
240 and 33 of trees 240 to 479. Within trees 240 to 479, the share of trees
with a given feature that differs runs from 4.2% (`exp-grid-lanes`,
`display-grid-lanes`) to 15.5% (`display-none`), against 13.8% for those trees
overall. The first 240 trees differ more often, 30%. No new feature stands out.
The library's build therefore
[turns contraction off](../docs/reference/build.md#floating-point-contraction).
With GCC, `-march=x86-64-v3` and no contraction flag, it now gives the same
hash as the builds above.

The Clang builds above used libstdc++, because libc++ was not installed for
these runs. CI builds Clang on Linux with libc++, as upstream does,
except the sanitizer job, which links libstdc++ (see `nacar-ci.yml`).

## Not in the corpus

Width, height and flex-basis keyword values (`max-content`, `fit-content`,
`stretch`); percent insets, margins and paddings beyond the original corpus;
`YGNodeSetIsReferenceBaseline`; `YGNodeSetNodeType`; min-content measure
functions; and item placement inside grid-lanes containers.
