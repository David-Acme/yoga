# The engine against Taffy (2026-12-23)

> **Dated study.** Ours is `277eb85a` on `integrate`, the original Yoga is
> `b38f9324`, Taffy is 0.17.0 (2026-12-16) and the judge is Chrome 159. Measured
> on 2026-12-23 and 24. Branches that were not merged then are named as branches and do
> not count as ours. The tool and what its figures mean are in the
> [benchmark page](../reference/benchmark.md#against-taffy).

## Question

[Taffy](https://github.com/DioxusLabs/taffy) is a layout library in Rust with
flexbox, grid and block layout. Where is it better than this fork, where is it
worse, and is the comparison fair?

"Errata 0" is this engine with every correction on. "Default" is what
`YGConfigNew()` gives, errata 8184, which keeps old answers of Yoga. **A new user
gets the default.**

## Verdict

| Question                            | Errata 0        | Default         |
| ----------------------------------- | --------------- | --------------- |
| More of CSS                         | Taffy           | Taffy           |
| Chrome's boxes, web-platform-tests  | Taffy           | Taffy           |
| Chrome's boxes, our nine sets       | Taffy, in 7     | Taffy, in 8     |
| Chrome's boxes, Yoga's own fixtures | ours            | Taffy, by 11    |
| Work of a first layout, usual trees | ours            | ours            |
| Work after a change                 | ours            | ours            |
| Trees of 50 levels and more         | depends         | Taffy           |
| Memory of a tree                    | ours            | ours            |
| Size of the library                 | ours, see below | ours, see below |

Taffy gives the right box more often, and we give our box with less work. The first
is the larger gap: of the containers of the web-platform-tests that both can
express, Taffy has 97 % right and we have 82 %, or 81 % by default.

## Boxes

A tree is right when every box is within 0.1 px of Chrome's.

### Our sets

The first five are those of the [benchmark page](../reference/benchmark.md#against-upstream).
The others were made for single branches and are not in the repository.

| Set        |   Trees | Ours, errata 0 | Ours, default |  Taffy |
| ---------- | ------: | -------------: | ------------: | -----: |
| flex       |   8,000 |      **7,266** |         7,046 |  7,128 |
| percent    |   6,000 |          4,338 |         4,018 |  5,052 |
| baseline   |   8,000 |          5,086 |         4,830 |  7,515 |
| features   |  16,000 |         14,073 |        13,100 | 14,573 |
| content    |  16,000 |         13,385 |        12,440 | 13,949 |
| ratio      |  19,584 |          7,582 |         3,972 |  8,458 |
| automin    |  16,000 |         10,838 |         8,660 | 13,191 |
| baseline2  |  16,000 |         10,948 |        10,282 | 14,364 |
| text-grids |   6,000 |      **5,819** |     **5,819** |  5,694 |
| All        | 111,584 |         79,335 |        70,167 | 89,924 |

### The fixtures of each library

Each library ships trees with Chrome's answers.

| Fixtures                            | Trees | Ours, errata 0 | Ours, default | Taffy |
| ----------------------------------- | ----: | -------------: | ------------: | ----: |
| Yoga's                              | 3,140 |          3,119 |         2,837 | 2,848 |
| Taffy's, all                        | 7,360 |          3,994 |         3,890 | 7,356 |
| Taffy's, only what both can express | 4,524 |          3,994 |         3,890 | 4,524 |

### Web-platform-tests

Every outermost flex or grid container of `css-flexbox`, `css-grid`, `css-sizing`
and `css-align` (commit `f47791d1fa90`) is one tree, with the styles Chrome
computed. A tree is kept when Chrome, drawing it alone, gives the boxes it has in the
page: 8,033 containers of 2,242 pages. "Said" is how many the engine can express.

| Engine                                            |  Said | Right |        |
| ------------------------------------------------- | ----: | ----: | -----: |
| Ours, errata 0                                    | 5,908 | 4,785 | 81.0 % |
| Ours, default                                     | 5,908 | 4,631 | 78.4 % |
| Taffy, `TaffyTree` as published                   | 6,724 | 6,472 | 96.3 % |
| Taffy, an empty box laid out by its own `display` | 6,724 | 6,516 | 96.9 % |

On the 5,466 containers that both can express and that hold no image, ours has
4,493 right at errata 0 and 4,405 by default, and Taffy 5,322.

Our 1,123 misses at errata 0, by cause:

| Cause                                        | Containers |
| -------------------------------------------- | ---------: |
| An absolute child of a grid ignores its area |        587 |
| `start` and `end` in a flex container        |        121 |
| Other flex                                   |        121 |
| Images                                       |         91 |
| Text in a grid                               |         72 |
| Wrong as a root, right inside a box          |         47 |
| `aspect-ratio`                               |         45 |
| Baselines                                    |         26 |
| Others                                       |         13 |

An absolute box between two insets also ignores `margin: auto` and its alignment, so
`inset: 0; margin: auto` does not centre it. No set of ours and no container of these
tests showed it: a random search did.

## Speed

Instructions of one operation in user mode, on 25 trees. The ratio is ours over the
better of Taffy's two interfaces, so below 1 is less work for us. Only trees whose
boxes are equal in both count. The mean is geometric.

| Operation             | Errata 0: trees | Mean | Worst | We need more | Default: trees | Mean | Worst | We need more |
| --------------------- | --------------: | ---: | ----: | -----------: | -------------: | ---: | ----: | -----------: |
| First layout          |              22 | 0.65 |  1.31 |            2 |             20 | 0.85 |  73.2 |            3 |
| Nothing changed       |              22 | 0.00 |  0.01 |            0 |             20 | 0.00 |  0.01 |            0 |
| A leaf changes size   |              22 | 0.53 |  1.11 |            1 |             19 | 0.66 |  78.8 |            3 |
| A leaf changes style  |              22 | 0.37 |  1.11 |            1 |             20 | 0.66 |  85.3 |            3 |
| The root changes size |              22 | 0.45 |  1.31 |            2 |             17 | 0.43 |  0.98 |            0 |

- At errata 0 Taffy needs less in two scenes of PanGui, `fit_nesting` and
  `flex_expand_equal_weights`. A grid with texts (`grid-text-600`) also costs us 1.23
  times as much, with other boxes.
- By default it needs less in the deep trees. `super-deep-50` costs 73 times as much.
  `super-deep-100` did not finish in 40 seconds of processor time, so it is in no mean.
  The original Yoga has the same fault.

### Trees that double with every level

Named trees hide this fault, so 1,500 random patterns were repeated to 8 and to 16
levels. Boxes were not compared.

| First layout                               | Taffy | Ours, errata 0 | Ours, default |
| ------------------------------------------ | ----: | -------------: | ------------: |
| Median growth from 8 to 16 levels          |   2.2 |            2.1 |           2.1 |
| Patterns that grow more than 8 times       |    18 |             69 |            96 |
| Patterns that grow more than 30 times      |     7 |             24 |            44 |
| Median instructions at 16 levels, to Taffy |     1 |           0.53 |          0.49 |

We need half of Taffy's work on the usual pattern, and lose without limit on 2 to 3 %
of them. Taffy doubles too: its 7 patterns all have `align-items: baseline`.

## Memory and size

After the first layout a node holds 705 to 753 bytes in ours. That is 0.52 to 0.56 of
Taffy's low-level interface and 0.29 to 0.51 of `TaffyTree`.

| Library, bytes               | Native code | WebAssembly | WebAssembly, brotli |
| ---------------------------- | ----------: | ----------: | ------------------: |
| Ours                         |     490,092 |     290,761 |              81,985 |
| Original Yoga                |     328,969 |     228,854 |              63,842 |
| Taffy, flexbox and grid only |     698,293 |     426,881 |             112,688 |
| An empty Rust library        |     258,273 |          61 |                  52 |

The native row favours us. A Rust library carries its standard library, and ours uses
the C++ library of the system. Without that part Taffy is the smaller of the two, at
about 440,000 bytes. In WebAssembly both carry what they use, and ours is smaller.

## Is it fair?

### Rounding is the largest bias, and it favours us

Both libraries round to whole pixels unless told otherwise. Taffy rounds the whole
tree after every layout, and we round only what changed. The table above has rounding
on. Without it, on the same 22 trees:

| Operation             | Mean, rounding on | Mean, rounding off | We need more, on | We need more, off |
| --------------------- | ----------------: | -----------------: | ---------------: | ----------------: |
| First layout          |              0.65 |               0.72 |                2 |                 3 |
| Nothing changed       |              0.00 |               0.91 |                0 |                 4 |
| A leaf changes size   |              0.53 |               0.67 |                1 |                 4 |
| A leaf changes style  |              0.37 |               0.77 |                1 |                 4 |
| The root changes size |              0.45 |               0.88 |                2 |                 7 |

So most of our lead after a change is rounding. It is a real lead for a program that
uses Taffy's rounding, and not for one that rounds by itself.

The worst row without rounding, 79 times Taffy, is the first resize of `deep-auto-10000`.
It is not a fault. The first layout had no width, so nothing asked for the automatic
minimums, and the resize computes them once. The next resizes cost 9,435 instructions.
First layout and resize together are 92 million for us and 141 million for Taffy.

### What changes little

| Choice                                          | Effect on the first layout                                |
| ----------------------------------------------- | --------------------------------------------------------- |
| Ours with `-O3` and link-time optimisation      | 9 % less for us. The tables use `-O2`                     |
| Taffy with Cargo's default release profile      | 5 % more for Taffy. The tables use link-time optimisation |
| jemalloc in place of glibc, for both            | under 0.4 %                                               |
| `TaffyTree` in place of the low-level interface | 1.4 % more for Taffy                                      |

The tables give Taffy its best build and ours the one we ship.

### Who chose the trees

- **Our nine sets lean both ways.** We made them to find faults of this engine, which
  favours Taffy. They leave out what we cannot express, which favours us.
- **Each library's fixtures favour that library.** A fixture is there because the
  library passes it.
- **The web-platform-tests are the neutral ones,** written by browser makers. They lean to
  corner cases, so 81 % is not the share of an application that is right.
- **Images are counted apart.** The test gives both engines the same measure function.
  [Blitz](https://dioxuslabs.github.io/blitz/wptreport.json) sizes images itself, outside
  Taffy, so its results for them say nothing about Taffy.
- **`TaffyTree` measures every box without children as a leaf,** so an empty grid with
  fixed tracks is 0 by 0. Sent to the grid algorithm it is right, as in the second row
  of Taffy above.

### Instructions are not time

The machine was shared, so the tables count instructions. The cycles of the same runs
are in the tool's report and are less to be trusted. Nothing was measured on a phone.

## What others measured

| Source                                                                | What it says                                                                                                                                                                                         | What to know                                                                                                                |
| --------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| [Taffy's README](https://github.com/DioxusLabs/taffy)                 | Taffy 1.0 to 1.6 times as fast as Yoga 3.2.1 on nested trees, wide trees and absolute leaves, Yoga ahead on the three deep trees of random size, and Taffy far ahead on deep trees of automatic size | See below                                                                                                                   |
| [PanGui](https://www.pangui.io/blog/05-layout-rework-and-benchmarks/) | Yoga faster in seven of eleven scenes, Taffy 4 and 13 times as fast in the two that wrap                                                                                                             | `fit_nesting` takes Yoga half of Taffy's time there. We count more instructions for Yoga, with a later Taffy. Not explained |
| [silk-layout](https://github.com/julia-script/silk-layout/pull/1)     | Taffy 0.15.1 about 1.8 times as fast as Yoga over nine trees, 8.6 times on wrapping. Yoga ahead on three                                                                                             | It rebuilds the tree each time                                                                                              |
| [NitroUI](https://github.com/priemskiyyy/nitro-ui-taffy-layout)       | On phones a first layout is about 10 % faster with Taffy, and steps after a change 1.0 to 6.8 times as fast, except one that Yoga wins by 5 on a cheap phone                                         | It replaces Taffy's percentages, caching and rounding with Yoga's rules, so it is not plain Taffy                           |
| [Zed](https://github.com/zed-industries/zed/pull/67222)               | Built Taffy's tree again for every frame until November 2026. Keeping it saves 2 to 20 % of the instructions of a full refresh                                                                       | A cache helps only a program that keeps its tree                                                                            |
| [Servo](https://servo.org/blog/2026/10/09/august-in-servo/)           | CSS Grid, which it lays out with Taffy, is on by default since the August 2026 work                                                                                                                  |                                                                                                                             |

**The table in Taffy's README does not call Yoga as an application does.** Its
[helper](https://github.com/DioxusLabs/taffy/blob/v0.17.0/benches/src/yoga_helpers.rs)
gives Yoga an infinite width and height where the size is missing, and `auto` as
the default of `align-items`, which Yoga does not stretch. On the original Yoga, with
trees of the same shapes, that costs 26 % more instructions than a correct call on the deep trees of
automatic size, and 26 % fewer on the wide ones. So the table charges Yoga too
much in some rows and too little in others. The deep trees remain slow when Yoga
is called correctly. We did not run Yoga 3.2.1 through the Rust crate.

## What follows

Every row where Taffy is better is work for this engine. The largest that no branch
had when this was measured, by containers of the web-platform-tests:

- `start` and `end` in flex containers: 121.
- Text in a grid: 71.
- Images: 59 left. Yoga cannot be told that an item is an image.
- Grid items sized by a keyword or a ratio. A prototype gains 25 containers and loses 2,
  both with images. Taffy is no model here: of 542 cases written by hand it has 432 right,
  the prototype 538 and `277eb85a` 399.

## Not measured

- Taffy with fewer features, in speed, and Taffy built for size (`opt-level = "s"`).
- Cycles on a quiet machine, phones, and any compiler but GCC 16 for ours.
- Boxes after a change, in Taffy.
- Whether the boxes of the 1,500 patterns are right.
