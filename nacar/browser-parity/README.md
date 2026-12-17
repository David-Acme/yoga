# Browser parity check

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
  (ctest: 1670 passed, 1 skipped).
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

## Disabled and skipped tests

| Test                                 | Fixture                                                               | Assertions | Yoga disagrees on                                                                         | Current Chromium and Yoga agree |
| ------------------------------------ | --------------------------------------------------------------------- | ---------- | ----------------------------------------------------------------------------------------- | ------------------------------- |
| `grid_percent_items_nested_moderate` | `gentest/fixtures/grid/taffy/grid_percent_items_nested_moderate.html` | 24         | 1 (line 51, LTR width of `root / root_child0 / root_child0_child0`: Chromium 38, Yoga 39) | no                              |

It carries `data-disabled="true"`, so gentest emits it as
`DISABLED_grid_percent_items_nested_moderate`: it compiles, and GoogleTest does
not run it. The fixture comment ties it to issue #2215: Chromium truncates
percentage lengths to 1/64 px.

## Limits

- The extractor (`gentest/src/buildLayoutTree.ts`) rounds boxes to whole pixels.
  Sub-pixel drift below 0.5px per edge cannot appear in the diff.
- Only Chromium 157.0.8103.38 was tested.
- Java and JavaScript outputs were compared byte-for-byte with git, not built
  or executed. Five grid fixtures have no Java or JavaScript output, because
  their styles have no binding in those languages. This is upstream behaviour.
- `tests/generated/YGDisplayContentsTest.cpp` has no matching fixture. It is
  left unchanged.
- `nacar/browser-parity/package.json` is a JSON manifest and has no header,
  because JSON cannot carry comments. It sets `"type": "module"`, as gentest
  does, to avoid a module-type warning from the loader.

Copyright (c) nacar contributors. MIT license, as in the repository `LICENSE`.
