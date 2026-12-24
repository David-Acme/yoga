# The cost of two cache checks

Still valid: the figures of recording at store time, which is what the code does.
The arrangements that compare on a hit are not in the code.

Question: can the two checks that
[keep limits](../decisions/0029-item-limits-in-the-cache-key.md) and
[moved sizes](../decisions/0030-moved-sizes-answer-one-request.md) out of the
cache cost nothing in trees that use neither?

Base: `d554f85a` (integrate `27af0062` and a test file). GCC, Release, the
scenarios of [the benchmark](../reference/benchmark.md):

```sh
python3 nacar/bench/run_scenarios.py scenarios --bench <build>/nacar/bench/nacar-bench --repeat 2 --out <dir>
python3 nacar/bench/run_scenarios.py compare --base <base dir> --head <dir>
```

Instructions above the base, in percent. `f` is flat, `n` nested, `t` text.

| Arrangement                                            | f 200 no-change | f 2000 full | n 200 no-change | n 2000 root-resize | t 2000 full |
| ------------------------------------------------------ | --------------: | ----------: | --------------: | -----------------: | ----------: |
| Both helpers in `Cache.cpp`, tail call                 |           +6.03 |       +0.32 |           +5.64 |              +1.84 |       +0.89 |
| A lookup that takes the entry, owner sizes compared    |           +3.34 |       +0.51 |           +3.12 |              +1.88 |       +1.53 |
| Container check only, no measured-node flag            |           +2.82 |       +0.19 |           +2.64 |              +1.72 |       +0.78 |
| A local helper kept out of line, no measured-node flag |           +2.95 |       +1.92 |           +2.76 |              +1.84 |       +0.12 |
| The whole owner check moved to `Cache.cpp`             |           +4.75 |       +0.19 |           +4.44 |              +2.63 |       +1.48 |
| Owner sizes compared first, flag tested first          |           +3.21 |       +0.32 |           +3.00 |              +1.89 |       +0.89 |
| The same, items tested for a percentage first (chosen) |           +3.21 |       +0.32 |           +3.00 |              +1.55 |       +0.85 |

Verdict: no arrangement is within 0.1% on all rows. The chosen one costs 25
instructions on a cache hit of a container, and under 2% on the other rows.

What moved the figures, besides the checks:

- GCC's inlining budget for `CalculateLayout.cpp`. The first version made
  `justifyMainAxis` inline and two measure functions not.
- GCC knows which registers a function of its own file uses, and keeps values in
  the others across the call. Once `isCachedForOwnerSize` calls anything, even
  as a tail call, its callers save them: 7 to 10 instructions on every hit,
  with no change in the caller's source.

## Recording at store time

The visit that stores an entry records what its result depends on in one byte,
so a hit tests the byte and reads no style. Against integrate `45542072`:

| Rows                    |     Instructions |
| ----------------------- | ---------------: |
| no-change               |   -3.4% to -9.6% |
| text                    |   -2.1% to -5.1% |
| nested, except 200 full |   -0.6% to -2.5% |
| flat leaf               |   -7.8% to -7.9% |
| flat full, root-resize  | +1.13% to +1.19% |
| nested 200 full         |           +0.45% |

The rows that rise store one or two entries for each node: the flex line walk
collects what each item reads, and each store writes the byte. Callgrind on flat
200 full gives about 12 instructions for each store and 5 for each item.

Cycles on hardware for the rows that rise, Zen 3, over 30 function orders:

| Row                  |         Cycles | Paired median | Instructions |
| -------------------- | -------------: | ------------: | -----------: |
| flat 200 full        | +1.30% ± 1.54% |        +1.60% |       +1.13% |
| flat 2000 full       | +2.16% ± 1.51% |        +2.87% |       +1.13% |
| flat 200 root-resize | +1.51% ± 1.52% |        +2.06% |       +1.19% |
| nested 200 full      | +0.65% ± 0.94% |        +0.60% |       +0.44% |

The layouts that store the most entries for their work cost more cycles, by
about as much as they cost instructions or more.

Verdict: taken. It is cheaper than the arrangements above on every hit.

## A bit for owner-dependent edges

A cache hit tests `Style::hasOwnerDependentEdges()`, one read of the style. A
bit of the byte can hold it instead. With the bit, against the same code without
it, no row improved, the flat full rows rose 0.24% and nested 200 full 0.19%:
the stores are more frequent than the hits that save the read. Rejected. Try
again if a hit of a node with such edges becomes common.

## Where the container tolerance lives

With `CacheReusesNearbySizes` a lookup allows 0.0001. The configuration can hold
that tolerance, or the lookup can test the errata when the sizes differ. The
held tolerance against the errata test: flat and nested rows from -0.03% to
+0.13%, text rows from -0.1% to -0.43%. The configuration holds it. `Config`
grows from 56 to 64 bytes.

## After the merge with rounding and flex bases

The merge of [flex bases from the request](../decisions/0026-flex-basis-from-the-request.md)
added a definiteness that every request of a node with items found before the
cache was looked up. That record rejects finding it another way until a form
needs no value on each request; the second change below is such a form. Three
changes pay for it, with the same output bit for bit:

- the node keeps the byte of its next entry as the visit runs, so a store copies
  it, and a hit on a container compares its two definiteness bits with one mask;
- the definiteness for flex bases is found on the first read, where that takes
  the item itself or its owner to tell;
- the children loop reads `FlexBasisKeptBetweenPasses` once, not for each child.

Arrangements of the second and third, instructions against `integrate`
`ada19dd8`. `n` is nested, `l` a list of rows, `clone` a clone with one leaf
changed.

| Arrangement                                             | n 10000 full | n 2000 full | l 2000 clone | l 2000 grow |
| ------------------------------------------------------- | -----------: | ----------: | -----------: | ----------: |
| Found on every request                                  |       -0.08% |      -0.23% |       -3.49% |     -52.20% |
| Request encoded in flags, found on the first read       |       +0.45% |      +0.16% |       -6.26% |     -53.99% |
| The same, read where the loop sets the dependency       |       +0.30% |      +0.02% |       -6.33% |     -54.04% |
| Deferred only under a defined owner height              |       +0.22% |      -0.01% |       -2.92% |     -51.84% |
| Deferred only for an exact height, flags                |       +0.26% |      +0.00% |       -6.65% |     -54.25% |
| Two deferred states, the rest settled at once           |       +0.17% |      -0.10% |       -6.82% |     -54.36% |
| The same, the resolver never inlined                    |       +0.24% |      -0.04% |       -6.66% |     -54.25% |
| Two states and the erratum read once a container (code) |       -0.22% |      -0.53% |       -6.96% |     -54.45% |

`[[unlikely]]` on the two places that resolve the value changed no count.
`[[gnu::cold]]` on the resolver gained nothing.

Verdict: the last row. The errata read saves far more than its two loads: one
live pointer fewer in a force-inlined loop changes how the loop is compiled.

Against `integrate` `f1255c32`, with the last row: 60 of the 67 bench rows take
fewer instructions and 7 take more.

| Rows                   | Instructions | What they pay for                                      |
| ---------------------- | -----------: | ------------------------------------------------------ |
| flat full              |       +0.14% | the byte of each entry and the exact comparison, below |
| flat root resize       |       +0.31% | the same, about 15 instructions a leaf                 |
| percent 200 root noise |      +16,569 | one more pass of a root, whose old answer was wrong    |

A leaf that is visited now writes the byte of its next entry from what its
style reads of its owner, and a container size is compared with the
configuration's tolerance, which is 0, in place of the fixed 0.0001. Both are
what the fixes need. The last row is
[exact sizes](../decisions/0031-containers-exact-sizes.md#consequences).
