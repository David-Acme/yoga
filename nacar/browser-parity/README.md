# Browser parity check

The results and versions on this page were measured on 2026-12-17.

Compares Yoga's layout against the browser for the `gentest` fixtures, and
classifies every expectation that a current Chromium changes. It runs headless
Chromium through the system `/usr/bin/chromium` and `/usr/bin/chromedriver`,
regenerates `tests/generated`, diffs the result against the committed tree,
and records what Yoga computes for each changed or disabled test.

## Result

- Current Chromium regenerates all 239 fixtures byte-for-byte identical to the
  committed `tests/generated`, `java` and `javascript` outputs. No expectation
  changed, so there is no browser drift to classify.
- Yoga passes every enabled generated test against those expectations
  (ctest: 1671 tests, 100% passed; the disabled test is listed as not run).
- One disabled test, `grid_percent_items_nested_moderate`, still disagrees
  with current Chromium. Yoga produces 39 where Chromium and the committed
  expectation give 38 (see the disabled table below). It is not a
  re-enable candidate yet.

## Versions

| Component                                                         | Version                                              |
| ----------------------------------------------------------------- | ---------------------------------------------------- |
| Chromium (`/usr/bin/chromium`, runs `/usr/lib/chromium/chromium`) | 157.0.8103.38                                        |
| ChromeDriver (`/usr/bin/chromedriver`)                            | 157.0.8103.38                                        |
| Node.js                                                           | v24.18.0                                             |
| yarn (pinned by `yarn.lock` `# yarn lockfile v1`)                 | 1.22.22, via corepack                                |
| selenium-webdriver / selenium-manager                             | 4.41.0 / 0.4.41                                      |
| GCC                                                               | 16.2.1                                               |
| CMake / Ninja                                                     | 4.5.0 / 1.13.2                                       |
| GoogleTest                                                        | v1.18.0 (FetchContent, as in `tests/CMakeLists.txt`) |

## Reproduce

Run from the worktree root. Scratch files stay under `build/scratch-browser/`.
Chromium aborts with `Socket path too long` when its singleton socket under
`TMPDIR` exceeds the 107 bytes a Unix socket path allows; in a deep checkout,
point `TMPDIR` at a shorter directory such as `$WT/build/t`.
Node.js v24 must be on `PATH`, and `/usr/bin` must provide `chromium` and
`chromedriver`.

```sh
export WT=$(pwd)
unset DISPLAY WAYLAND_DISPLAY
export TMPDIR=$WT/build/scratch-browser/tmp && mkdir -p "$TMPDIR"
export COREPACK_HOME=$WT/build/corepack COREPACK_ENABLE_DOWNLOAD_PROMPT=0
export YARN_CACHE_FOLDER=$WT/build/yarn-cache npm_config_cache=$WT/build/npm-cache
export SE_OFFLINE=true

corepack yarn@1.22.22 install --frozen-lockfile --non-interactive

corepack yarn@1.22.22 workspace gentest run gentest --pool-size 2

cd gentest
node --disable-warning=ExperimentalWarning --loader=babel-register-esm ../nacar/browser-parity/check-browser.ts
cd ..

cmake -S . -B build/gcc-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
CCACHE_DISABLE=1 cmake --build build/gcc-debug
ctest --test-dir build/gcc-debug/tests -j 2

mkdir -p build/scratch-browser/committed
git archive HEAD tests/generated | tar -x -C build/scratch-browser/committed

cd gentest
P="node --disable-warning=ExperimentalWarning --loader=babel-register-esm ../nacar/browser-parity/parity.ts"
$P compare --old-dir ../build/scratch-browser/committed/tests/generated --new-dir ../tests/generated --json ../build/scratch-browser/compare.json
$P yoga --new-dir ../tests/generated --fixtures grid_percent_items_nested_moderate \
  --work ../build/scratch-browser/yoga --build ../build/gcc-debug --json ../build/scratch-browser/yoga.json
$P classify --old-dir ../build/scratch-browser/committed/tests/generated --new-dir ../tests/generated \
  --yoga ../build/scratch-browser/yoga.json --json ../build/scratch-browser/classify.json
```

`yoga` needs the fixture list of every file with a changed expectation, plus
the disabled ones. Pass them comma-separated to `--fixtures`. It rebuilds each
test with the `DISABLED_` prefix removed and each `ASSERT_FLOAT_EQ` replaced by a
recorder that prints Yoga's value at the same line, then links the scratch
binary against `build/gcc-debug/yoga/libyogacore.a` and `build/gcc-debug/lib`.

## Binaries and driver

- Selenium Manager resolves the driver and browser from `PATH` when
  `SE_OFFLINE=true`. With `/usr/bin` on `PATH` it returns `driver_path`
  `/usr/bin/chromedriver` and `browser_path` `/usr/bin/chromium` and downloads
  nothing. Selenium passes the browser path to Chrome as its binary, so no code
  change selects the binaries.
- `gentest/src/cli.ts` writes its scratch HTML with `tmpdir()`, which reads
  `TMPDIR`, instead of a hardcoded `/tmp`. Without `TMPDIR` the behaviour is
  unchanged.
- `--pool-size 2` caps the Chrome pool at two instances.

## Fonts

`check-browser.ts` loads the real `test-template.html` with the
`gentest/fonts/Ahem.ttf` face. Ahem reports `status: loaded`. Ten `X` glyphs at
10px measure 100px with Ahem and 72.21875px with a fallback font, so Chrome
used Ahem for the text fixtures.

## Determinism

Two full regenerations (`--pool-size 2`) produced identical trees:
`diff -r` of the `cpp` (240 files), `java` (235) and `js` (235) output
directories reported no difference. Regeneration took 24 seconds.

## Classification

Classes: (a) browser drift, Yoga matches the committed value; (b) the committed
value was wrong, Yoga matches the new Chromium; (c) Yoga matches neither, or the
test is disabled, or it enables an experimental feature.

Current Chromium against committed expectations (`classify.json`):

| Class                                              | Count |
| -------------------------------------------------- | ----- |
| (a) browser drift                                  | 0     |
| (b) committed expectation wrong                    | 0     |
| (c) Yoga matches neither / disabled / experimental | 0     |

No expectation changed, so the ten most significant cases are empty.

Negative control: the same pipeline with the Ahem font file removed from a
copy of `gentest` (`build/scratch-browser/control`). It changes 176 expectations
in 12 fixtures. All 176 classify as (a), because Yoga keeps the committed
values. This shows that the compare and classify steps detect drift and that
the font is what keeps the regeneration stable.

## Disabled tests

| Test                                 | Fixture                                                               | Assertions | Yoga disagrees on                                                                         | Current Chromium and Yoga agree |
| ------------------------------------ | --------------------------------------------------------------------- | ---------- | ----------------------------------------------------------------------------------------- | ------------------------------- |
| `grid_percent_items_nested_moderate` | `gentest/fixtures/grid/taffy/grid_percent_items_nested_moderate.html` | 24         | 1 (line 51, LTR width of `root / root_child0 / root_child0_child0`: Chromium 38, Yoga 39) | no                              |

It carries `data-disabled="true"`, so gentest emits it as
`DISABLED_grid_percent_items_nested_moderate`: it compiles, and GoogleTest does
not run it. The fixture comment ties it to issue #2215: Chromium truncates
percentage lengths to 1/64 px.

## Limits

- The extractor (`gentest/src/buildLayoutTree.ts`) rounds boxes to whole pixels.
  Sub-pixel drift below 0.5px per edge cannot appear in the diff. The
  sub-pixel section below measures the unrounded geometry.
- Only Chromium 157.0.8103.38 was tested.
- Java and JavaScript outputs were compared byte-for-byte with git, not built
  or executed. Five grid fixtures have no Java or JavaScript output, because
  their styles have no binding in those languages. This is upstream behaviour.
- `tests/generated/YGDisplayContentsTest.cpp` has no matching fixture. It is
  left unchanged.
- `nacar/browser-parity/package.json` is a JSON manifest and has no header,
  because JSON cannot carry comments. It sets `"type": "module"`, as gentest
  does, to avoid a module-type warning from the loader.

## Sub-pixel parity

`gentest` rounds every box to whole pixels, so the rounded tests cannot show
drift below 0.5px. This section compares the unrounded geometry of both sides
for all 239 fixtures, in LTR and RTL, and records the device scale factor.

- Chromium: `fractional.ts` reads `getBoundingClientRect()` differences, relative
  to the parent, with no rounding. Scale 1 uses `gentest`'s `ChromePool`. Scales
  1.5 and 2 use a pool with the same flags and another
  `--force-device-scale-factor`, because `ChromePool` fixes the factor to 1. The
  walk leaves the DOM in the state `buildLayoutTree` leaves it, and every node is
  checked against `buildLayoutTree` after rounding: 10878 of 10878 nodes agree at
  each factor.
- Yoga: `parity.ts yoga --point-scale 0` rebuilds each generated test with
  `DISABLED_` prefix removed, each `ASSERT_FLOAT_EQ` replaced by a printer, and
  `YGConfigSetPointScaleFactor(config, 0)` added on the `YGConfigNew()` line, so
  line numbers do not move. A C++ driver would re-implement `CssToYoga.ts`, while
  the generated tests are the trees that `gentest` emits.
- Compare: `parity.ts subpixel` keys each assertion by fixture, test, direction,
  node path and property. A value is exact at 1/64px or less (Chromium's
  LayoutUnit), sub-pixel above 1/64px and below 0.5px, and whole-pixel at 0.5px
  or more.

### Result at device scale 1

| Class                             | Assertions | Fixtures |
| --------------------------------- | ---------- | -------- |
| exact (within 1/64px)             | 43480      | 232      |
| sub-pixel (above 1/64, below 0.5) | 32         | 7        |
| whole-pixel (0.5px or more)       | 0          | 0        |

43512 assertions: 10878 boxes times four properties (left, top, width, height)
in both directions. Every assertion has a Chromium box and a Yoga value, and
every box has an assertion. `YGDisplayContentsTest` has no fixture and is not
compared. Of the 10878 boxes, 380 (in 27 fixtures) have a fractional value, and
all 147 distinct fractional values lie on the 1/64px grid.

Fixtures with sub-pixel rows (largest difference in parentheses):

| Fixture                                                 | Sub-pixel | Largest  |
| ------------------------------------------------------- | --------- | -------- |
| `grid_align_content_space_around_with_padding_border`   | 6         | 0.026047 |
| `grid_justify_content_space_around_with_padding_border` | 6         | 0.026047 |
| `grid_align_content_space_around`                       | 6         | 0.026031 |
| `grid_justify_content_space_around`                     | 6         | 0.026032 |
| `grid_percent_items_width_and_margin`                   | 2         | 0.025000 |
| `YGGridContentAlignmentTest`                            | 2         | 0.020782 |
| `grid_percent_items_nested_moderate` (disabled)         | 4         | 0.019749 |

The 20 largest differences, all sub-pixel, all LTR/RTL pairs of grid tracks
under `space-around`. Chromium's value is the 1/64px grid value and Yoga's is the
exact fraction (for example 41/64 = 118.640625 against 2/3 offset
118.666672). `Node` is the path of `root_child` indices from the test root.
Children carry no `style` attribute, so the CSS involved is the container's:

| #   | Fixture (test)                                          | Dir | Node                 | Property | Chromium   | Yoga       | Diff     |
| --- | ------------------------------------------------------- | --- | -------------------- | -------- | ---------- | ---------- | -------- |
| 1   | `grid_align_content_space_around_with_padding_border`   | LTR | `root / root_child6` | Top      | 118.640625 | 118.666672 | 0.026047 |
| 2   | same                                                    | LTR | `root / root_child7` | Top      | 118.640625 | 118.666672 | 0.026047 |
| 3   | same                                                    | LTR | `root / root_child8` | Top      | 118.640625 | 118.666672 | 0.026047 |
| 4   | same                                                    | RTL | `root / root_child6` | Top      | 118.640625 | 118.666672 | 0.026047 |
| 5   | same                                                    | RTL | `root / root_child7` | Top      | 118.640625 | 118.666672 | 0.026047 |
| 6   | same                                                    | RTL | `root / root_child8` | Top      | 118.640625 | 118.666672 | 0.026047 |
| 7   | `grid_justify_content_space_around_with_padding_border` | LTR | `root / root_child2` | Left     | 134.640625 | 134.666672 | 0.026047 |
| 8   | same                                                    | LTR | `root / root_child5` | Left     | 134.640625 | 134.666672 | 0.026047 |
| 9   | same                                                    | LTR | `root / root_child8` | Left     | 134.640625 | 134.666672 | 0.026047 |
| 10  | same                                                    | RTL | `root / root_child2` | Left     | 49.359375  | 49.333328  | 0.026047 |
| 11  | same                                                    | RTL | `root / root_child5` | Left     | 49.359375  | 49.333328  | 0.026047 |
| 12  | same                                                    | RTL | `root / root_child8` | Left     | 49.359375  | 49.333328  | 0.026047 |
| 13  | `grid_justify_content_space_around`                     | RTL | `root / root_child2` | Left     | 13.359375  | 13.333344  | 0.026032 |
| 14  | same                                                    | RTL | `root / root_child5` | Left     | 13.359375  | 13.333344  | 0.026032 |
| 15  | same                                                    | RTL | `root / root_child8` | Left     | 13.359375  | 13.333344  | 0.026032 |
| 16  | `grid_align_content_space_around`                       | LTR | `root / root_child6` | Top      | 146.640625 | 146.666656 | 0.026031 |
| 17  | same                                                    | LTR | `root / root_child7` | Top      | 146.640625 | 146.666656 | 0.026031 |
| 18  | same                                                    | LTR | `root / root_child8` | Top      | 146.640625 | 146.666656 | 0.026031 |
| 19  | same                                                    | RTL | `root / root_child6` | Top      | 146.640625 | 146.666656 | 0.026031 |
| 20  | same                                                    | RTL | `root / root_child7` | Top      | 146.640625 | 146.666656 | 0.026031 |

The containers' CSS:

- `grid_align_content_space_around_with_padding_border`: `height: 200px; width: 200px; display: grid; grid-template-columns: 40px 40px 40px; grid-template-rows: 40px 40px 40px; align-content: space-around; padding: 10px 20px 30px 40px; border-width: 2px 4px 6px 8px;`
- `grid_justify_content_space_around_with_padding_border`: the same, with `justify-content: space-around` in place of `align-content`.
- `grid_align_content_space_around` and `grid_justify_content_space_around`: the same grid without padding or border.

The offset is about 1.7/64px, more than one LayoutUnit, so it probably comes from
how the free space is distributed, not from the last rounding step. The Blink
source was not checked for this.

No raw difference reaches 0.5px. The rounded tests still show one disagreement:
the disabled `grid_percent_items_nested_moderate`, line 51, the width of
`root / root_child0 / root_child0_child0`. Chromium's box is 38.40625px wide and
Yoga's is 38.412px, a raw gap of 0.006px. The right edges are 48.484 and 48.5,
which round to 48 and 49. A rounded disagreement can therefore come from a raw
gap below 1/64px when an edge sits on a rounding boundary. `parity.ts rounded`
checks the default point scale: 43512 assertions, 0 missing, and 1 mismatch,
that same disabled assertion.

### Device scale factor

Chromium's CSS-pixel layout depends on `--force-device-scale-factor`. Each
factor's boxes are compared with the factor 1 boxes (43512 values each):

| Factor | Values beyond float noise | Values beyond 1/64px | Largest | Fixtures |
| ------ | ------------------------- | -------------------- | ------- | -------- |
| 1.5    | 1053                      | 630                  | 10px    | 24       |
| 2      | 277                       | 2                    | 1px     | 1        |

At 1.5, text wrapping changes a block height in `YGIntrinsicSizeTest`
(70px to 80px), and static positions in `YGStaticPositionTest` move by up to
1.667px. At 2, `grid_auto_fill_zero_sized_columns` in `YGGridAutoRepeatTest`
moves a column by 1px.

Against the factor-1 expectations, the classes change as follows (Yoga has no
device scale, so the same values are compared at each factor):

| Factor | Exact | Sub-pixel | Whole-pixel | Whole-pixel in enabled tests |
| ------ | ----- | --------- | ----------- | ---------------------------- |
| 1      | 43480 | 32        | 0           | 0                            |
| 1.5    | 42900 | 329       | 283         | 281 (15 fixtures)            |
| 2      | 43506 | 4         | 2           | 2 (`YGGridAutoRepeatTest`)   |

Of the 283 whole-pixel rows at 1.5, 211 differ by 0.667px (one device pixel at
that factor), 28 by 1px, 42 by 1.667px and 2 by 10px.
The committed expectations describe factor 1 only, so a fractional nacar scale
needs its own reference data.

### Determinism and checks

- Chromium: each factor was run twice, and the JSON outputs were identical
  (`cmp`). The three factors were run with `--pool-size 2`.
- Yoga: every point-scale-0 binary was run twice. The 43512 value lines were
  identical (`cmp`).
- Classification: the `subpixel` JSON was identical across two runs for each factor.
- Ahem: `check-browser.ts` reports `status: loaded`, and the Ahem probe measures
  100px against 72.21875px for the fallback.
- Regeneration: `tests/generated`, `java` and `javascript` are byte-identical to
  the committed tree (`git status` shows no change).
- ctest with `-j 2`: 1671 tests, 100% passed, and
  `grid_percent_items_nested_moderate` listed as not run (disabled).

### Reproduce

Run from the worktree root. Scratch files stay under `build/scratch-subpixel/`.
The `TMPDIR` note above applies.
The commands follow the ones above, and each Chromium run uses a pool of two.

```sh
export WT=$(pwd)
unset DISPLAY WAYLAND_DISPLAY
export S=$WT/build/scratch-subpixel
export TMPDIR=$S/tmp && mkdir -p "$TMPDIR"
export COREPACK_HOME=$WT/build/corepack COREPACK_ENABLE_DOWNLOAD_PROMPT=0
export YARN_CACHE_FOLDER=$WT/build/yarn-cache npm_config_cache=$WT/build/npm-cache
export SE_OFFLINE=true
FIX=$(cd gentest/fixtures && find . -name '*.html' | sed 's|.*/||; s|\.html$||' | sort | paste -sd, -)

corepack yarn@1.22.22 install --frozen-lockfile --non-interactive
cd gentest
P="node --disable-warning=ExperimentalWarning --loader=babel-register-esm ../nacar/browser-parity/parity.ts"
node --disable-warning=ExperimentalWarning --loader=babel-register-esm src/cli.ts --pool-size 2
node --disable-warning=ExperimentalWarning --loader=babel-register-esm ../nacar/browser-parity/check-browser.ts
for s in 1 1.5 2; do
  node --disable-warning=ExperimentalWarning --loader=babel-register-esm ../nacar/browser-parity/fractional.ts \
    --scale $s --pool-size 2 --json $S/chrome-$s.json
done
cd ..

cmake -S . -B build/gcc-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
CCACHE_DISABLE=1 cmake --build build/gcc-debug
ctest --test-dir build/gcc-debug/tests -j 2

cd gentest
$P yoga --new-dir ../tests/generated --fixtures "$FIX" --work $S/yoga-p0 \
  --build ../build/gcc-debug --point-scale 0 --json $S/yoga-p0.json
$P yoga --new-dir ../tests/generated --fixtures "$FIX" --work $S/yoga-p1 \
  --build ../build/gcc-debug --json $S/yoga-p1.json
$P rounded --new-dir ../tests/generated --yoga $S/yoga-p1.json
for s in 1 1.5 2; do
  $P subpixel --new-dir ../tests/generated --chrome $S/chrome-$s.json \
    --yoga $S/yoga-p0.json --json $S/classify-$s.json
done
$P dsf --base $S/chrome-1.json --other $S/chrome-1.5.json
$P dsf --base $S/chrome-1.json --other $S/chrome-2.json
cd ..
```

The `yoga` runs rebuild all 239 fixtures, which takes about 20 minutes each.
`subpixel` exits with an error if any assertion lacks a Chromium box or a Yoga
value, or if any Chromium box lacks an assertion.

### Limits (sub-pixel)

- Only Chromium 157.0.8103.38 was tested, and only the three device scale
  factors above.
- The tolerance is Chromium's LayoutUnit. Yoga's own float error on these values
  was not measured on its own.
- The Yoga side is point scale 0. The default point scale is checked by
  `rounded` against the committed expectations, not by `subpixel`.
- Disabled and experimental tests are included, and `subpixel` marks them in its
  output. Java and JavaScript are not part of this check.

Copyright (c) nacar contributors. MIT license, as in the repository `LICENSE`.
