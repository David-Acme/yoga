# Triage of react/yoga open issues and pull requests

> **Dated study.** Date: 2026-12-17. Base: `fbcd93eb` (upstream `b38f9324` plus `NACAR.md`). The text is kept as written. Local worktree names were removed on 2026-12-21.
>
> **Still valid:** the diagnoses, reproductions and pull request checks of the upstream items, at that base. None of the upstream pull requests it lists has been merged into `integrate`.
>
> **Overtaken:** the allocation per flex line (#2232) is gone, see [changes from upstream](../changes-from-upstream.md). The errata list in the configuration rule is owned by the [errata registry](../reference/errata.md). Work ahead is in [plans](../plans/2026-12-21-roadmap.md).
>
> `build/...` paths name scratch files that were never committed. The nacar features it lists were read from a nacar branch that was not merged.

Scope: all 193 open items of `react/yoga` (112 issues, 81 pull requests) as
listed by the GitHub API on 2026-12-17. Read-only: GitHub was only read
(`gh api`, and `git fetch` of `refs/pull/N/head` to a local FETCH_HEAD); nothing
was posted, commented, reacted to or pushed.

Base: branch `triage` at `fbcd93eb`, which is `nacar` (upstream `b38f9324`
plus `NACAR.md`). Build: GCC 16.2.1, Debug, in `build/gcc-debug`,
`cmake --build` without `-j`. The baseline run gives 1671 tests, 1 skipped
(`YogaTest.grid_percent_items_nested_moderate`), 0 failed.

Configuration rule: nacar does not call `YGConfigSetErrata`, so every
reproduction runs with the default errata set from `yoga/config/Config.h`
(`MinSizeUndefinedInsteadOfAuto`, `FlexFactorSumBelowOneIgnored`,
`ContentSizedPercentWidthUnresolved`, `FlexItemPercentMinMaxAgainstContainerOwner`
and others). Where an issue needs an erratum cleared, the section says so and
a default-config variant is given where one was run.

## How to read this file

- Table: one row per item. Area and kind use the lists in the task. Area `block layout` is added
  for the stacked display-block pull requests, which do not fit the listed areas.
  Kinds
  `n/a` mark tooling, documentation, JavaScript, Java, Swift and question items
  that have no layout kind. Core is `yes` for `yoga/` C++ code and the C API.
- Reproduces on nacar: `yes` or `no` from a GoogleTest reproduction run on this
  worktree (the test asserts the expected value); `not applicable` when the
  item is a missing feature, a non-layout item, or the code path does not exist
  in this base (for example `display: block`, which this base does not have);
  `unclear` when no reproduction was run or the run did not decide the question.
- nacar relevance: `high`, `medium` or `low`, from the Yoga features nacar sets
  (`src/layout/yoga-style.cc` and `src/layout/layout-tree.cc` of
  an unmerged nacar branch). Those files set: display flex and none; position
  relative and absolute with inset; flex direction (all four), wrap (all
  three), justify (all six), align (auto, flex-start, center, flex-end, stretch,
  baseline and the three space values, space-evenly included), flex grow, shrink and basis; width,
  height, min and max (points, percent, auto); aspect ratio; padding; border;
  gap (row and column, points or percent); overflow; direction. nacar never sets
  margin, `display: contents`, `display: block`, or an errata or experimental
  feature. Grid is planned, so grid items are rated `high` where the bug is
  in grid.
- Recommendation: `apply the PR` (the PR fixes the item and is ready to apply,
  possibly after a port), `write a fix` (a fix is needed and the reproduction
  shows the cause), `needs a decision` (the owner must choose the behaviour or
  the scope), `not relevant to the core`, or `already fixed upstream` (the
  reproduction passes on this base).

## Method

1. Listed all open items with `gh api` (read-only GET requests) and saved every
   body to `build/bodies/` (scratch, not committed).
2. Classified every item from its body, its labels and its code. Read the
   code blocks of every item that had a concrete scenario.
3. Wrote GoogleTest reproductions in `tests/TriageReproScratch.cpp` (a temporary
   file, not committed, removed before the commit). Each test asserts the
   behaviour the issue expects, so a failing test means the bug reproduces.
   Built and ran them with `--gtest_filter=TriageRepro.*`. The observed values
   are printed on each run.
4. For every open pull request: fetched the diff (`Accept: application/vnd.github.diff`),
   ran `git apply --check` against the worktree, and for those that conflict
   ran `git merge-tree --write-tree` against the fetched PR head.
5. PR tests: patches that apply (or merge cleanly three-way) were applied in a
   scratch copy under `build/scratch/`, built incrementally and run with the
   full suite. Patches that conflict were not applied; the conflict files are
   listed.

Notes on the numbers: the differential fuzzer counts on the scratch log
of an earlier local experiment include NaN-versus-NaN mismatches,
because `sameLayout` compares floats with `==`. The counts are therefore upper
bounds. This was not re-run here (see the last section).

## 1. Summary table

One row per item, in number order. "Reproduces" is from a GoogleTest reproduction run in this worktree (section 2) where one was written; otherwise it is the classification from the body or the diff. "unclear" means not run or not decided.

| #    | Type  | Title                                                                                                          | Area                 | C++ core | Kind            | Reproduces     | nacar relevance                                        | Recommendation                                                                                                    |
| ---- | ----- | -------------------------------------------------------------------------------------------------------------- | -------------------- | -------- | --------------- | -------------- | ------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------- |
| 264  | issue | position: fixed support, want to make a view fullscreen.                                                       | absolute positioning | yes      | feature         | not applicable | low: nacar uses absolute position with inset           | needs a decision (position fixed)                                                                                 |
| 422  | issue | Experiment with smarter layout caching of container nodes                                                      | cache and relayout   | yes      | performance     | not applicable | high: nacar relayouts dirty nodes with a point scale   | needs a decision (smarter caching of container layouts)                                                           |
| 423  | issue | Experiment with concept of YGRemeasureFunc                                                                     | measure functions    | yes      | performance     | not applicable | high: nacar sets measure functions for text            | needs a decision (re-use of text measurements when constraints relax)                                             |
| 425  | issue | More fine grained dirty marking                                                                                | cache and relayout   | yes      | performance     | not applicable | high: nacar relayouts dirty nodes with a point scale   | needs a decision (finer dirty marking)                                                                            |
| 427  | issue | Fix flex-basis incompatibilities with the browsers                                                             | flex sizing          | yes      | wrong layout    | unclear        | high: nacar sets flex grow, shrink and basis           | needs a decision (flex-basis fixtures against browsers; gentest needs a browser)                                  |
| 441  | issue | left: auto and alike                                                                                           | absolute positioning | yes      | API             | no             | low: nacar uses absolute position with inset           | already fixed upstream (left set to auto: YGNodeStyleSetPositionAuto exists and nacar uses it)                    |
| 451  | issue | Move test infra over to web defaults                                                                           | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (test infrastructure on web defaults)                                                    |
| 455  | issue | Padding on container parent is not applied to children                                                         | measure functions    | yes      | wrong layout    | unclear        | medium: nacar sets measure functions for text          | needs a decision (container padding not applied to children; 2017 log only)                                       |
| 470  | issue | Web Inconsistency: In some cases, text is unexpectedly collapsed                                               | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (text collapsed under flexGrow and flexShrink; playground only)                                  |
| 485  | issue | Failing web compatibility for combination of flexing, min/max width, and percentage flex basis                 | min and max          | yes      | wrong layout    | unclear        | medium: nacar sets min and max                         | needs a decision (min and max with percent flex basis; web-compat fixture)                                        |
| 570  | issue | Parent components ignore min-* and max-* values.                                                               | min and max          | yes      | wrong layout    | no             | high: nacar sets min and max                           | already fixed upstream (min-height above height: sibling at 50 as expected)                                       |
| 591  | issue | setBaselineFunction not working in JavaScript                                                                  | JS bindings          | no       | API             | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (setBaselineFunction in JavaScript)                                                      |
| 616  | issue | [Java] Outdated node layout values in custom baseline function                                                 | Java/Android         | no       | wrong layout    | unclear        | low: nacar does not use Java                           | not relevant to the core (stale layout values in a Java baseline function; see #659)                              |
| 620  | issue | Yoga Swift interface                                                                                           | Apple/Swift          | no       | API             | not applicable | low: nacar does not use Swift                          | not relevant to the core (Swift interface proposal)                                                               |
| 623  | issue | Getting the content dimensions of an overflow hidden/scroll node                                               | question             | no       | n/a             | not applicable | low: question, not a defect                            | not relevant to the core (content dimensions of overflow nodes)                                                   |
| 659  | PR    | Transfer current layout before calling baseline function                                                       | Java/Android         | no       | API             | not applicable | low: nacar does not use Java                           | not relevant to the core (baseline transfer in Java; conflicts)                                                   |
| 674  | issue | Unexpected Yoga calculation results when using min/max sizes for top/bottom or left/right nodes                | min and max          | yes      | wrong layout    | unclear        | medium: nacar sets min and max                         | needs a decision (min and max on rows and columns; long report, not run)                                          |
| 677  | issue | Aspect ratio does not respect min/max dimensions                                                               | aspect ratio         | yes      | wrong layout    | yes            | medium: nacar sets aspect ratio                        | write a fix (aspect ratio ignores max-width: 100 x 200 vs 100 x 50)                                               |
| 683  | issue | Child nodes shrink when parent node move across an axis                                                        | cache and relayout   | yes      | wrong layout    | no             | high: nacar relayouts dirty nodes with a point scale   | already fixed upstream (leaf width kept at 100 across 100 ancestor moves)                                         |
| 688  | PR    | Fix negative value rounding issue for nodes across an axis                                                     | pixel rounding       | yes      | wrong layout    | unclear        | high: nacar uses a point scale factor                  | needs a decision (rounding across an axis; reverted once; conflicts)                                              |
| 702  | PR    | Fixed rounding issues with YGRoundValueToPixelGrid and negative floats                                         | pixel rounding       | yes      | wrong layout    | unclear        | high: nacar uses a point scale factor                  | needs a decision (rounding with negative floats; conflicts)                                                       |
| 713  | issue | Missing documentation for baseline alignment                                                                   | docs                 | no       | n/a             | not applicable | low: documentation only                                | not relevant to the core (baseline documentation)                                                                 |
| 727  | issue | Layout wrong with measured nodes, max-width percentage and absolute position                                   | absolute positioning | yes      | wrong layout    | unclear        | medium: nacar uses absolute position with inset        | needs a decision (max-width percent in an absolute parent with text; fixture only)                                |
| 730  | issue | Web compatibility fails                                                                                        | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (web-compat fixture for min constraints when shrinking; needs gentest)                           |
| 734  | issue | Massive performance regression since commit fbd332d                                                            | flex sizing          | yes      | performance     | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (regression after an OOP refactor; 2018 benchmark, not re-measured)                              |
| 744  | PR    | Fix test failure about zero_size_with_child                                                                    | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (zero-size test fix; conflicts)                                                          |
| 750  | issue | Failed to execute "setPosition": Unsupported unit 'auto'                                                       | JS bindings          | no       | API             | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (setPosition auto in JavaScript)                                                         |
| 858  | PR    | minus total outer flex basis for available width or height, when compute flex basis for children               | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (outer flex basis subtracted for a label; iOS report; conflicts)                                 |
| 867  | issue | [Feature] Support CSS Grid                                                                                     | grid                 | yes      | feature         | not applicable | high: nacar plans grid; not set today                  | needs a decision (support CSS Grid)                                                                               |
| 892  | issue | Layout problem related flex                                                                                    | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (flex problem; no reproduction data)                                                             |
| 901  | issue | both YGRoundToPixelGrid and YGRoundValueToPixelGrid accumulated errror                                         | pixel rounding       | yes      | wrong layout    | unclear        | high: nacar uses a point scale factor                  | needs a decision (accumulated error in YGRoundToPixelGrid; dump-only report)                                      |
| 902  | PR    | [bugfix] rm duplication process dimension                                                                      | pixel rounding       | yes      | wrong layout    | unclear        | high: nacar uses a point scale factor                  | needs a decision (accumulated rounding error; old; conflicts)                                                     |
| 931  | issue | Flex-shrink, has a bug, when canvas is small than all items, Item gets default, not small size.                | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (flex-shrink on a small canvas; URL-only report)                                                 |
| 967  | issue | max-height, flex-grow don't work well together -- incorrect size calculations / unallocated space              | min and max          | yes      | wrong layout    | no             | high: nacar sets min and max                           | already fixed upstream (max-height with flex-grow: 20 and 80 as expected)                                         |
| 1003 | issue | Incorrect cached child size is used because YGNodeCanUseCachedMeasurement() does not respect min/max dimension | cache and relayout   | yes      | wrong layout    | no             | high: nacar relayouts dirty nodes with a point scale   | already fixed upstream (cached child min and max percent: 12 as expected after resize)                            |
| 1014 | PR    | Fix margin auto with smaller parent lead to negative position                                                  | flex sizing          | yes      | wrong layout    | unclear        | low: nacar sets flex grow, shrink and basis            | needs a decision (auto margin with a smaller parent gives a negative position; old; conflicts)                    |
| 1015 | PR    | Fix wrong min-width percentage calculation for child                                                           | percentages          | yes      | wrong layout    | unclear        | medium: nacar sets percentage sizes                    | needs a decision (min-width percent resolved against the grandparent; old; conflicts)                             |
| 1016 | PR    | Fix absolute position when padding on parent in place                                                          | absolute positioning | yes      | wrong layout    | unclear        | high: nacar uses absolute position with inset          | needs a decision (absolute child with parent padding; old; conflicts)                                             |
| 1017 | PR    | Fix missing invalidation if owner has undefined dimensions                                                     | min and max          | yes      | wrong layout    | unclear        | medium: nacar sets min and max                         | needs a decision (invalidation when the owner size is undefined; old; conflicts)                                  |
| 1033 | issue | Flex shrink changes size with flex grow below 1                                                                | flex sizing          | yes      | wrong layout    | yes            | high: nacar sets flex grow, shrink and basis           | needs a decision (flex-grow below one: 75 with shrink 0, 50 with shrink 1; default errata ignores the sum)        |
| 1053 | issue | GetRight returns 0 even GetLeft, GetWidth and GetTop, GetHeight return correct values.                         | C API                | no       | API             | not applicable | low: nacar calls the C API                             | not relevant to the core (binding getter returns 0; wrapper-level report)                                         |
| 1058 | issue | Layout error when sets the width and height of percentage                                                      | percentages          | yes      | wrong layout    | unclear        | medium: nacar sets percentage sizes                    | needs a decision (percent width and height layout; HTML page report, not ported)                                  |
| 1097 | issue | [Feature request] support vw&vh units                                                                          | percentages          | no       | feature         | not applicable | low: nacar sets percentage sizes                       | not relevant to the core (vw and vh units are a host concern)                                                     |
| 1126 | issue | Support for min-content / max-content?                                                                         | min and max          | yes      | feature         | not applicable | medium: nacar sets min and max                         | needs a decision (min-content and max-content for max-width)                                                      |
| 1158 | issue | calculating layout does not set all properties                                                                 | C API                | yes      | wrong layout    | unclear        | low: nacar calls the C API                             | needs a decision (calculate does not set all properties; Kotlin report not ported)                                |
| 1161 | PR    | Stale flex basis value used with cached values                                                                 | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (stale flex basis with cached values; likely superseded by #2020)                                |
| 1194 | PR    | Add newer fixtures                                                                                             | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (fixture sync from flexlayout; conflicts)                                                |
| 1242 | issue | Java bindings for desktop                                                                                      | Java/Android         | no       | n/a             | not applicable | low: nacar does not use Java                           | not relevant to the core (Java bindings for desktop)                                                              |
| 1295 | issue | Make `aspectRatio` property spec compliant                                                                     | aspect ratio         | yes      | wrong layout    | unclear        | medium: nacar sets aspect ratio                        | needs a decision (aspect ratio spec fixtures; needs a browser for gentest)                                        |
| 1298 | issue | Add `YGMeasureModeMinContent` and support for computing min/max content sizes of nodes                         | flex sizing          | yes      | feature         | not applicable | medium: nacar sets flex grow, shrink and basis         | needs a decision (min-content and max-content sizes)                                                              |
| 1323 | issue | flex: 1 does not set flexGrow: 1                                                                               | flex sizing          | yes      | API             | unclear        | low: nacar sets flex grow, shrink and basis            | needs a decision (flex: 1 sets flexGrow only; web-defaults semantics)                                             |
| 1338 | issue | Evaluate Profile-Guided Optimization (PGO) on Yoga                                                             | build or packaging   | yes      | performance     | not applicable | high: not part of the layout core                      | needs a decision (profile-guided optimisation evaluation)                                                         |
| 1341 | issue | Build Yoga 2.0 as a shared library (partial implementation).                                                   | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (shared library build)                                                                   |
| 1358 | issue | Incorrect width of children when using align baseline and child in row as reference                            | baseline             | yes      | wrong layout    | unclear        | medium: nacar sets baseline alignment                  | needs a decision (baseline alignment changes child width; reporter's test not ported)                             |
| 1409 | issue | Yoga does not respect automatic minimum size for flexbox items                                                 | min and max          | yes      | wrong layout    | yes            | medium: nacar sets min and max                         | needs a decision (auto minimum off under default errata)                                                          |
| 1429 | issue | Support `Start` and `End` alignment keywords                                                                   | flex sizing          | yes      | API             | not applicable | medium: nacar sets flex grow, shrink and basis         | needs a decision (start and end alignment keywords)                                                               |
| 1455 | issue | Add `yoga::Style::resolve()` for ahead-of-time computed whole style                                            | flex sizing          | yes      | performance     | not applicable | medium: nacar sets flex grow, shrink and basis         | needs a decision (ahead-of-time style resolution)                                                                 |
| 1507 | issue | [JS] Move from embind to manual bindings                                                                       | JS bindings          | no       | API             | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (embind replaced by manual bindings)                                                     |
| 1523 | issue | Flex shorthand in UseWebDefaults should set basis to 0 instead of auto                                         | flex sizing          | yes      | API             | yes            | low: nacar sets flex grow, shrink and basis            | write a fix (flex shorthand gives NaN basis under web defaults)                                                   |
| 1528 | issue | top position is wrong when previous item's height is 0.5, on 3x scale screen                                   | pixel rounding       | yes      | wrong layout    | unclear        | medium: nacar uses a point scale factor                | needs a decision (top wrong after a 0.5 height at 3x; YogaKit report not ported)                                  |
| 1538 | issue | Proposal: Integrate with google/oss-fuzz for continuous fuzz testing?                                          | build or packaging   | no       | n/a             | not applicable | medium: not part of the layout core                    | not relevant to the core (oss-fuzz proposal)                                                                      |
| 1551 | issue | Add App Privacy Manifest?                                                                                      | Apple/Swift          | no       | n/a             | not applicable | low: nacar does not use Swift                          | not relevant to the core (Apple privacy manifest)                                                                 |
| 1552 | issue | `flexBasis` doesn't recalculate when rotating the screen                                                       | cache and relayout   | yes      | wrong layout    | unclear        | high: nacar relayouts dirty nodes with a point scale   | needs a decision (React Native rotation report; likely the #2019 family)                                          |
| 1574 | issue | Why can't we round node width/height directly in roundLayoutResultsToPixelGrid()?                              | pixel rounding       | yes      | API             | not applicable | high: nacar uses a point scale factor                  | needs a decision (why not round width and height directly; design question)                                       |
| 1624 | issue | Add a CMake option to not build the tests                                                                      | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (CMake option to skip tests; see #1935)                                                  |
| 1625 | issue | Add Conan badge                                                                                                | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (Conan badge)                                                                            |
| 1630 | issue | Discrepancy between playground and C++                                                                         | C API                | yes      | wrong layout    | unclear        | medium: nacar calls the C API                          | needs a decision (playground and C++ differ; likely a config difference; not ported)                              |
| 1649 | issue | Support justifyItems and justifySelf                                                                           | grid                 | yes      | feature         | not applicable | high: nacar plans grid; not set today                  | needs a decision (justifyItems and justifySelf missing)                                                           |
| 1660 | issue | Measurement of absolute-positioned nodes                                                                       | absolute positioning | yes      | wrong layout    | no             | high: nacar uses absolute position with inset          | needs a decision (measurement of absolute nodes; reporter's tree not ported)                                      |
| 1661 | issue | Box percentage width calculation is different from the Web                                                     | percentages          | yes      | wrong layout    | unclear        | high: nacar sets percentage sizes                      | needs a decision (percent child width in a content-sized parent; no browser reference)                            |
| 1681 | PR    | update:yoga-caching-algorithm                                                                                  | cache and relayout   | yes      | performance     | not applicable | medium: nacar relayouts dirty nodes with a point scale | needs a decision (canUseCachedMeasurement cleanup; conflicts)                                                     |
| 1683 | issue | Parent components ignore minHeight when parent's flexDirection is column                                       | min and max          | yes      | wrong layout    | unclear        | medium: nacar sets min and max                         | needs a decision (parent ignores minHeight in a column; repro not run)                                            |
| 1685 | issue | YGNode zero size when combine flex-direction: column and flex-direction: row on a fifth block                  | flex sizing          | yes      | wrong layout    | unclear        | low: nacar sets flex grow, shrink and basis            | needs a decision (zero size with a flex-direction combination; application code only)                             |
| 1690 | PR    | Add support for using Yoga from swift on non Darwin platforms.                                                 | Apple/Swift          | no       | API             | not applicable | low: nacar does not use Swift                          | not relevant to the core (closed enums for Swift on non-Darwin; conflicts)                                        |
| 1693 | PR    | Bump webpack from 5.89.0 to 5.94.0                                                                             | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (dependabot: webpack)                                                                    |
| 1694 | PR    | Bump micromatch from 4.0.5 to 4.0.8                                                                            | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (dependabot: micromatch)                                                                 |
| 1699 | PR    | Bump express from 4.19.2 to 4.21.0                                                                             | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (dependabot: express)                                                                    |
| 1704 | issue | Non-spec behavior using alignItems: center                                                                     | flex sizing          | yes      | wrong layout    | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (alignItems center lets content grow past its container; playground only)                        |
| 1728 | PR    | Added document how to build Yoga for Java                                                                      | docs                 | no       | n/a             | not applicable | low: documentation only                                | not relevant to the core (Java build documentation)                                                               |
| 1732 | PR    | Bump http-proxy-middleware from 2.0.6 to 2.0.7                                                                 | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (dependabot: http-proxy-middleware)                                                      |
| 1733 | issue | Add missing setDirtiedFunc function to Java binding                                                            | Java/Android         | no       | API             | not applicable | low: nacar does not use Java                           | not relevant to the core (setDirtiedFunc missing in the Java binding; fixed by #2062)                             |
| 1747 | PR    | Bump cross-spawn from 7.0.3 to 7.0.6                                                                           | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (dependabot: cross-spawn)                                                                |
| 1767 | issue | Request to Remove or Address `unsafe-eval` Usage in Yoga Layout                                                | JS bindings          | no       | n/a             | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (unsafe-eval in the JavaScript build; PR #1793)                                          |
| 1769 | issue | min-height seems to product an incorrect size                                                                  | percentages          | yes      | wrong layout    | yes            | medium: nacar sets percentage sizes                    | needs a decision (min-height 100% resolves against the owner: 160 vs 60 (documented errata, on by default))       |
| 1777 | issue | weird error when running test with jest                                                                        | JS bindings          | no       | crash or UB     | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (jest and WebAssembly compile error)                                                     |
| 1783 | issue | Floating precision error causing oversized layout main dimension (totalFlexShrinkScaledFactors)                | flex sizing          | yes      | NaN or infinity | unclear        | medium: nacar sets flex grow, shrink and basis         | port the PR (issue; fix is PR 1974 (conflicts in CalculateLayout.cpp))                                            |
| 1784 | issue | Incorrect layout for custom MeasureFunction nodes caused by stale available width information                  | measure functions    | yes      | wrong layout    | unclear        | high: nacar sets measure functions for text            | needs a decision (measure called with a stale width; reporter numbers not reproduced)                             |
| 1785 | issue | Slow performance of auto dimensions                                                                            | cache and relayout   | yes      | performance     | unclear        | high: nacar relayouts dirty nodes with a point scale   | needs a decision (auto dimensions slower than percent; app measurement, not reproduced)                           |
| 1788 | issue | Incorrect width calculations when using margin with align-items: 'stretch'                                     | min and max          | yes      | wrong layout    | no             | medium: nacar sets min and max                         | already fixed upstream (stretched child with margin 20 in a 400 parent: width 360 as expected)                    |
| 1789 | issue | How to tell Yoga to update layout from native Fabric component size                                            | question             | no       | n/a             | not applicable | low: question, not a defect                            | not relevant to the core (native Fabric size update question)                                                     |
| 1792 | issue | `alignContent: stretch` doesn't actually stretch rows in a `flexWrap: wrap` layout                             | flex sizing          | yes      | wrong layout    | no             | high: nacar sets flex grow, shrink and basis           | already fixed upstream (row and column variants both pass on base)                                                |
| 1793 | PR    | allow for loading wasm without unsafe wasm execution                                                           | JS bindings          | no       | crash or UB     | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (load WebAssembly without unsafe eval; conflicts)                                        |
| 1794 | issue | Wrong layouting when width/height is set 100%                                                                  | percentages          | yes      | wrong layout    | unclear        | medium: nacar sets percentage sizes                    | needs a decision (100% width and auto sibling overflow; image and web-defaults report)                            |
| 1796 | issue | `maxWidth` and `maxHeight` not respected when padding in one of the axiz exceeds the max values                | min and max          | yes      | wrong layout    | no             | medium: nacar sets min and max                         | not relevant to the core (border-box floor; matches CSS)                                                          |
| 1797 | issue | Parent layout height issue with max - height and setUseWebDefaults in Yoga 3.2.0                               | min and max          | yes      | wrong layout    | no             | high: nacar sets min and max                           | already fixed upstream (auto parent with a child of max-height 500: parent 500 as expected)                       |
| 1804 | issue | Describe in documentation how to implement scrollable areas properly                                           | docs                 | no       | n/a             | not applicable | low: documentation only                                | not relevant to the core (documentation for scrollable areas)                                                     |
| 1806 | issue | debug/AssertFatal.cpp Not Included in yogacore Build with file(GLOB), Causes Linker Error When Building Yoga 3 | build or packaging   | no       | crash or UB     | no             | low: not part of the layout core                       | already fixed upstream (debug/AssertFatal.cpp missing from file(GLOB) in the library target)                      |
| 1814 | PR    | fix: remove non-ASCII comment to resolve C4819 encoding warning in VS2022 (zh-CN)                              | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | apply the PR (comment encoding fix; applies; trivial)                                                             |
| 1815 | issue | Warning: remove non-ASCII comment to resolve C4819 encoding warning in VS2022 (zh-CN)                          | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (C4819 warning from a non-ASCII comment; fixed by #1814)                                 |
| 1825 | issue | Support separate overflow-x and overflow-y properties                                                          | C API                | yes      | API             | not applicable | medium: nacar calls the C API                          | needs a decision (separate overflow-x and overflow-y)                                                             |
| 1827 | issue | Unexpected zero width for 100% width node                                                                      | percentages          | yes      | wrong layout    | yes            | medium: nacar sets percentage sizes                    | write a fix (50% width in an auto-width centred parent: 0 vs 125)                                                 |
| 1849 | issue | If flex wrap is set, align-items no longer works                                                               | flex sizing          | yes      | wrong layout    | unclear        | low: nacar sets flex grow, shrink and basis            | needs a decision (wrap with align-items under web defaults; image-only report)                                    |
| 1852 | issue | JavaScript WASM compilation fails with yoga-3.2.0 and yoga-3.2.1                                               | JS bindings          | no       | crash or UB     | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (WebAssembly build failure with 3.2.0 and 3.2.1)                                         |
| 1853 | issue | I'm dumb. How do I build this so it works on Android and iOS?                                                  | docs                 | no       | n/a             | not applicable | low: documentation only                                | not relevant to the core (build question for Android and iOS; empty body)                                         |
| 1854 | issue | View not showing nested group of components                                                                    | question             | no       | n/a             | not applicable | low: question, not a defect                            | not relevant to the core (nested components not shown; application code)                                          |
| 1858 | issue | Incorrect object identity in JavaScript bindings                                                               | JS bindings          | no       | API             | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (parent and child identity in JS bindings)                                               |
| 1859 | issue | Can we get a new release of yoga?                                                                              | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (release request)                                                                        |
| 1863 | issue | [Question] What is `useWebDefaults`?                                                                           | question             | no       | n/a             | not applicable | low: question, not a defect                            | not relevant to the core (useWebDefaults question)                                                                |
| 1865 | PR    | CSS Grid                                                                                                       | grid                 | yes      | feature         | not applicable | high: nacar plans grid; not set today                  | needs a decision (original CSS Grid PR, split into #1887)                                                         |
| 1874 | PR    | Add core Yoga support for `calc()`                                                                             | percentages          | yes      | feature         | not applicable | medium: nacar sets percentage sizes                    | needs a decision (calc() in core; overlaps #2110; conflicts)                                                      |
| 1878 | PR    | Make gentest headless by default                                                                               | build or packaging   | no       | n/a             | not applicable | medium: not part of the layout core                    | apply the PR (headless gentest; applies; nacar uses gentest for browser checks)                                   |
| 1887 | PR    | Split #1865 (CSS Grid)                                                                                         | grid                 | yes      | feature         | not applicable | high: nacar plans grid; not set today                  | needs a decision (split of #1865 (CSS grid); diff too large to fetch)                                             |
| 1904 | issue | Missing properties to get/set column/row gap in YogaProps                                                      | Java/Android         | no       | API             | not applicable | low: nacar does not use Java                           | not relevant to the core (gap properties missing in YogaProps; fixed by #2061)                                    |
| 1911 | PR    | Back out "Add fixYogaFlexBasisFitContentInMainAxis flag to avoid unnecessary re-measurement"                   | flex sizing          | yes      | wrong layout    | not applicable | low: nacar sets flex grow, shrink and basis            | needs a decision (back-out of the fit-content main-axis flag; conflicts)                                          |
| 1933 | PR    | Fix baseline layout NaN asent value returned by calculateBaseline                                              | baseline             | yes      | NaN or infinity | unclear        | medium: nacar sets baseline alignment                  | needs a decision (NaN in baseline; PR conflicts)                                                                  |
| 1935 | PR    | Add the BUILD_TESTS option to make building tests optional                                                     | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (BUILD_TESTS option; applies)                                                            |
| 1938 | PR    | Pin Yoga fast-uri to 3.1.1                                                                                     | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (fast-uri pin in JavaScript dependencies)                                                |
| 1964 | PR    | Fix fixFlexBasisFitContent causing layout collapse on re-layout                                                | cache and relayout   | yes      | wrong layout    | unclear        | medium: nacar relayouts dirty nodes with a point scale | needs a decision (fixFlexBasisFitContent collapse on relayout; experimental flag path)                            |
| 1965 | PR    | fix: incorrect cache validation logic causing cache false hit                                                  | cache and relayout   | yes      | wrong layout    | no             | medium: nacar relayouts dirty nodes with a point scale | already fixed upstream (margin measure-cache case passes on base; PR conflicts in Cache.cpp)                      |
| 1971 | PR    | validate child index in YGNodeSwapChild and YGNodeInsertChild                                                  | C API                | yes      | crash or UB     | unclear        | high: nacar calls the C API                            | apply the PR (applies; full suite passes (1673 tests, +2); UB not observable without sanitizer)                   |
| 1973 | PR    | validate grid track index in grid template and auto setters                                                    | grid                 | yes      | crash or UB     | unclear        | high: nacar plans grid; not set today                  | apply the PR (3-way clean; full suite passes (1676, +5); UB not observable without sanitizer)                     |
| 1974 | PR    | guard shrink-factor division against floating-point near-zero                                                  | flex sizing          | yes      | NaN or infinity | unclear        | medium: nacar sets flex grow, shrink and basis         | port the PR (PR conflicts in YGFlexShrinkBorderBugTest.cpp and CalculateLayout.cpp)                               |
| 1980 | PR    | Remove gated Yoga flex-basis behavior (#1980)                                                                  | flex sizing          | yes      | wrong layout    | not applicable | medium: nacar sets flex grow, shrink and basis         | needs a decision (removes the gated fit-content flex-basis behaviour; conflicts)                                  |
| 1991 | issue | [Question] Clarification on community pull request acceptance policy                                           | question             | no       | n/a             | not applicable | low: question, not a defect                            | not relevant to the core (PR acceptance policy question)                                                          |
| 1993 | PR    | Fix bug with cross-axis alignment when there is space between lines                                            | flex sizing          | yes      | wrong layout    | no             | medium: nacar sets flex grow, shrink and basis         | already fixed upstream (space-between with flex-end or center lines: child at 90 as expected; PR scenario passes) |
| 1998 | issue | [Feature] flex-wrap: balance                                                                                   | flex sizing          | yes      | feature         | not applicable | low: nacar sets flex grow, shrink and basis            | needs a decision (flex-wrap balance)                                                                              |
| 2003 | PR    | Add clip-path support to Yoga styles                                                                           | C API                | yes      | feature         | not applicable | low: nacar calls the C API                             | needs a decision (clip-path style, no layout effect; new style surface; conflicts)                                |
| 2007 | issue | Layout time doubles per nesting level: `computeMinContentMainSize` recurses twice per child                    | flex sizing          | yes      | performance     | unclear        | medium: nacar sets flex grow, shrink and basis         | needs a decision (ratio about 1.16x per level, not 2x)                                                            |
| 2012 | PR    | Add `max-content` support for `width`, `height`, and `flex-basis`                                              | min and max          | yes      | feature         | not applicable | medium: nacar sets min and max                         | needs a decision (superseded by PR 2228 (close after it lands))                                                   |
| 2016 | PR    | Never round a node with a measure function below its measured width                                            | pixel rounding       | yes      | wrong layout    | no             | high: nacar uses a point scale factor                  | already fixed upstream (measured width not rounded below on this base; PR conflicts)                              |
| 2019 | issue | Stale computedFlexBasis is reused across layouts: a flex: 1 node keeps its previous size after relayout at a n | cache and relayout   | yes      | wrong layout    | yes            | high: nacar relayouts dirty nodes with a point scale   | port the PR (fixed by PR 2020 (conflicts))                                                                        |
| 2020 | PR    | Do not retain a flex basis measured during a previous layout                                                   | cache and relayout   | yes      | wrong layout    | yes            | high: nacar relayouts dirty nodes with a point scale   | port the PR (fixes 2019; PR conflicts in CalculateLayout.cpp and Node.cpp)                                        |
| 2027 | issue | space-around misplaces the first child when children use a measure function                                    | measure functions    | yes      | wrong layout    | yes            | high: nacar sets measure functions for text            | write a fix (space-around first child shifted when children have measure functions: 0 vs 1)                       |
| 2032 | PR    | Restore the stack pointer when a JS measure function throws                                                    | JS bindings          | no       | crash or UB     | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (stack pointer not restored when a JS measure function throws)                           |
| 2033 | PR    | Rethrow dirtied function exceptions after the Wasm call returns                                                | JS bindings          | no       | crash or UB     | not applicable | low: nacar does not use JavaScript bindings            | not relevant to the core (dirtied-function exceptions unwind wasm frames)                                         |
| 2043 | PR    | Reuse unconstrained FitContent height measurements                                                             | cache and relayout   | yes      | performance     | unclear        | high: nacar relayouts dirty nodes with a point scale   | apply the PR (applies; full suite passes (1687 tests, +16); speedup not timed)                                    |
| 2048 | issue | Auto cross axis margins are ignored in wrapping containers and baseline rows                                   | flex sizing          | yes      | wrong layout    | yes            | low: nacar sets flex grow, shrink and basis            | port the PR (issue; fixed by PR 2059, which conflicts with the base)                                              |
| 2053 | issue | Measured nodes in a cached subtree grow by a rounding step on every layout pass                                | pixel rounding       | yes      | wrong layout    | no             | high: nacar uses a point scale factor                  | needs a decision (issue scenarios pass on base; PR 2054 has tests that fail on base)                              |
| 2054 | PR    | fix: keep the rounded size of text nodes in cached subtrees                                                    | pixel rounding       | yes      | wrong layout    | yes            | high: nacar uses a point scale factor                  | apply the PR (applies; full suite passes (1675, +4); 3 of 4 new tests fail without its PixelGrid change)          |
| 2059 | PR    | Honor auto cross-axis margins in wrapping containers and baseline rows                                         | flex sizing          | yes      | wrong layout    | yes            | low: nacar sets flex grow, shrink and basis            | port the PR (auto cross margins; PR conflicts in CalculateLayout.cpp)                                             |
| 2060 | PR    | Preserve main-axis margins when stretching items with an aspect ratio                                          | aspect ratio         | yes      | wrong layout    | yes            | low: nacar sets aspect ratio                           | port the PR (issue 1788 scenario reproduces; PR conflicts in CalculateLayout.cpp and JS tests)                    |
| 2061 | PR    | Expose gap properties through YogaProps with compatible JVM defaults                                           | Java/Android         | no       | API             | not applicable | low: nacar does not use Java                           | not relevant to the core (gap properties in YogaProps; conflicts; fixes #1904)                                    |
| 2062 | PR    | Add dirtied callbacks to the Java binding                                                                      | Java/Android         | no       | API             | not applicable | low: nacar does not use Java                           | not relevant to the core (dirtied callback in Java binding; applies)                                              |
| 2063 | PR    | Preserve Yoga JNI dependency ownership (#2063)                                                                 | Java/Android         | no       | API             | not applicable | low: nacar does not use Java                           | not relevant to the core (JNI dependency ownership; applies)                                                      |
| 2065 | issue | Yoga 3.2.2 patch release                                                                                       | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (3.2.2 patch release tracker)                                                            |
| 2067 | issue | A child pinned with bottom: 0 can end a pixel above its parent's bottom after pixel rounding                   | absolute positioning | yes      | wrong layout    | yes            | high: nacar uses absolute position with inset          | apply the PR (fixed by PR 2068 (applies; suite passes))                                                           |
| 2068 | PR    | Round a node's position from the same absolute edges as its size                                               | pixel rounding       | yes      | wrong layout    | yes            | high: nacar uses a point scale factor                  | apply the PR (applies; full suite passes (1676, +5); fixes 2067)                                                  |
| 2070 | issue | flex-shrink scales by the border-box flex basis instead of the inner (content) flex base size                  | flex sizing          | yes      | wrong layout    | yes            | high: nacar sets flex grow, shrink and basis           | write a fix (shrink weighted by border-box size: 87/113 vs 85/115)                                                |
| 2072 | PR    | Key cached layouts on the owner size flex items resolve against                                                | cache and relayout   | yes      | wrong layout    | yes            | high: nacar relayouts dirty nodes with a point scale   | port the PR (PR conflicts in CalculateLayout.cpp and Style.h)                                                     |
| 2074 | PR    | fix(layout): preserve rounded root layouts on cache hits                                                       | pixel rounding       | yes      | wrong layout    | no             | high: nacar uses a point scale factor                  | needs a decision (3-way clean; full suite passes (1674, +3); its #877 case does not reproduce here)               |
| 2076 | issue | Under FMA contraction, an item that shrinks exactly to its min-width is laid out at its flex basis             | flex sizing          | yes      | wrong layout    | unclear        | high: nacar sets flex grow, shrink and basis           | needs a decision (needs an FMA build)                                                                             |
| 2078 | issue | Automatic minimum size walks a `display: contents` child as a box, so a row item shrinks below its children    | display contents     | yes      | wrong layout    | yes            | low: nacar sets no display contents                    | needs a decision (automatic minimum walks display contents as a box: 40 vs 80 (errata none))                      |
| 2079 | issue | Automatic minimum size ignores the width of a flex item's descendants, so the item shrinks below a child of fi | min and max          | yes      | wrong layout    | no             | low: nacar sets min and max                            | already fixed upstream (automatic minimum counts a fixed descendant: 80 as expected (errata none))                |
| 2080 | issue | Automatic minimum size counts a leaf with padding or a border but no measure function as 0                     | min and max          | yes      | wrong layout    | no             | low: nacar sets min and max                            | already fixed upstream (automatic minimum counts padding of a leaf: 30 as expected (errata none))                 |
| 2082 | issue | Automatic minimum size resolves percentage padding and margins against the container's width instead of zero   | percentages          | yes      | wrong layout    | yes            | low: nacar sets percentage sizes                       | needs a decision (automatic minimum resolves percent padding against the container width (errata none))           |
| 2083 | issue | Laid out again at a larger owner height, a node keeps the height its content was clamped to, inside a parent t | cache and relayout   | yes      | wrong layout    | no             | high: nacar relayouts dirty nodes with a point scale   | already fixed upstream (relayout at a larger owner: box 63, equal to a fresh tree)                                |
| 2084 | issue | Laid out again at a wider owner, a text keeps the height it measured to under a narrower limit its longest wor | measure functions    | yes      | wrong layout    | yes            | high: nacar sets measure functions for text            | write a fix (relayout at a wider owner keeps the text height measured at a narrow limit; 30 vs 20)                |
| 2085 | issue | The measure cache compares exact sizes rounded to the pixel grid, so a node given an exact height less than a  | cache and relayout   | yes      | wrong layout    | yes            | high: nacar relayouts dirty nodes with a point scale   | write a fix (measure cache reuses a leaf measured at a sub-pixel exact height; 8 vs fresh 7)                      |
| 2088 | issue | Automatic minimum size adds up a wrapping row's items and leaves out the gap between a single line's items     | gap                  | yes      | wrong layout    | no             | low: nacar sets gap                                    | already fixed upstream (automatic minimum with wrap and gap: 40 and 70 as expected (errata none))                 |
| 2089 | issue | cloneChildrenIfNeeded calls cloneChildIfNeeded out of line for every child of every layout                     | cache and relayout   | yes      | performance     | unclear        | high: nacar relayouts dirty nodes with a point scale   | needs a decision (performance not timed; measure first)                                                           |
| 2095 | PR    | Add YGNodeSetMeasureFuncFollowsMeasureModes                                                                    | measure functions    | yes      | API             | not applicable | medium: nacar sets measure functions for text          | needs a decision (new flag so a measure function can ignore measure modes; conflicts)                             |
| 2096 | PR    | CMake: move enable_testing() to top-level                                                                      | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | apply the PR (enable_testing at top level; applies; tooling only)                                                 |
| 2098 | issue | A column item whose aspectRatio height overflows float is laid out at its padding and border, its width includ | aspect ratio         | yes      | NaN or infinity | yes            | medium: nacar sets aspect ratio                        | write a fix (aspect ratio 1e-37 gives a height past float range; item laid out 0 x 0)                             |
| 2110 | PR    | Add a length that sums points and a percentage (`calc(100% - 20px)`)                                           | percentages          | yes      | feature         | not applicable | medium: nacar sets percentage sizes                    | needs a decision (calc(100% - 20px) length; new length kind in the API)                                           |
| 2117 | PR    | Add `display: block`: children stacked in a block formatting context                                           | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (display block: block formatting context; base of the stack)                                     |
| 2118 | PR    | Resolve auto inline margins and `aspect-ratio` on block children                                               | block layout         | yes      | wrong layout    | not applicable | low: nacar sets only flex and none displays            | needs a decision (auto inline margins and aspect ratio on block children; stack of #2117)                         |
| 2119 | PR    | Collapse adjoining margins between block-level siblings                                                        | block layout         | yes      | wrong layout    | not applicable | low: nacar sets only flex and none displays            | needs a decision (adjoining sibling margins collapse; stack of #2117)                                             |
| 2120 | PR    | Collapse margins through a block's edges; add `display: flow-root`                                             | block layout         | yes      | wrong layout    | not applicable | low: nacar sets only flex and none displays            | needs a decision (margin collapse through block edges, display flow-root; stack of #2117)                         |
| 2121 | PR    | Keep an absolute child of a block container at its static position                                             | block layout         | yes      | wrong layout    | not applicable | low: nacar sets only flex and none displays            | needs a decision (absolute child of a block container at static position; stack of #2117)                         |
| 2122 | PR    | Align the content of a block container with `align-content`                                                    | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (align-content in block containers; stack of #2117)                                              |
| 2123 | PR    | Measure a block container's min-content along the block axis                                                   | block layout         | yes      | wrong layout    | not applicable | low: nacar sets only flex and none displays            | needs a decision (min-content along the block axis of block containers; stack of #2117)                           |
| 2124 | PR    | Add `float` and `clear` as styles                                                                              | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (float and clear styles; stack of #2117)                                                         |
| 2125 | PR    | Place floats in a block container                                                                              | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (floats placed in block containers; stack of #2117)                                              |
| 2126 | PR    | Honor `clear` in a block container                                                                             | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (clear in block containers; stack of #2117)                                                      |
| 2127 | PR    | Hand a nested block's floats up to their formatting context                                                    | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (floats in nested block containers; stack of #2117)                                              |
| 2136 | PR    | [Proposal] Align grid lanes items in the stacking axis                                                         | grid                 | yes      | feature         | not applicable | low: nacar plans grid; not set today                   | needs a decision (grid-lanes stacking-axis alignment behind an experimental flag)                                 |
| 2142 | PR    | Place grid and grid lanes items in `order`                                                                     | grid                 | yes      | wrong layout    | yes            | high: nacar plans grid; not set today                  | port the PR (PR conflicts in grid-lanes files)                                                                    |
| 2145 | PR    | Add calc() sizes to grid tracks                                                                                | grid                 | yes      | feature         | not applicable | medium: nacar plans grid; not set today                | needs a decision (calc() grid tracks; depends on #2110 and #2136)                                                 |
| 2146 | PR    | Size grid tracks from their items' min-content widths                                                          | grid                 | yes      | wrong layout    | yes            | high: nacar plans grid; not set today                  | apply the PR (stacked on 2136; applies; full suite passes (1707 tests, +36))                                      |
| 2147 | PR    | Add min-content grid tracks                                                                                    | grid                 | yes      | feature         | not applicable | high: nacar plans grid; not set today                  | needs a decision (min-content grid tracks not supported)                                                          |
| 2148 | PR    | Proposal: pass a formatting context's floats down into nested blocks                                           | block layout         | yes      | feature         | not applicable | low: nacar sets only flex and none displays            | needs a decision (floats across formatting contexts; proposal)                                                    |
| 2149 | PR    | Resolve a block's percentage heights against a definite height only                                            | percentages          | yes      | wrong layout    | not applicable | low: nacar sets percentage sizes                       | needs a decision (block-container percent heights; stacked; diff too large to fetch)                              |
| 2150 | PR    | Leave gaps out of a block container's automatic minimum size                                                   | gap                  | yes      | wrong layout    | not applicable | low: nacar sets gap                                    | needs a decision (block-container gap in min-content walk; stacked on #2127, diff too large to fetch)             |
| 2160 | PR    | Add a fast path to YGNodeCalculateLayout                                                                       | cache and relayout   | yes      | performance     | not applicable | high: nacar relayouts dirty nodes with a point scale   | needs a decision (draft fast path on by default, about 10.6k lines; benchmarks claimed)                           |
| 2188 | PR    | Resolve percentage flex bases against the container's current size                                             | percentages          | yes      | wrong layout    | yes            | high: nacar sets percentage sizes                      | apply the PR (applies; full suite passes (1682, +11))                                                             |
| 2200 | PR    | Allow flex overflow checks to tolerate float rounding                                                          | flex sizing          | yes      | wrong layout    | yes            | medium: nacar sets flex grow, shrink and basis         | apply the PR (applies; full suite passes (1677 tests, +6))                                                        |
| 2215 | issue | Percentage lengths that put an edge on a half pixel round 1 px away from Chrome                                | pixel rounding       | yes      | wrong layout    | yes            | high: nacar uses a point scale factor                  | needs a decision (exact half-pixel edge rounds up; 46 vs Chrome 45)                                               |
| 2222 | PR    | Fix intrinsic widths of single-line columns with aspect-ratio items                                            | aspect ratio         | yes      | wrong layout    | yes            | medium: nacar sets aspect ratio                        | apply the PR (applies; full suite passes (1740 tests, +69))                                                       |
| 2224 | issue | YGNodeLayoutGetMargin answers 0 for an auto margin, not the space the margin took                              | C API                | yes      | API             | yes            | low: nacar calls the C API                             | write a fix (YGNodeLayoutGetMargin returns 0 for an auto margin; nacar sets no margins)                           |
| 2228 | PR    | Honor `max-content` in width, height and flex-basis                                                            | min and max          | yes      | feature         | yes            | medium: nacar sets min and max                         | apply the PR (applies; full suite passes (1753 tests, +82); supersedes 2012)                                      |
| 2230 | issue | A wrapping row breaks its line as if its one flexible item had a zero flex basis                               | flex sizing          | yes      | wrong layout    | yes            | high: nacar sets flex grow, shrink and basis           | write a fix (wrap line breaking uses a zero basis for a grow-and-shrink item; 150 vs 300 first item)              |
| 2231 | PR    | Consolidate vendored Yoga tests in the Yoga suite (#2231)                                                      | build or packaging   | no       | n/a             | not applicable | low: not part of the layout core                       | not relevant to the core (vendored test consolidation; tests only)                                                |
| 2232 | issue | calculateFlexLine allocates a new item vector for every flex line on every layout pass                         | flex sizing          | yes      | performance     | yes            | high: nacar sets flex grow, shrink and basis           | write a fix (calculateFlexLine allocates a vector per flex line; 6 allocations per relayout of 6 lines)           |

## 2. Core bugs and pull requests, by area

Each area lists the items with a diagnosis and, where a reproduction was written, its code and result. Blocks are the test bodies from `tests/TriageReproScratch.cpp`, each with the helpers it uses; they compile inside the yogatests target, which already includes gtest and `yoga/Yoga.h`.

## 2.1 Layout cache and relayout (history dependence)

An earlier local differential test compares a relayout after a sequence of
changes with a fresh tree. The items below are the upstream reports of the same
family, checked against that property. Results use the default errata unless a
section says otherwise.

### #2019 stale `computedFlexBasis` after a relayout (issue), fixed by #2020 (PR)

Diagnosis. `layout.computedFlexBasis` is per-node state that survives from one
`YGNodeCalculateLayout` call to the next. Only `markDirtyAndPropagate` clears it,
and only on the node it is called on. When the root changes size, a descendant
can be skipped by its measurement cache during the max-content pass, so its
flex basis is not refreshed. The definite-size pass then keeps the old value
(the "retention guard" in `computeFlexBasisForChild`, `yoga/algorithm/CalculateLayout.cpp`),
and a `flex: 1` text keeps its landscape height in portrait. The report
reproduces on `main` and on the Yoga shipped with React Native 0.87.1. Both the
`YGErrataAll` form of the report and the default errata reproduce it here.

Reproduction (`TriageRepro.I2019_StaleFlexBasisAfterRelayout`, and the default
errata variant). Result on this base: `portrait1=100.00 landscape=60.00
portrait2=60.00`, so the test fails: **reproduces: yes**. The default-errata
variant gives `portrait1=100.00 portrait2=60.00`: **yes**.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2019(YGNodeConstRef, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
  float maxW = (wm == YGMeasureModeUndefined) ? std::numeric_limits<float>::infinity() : w;
  float lines = (std::isfinite(maxW) && maxW > 0) ? std::ceil(2000.0f / maxW) : 1.0f;
  float natH = lines * 20.0f;
  YGSize out{std::isfinite(maxW) ? maxW : 2000.0f, natH};
  if (hm == YGMeasureModeExactly) out.height = h;
  else if (hm == YGMeasureModeAtMost && natH > h) out.height = h;
  if (wm == YGMeasureModeExactly) out.width = w;
  return out;
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2019_StaleFlexBasisAfterRelayout) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetPointScaleFactor(cfg, 3.0f);
  YGConfigSetErrata(cfg, YGErrataAll);
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef sv = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexGrow(sv, 1);
  YGNodeStyleSetFlexShrink(sv, 1);
  YGNodeStyleSetOverflow(sv, YGOverflowScroll);
  YGNodeInsertChild(root, sv, 0);
  YGNodeRef cc = YGNodeNewWithConfig(cfg);
  YGNodeInsertChild(sv, cc, 0);
  YGNodeRef rc = YGNodeNewWithConfig(cfg);
  YGNodeInsertChild(cc, rc, 0);
  YGNodeRef a = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlex(a, 1);
  YGNodeInsertChild(rc, a, 0);
  YGNodeRef s = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(s, 24);
  YGNodeInsertChild(a, s, 0);
  YGNodeRef p = a;
  for (int i = 0; i < 2; i++) {
    YGNodeRef m = YGNodeNewWithConfig(cfg);
    YGNodeInsertChild(p, m, YGNodeGetChildCount(p));
    p = m;
  }
  YGNodeRef text = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlex(text, 1);
  YGNodeSetMeasureFunc(text, measure2019);
  YGNodeInsertChild(p, text, 0);

  auto layoutAt = [&](float w, float h) {
    YGNodeStyleSetMinWidth(root, w);
    YGNodeStyleSetMaxWidth(root, w);
    YGNodeStyleSetMinHeight(root, h);
    YGNodeStyleSetMaxHeight(root, h);
    layoutRoot(root, w, h);
  };
  layoutAt(400, 800);
  const float portrait1 = YGNodeLayoutGetHeight(text);
  layoutAt(800, 400);
  const float landscape = YGNodeLayoutGetHeight(text);
  layoutAt(400, 800);
  const float portrait2 = YGNodeLayoutGetHeight(text);
  std::printf("[2019] portrait1=%.2f landscape=%.2f portrait2=%.2f\n", portrait1, landscape, portrait2);
  EXPECT_FLOAT_EQ(portrait1, portrait2);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2019(YGNodeConstRef, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
  float maxW = (wm == YGMeasureModeUndefined) ? std::numeric_limits<float>::infinity() : w;
  float lines = (std::isfinite(maxW) && maxW > 0) ? std::ceil(2000.0f / maxW) : 1.0f;
  float natH = lines * 20.0f;
  YGSize out{std::isfinite(maxW) ? maxW : 2000.0f, natH};
  if (hm == YGMeasureModeExactly) out.height = h;
  else if (hm == YGMeasureModeAtMost && natH > h) out.height = h;
  if (wm == YGMeasureModeExactly) out.width = w;
  return out;
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, Variant_I2019_DefaultErrata) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetPointScaleFactor(cfg, 3.0f);
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef sv = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexGrow(sv, 1);
  YGNodeStyleSetFlexShrink(sv, 1);
  YGNodeStyleSetOverflow(sv, YGOverflowScroll);
  YGNodeInsertChild(root, sv, 0);
  YGNodeRef cc = YGNodeNewWithConfig(cfg);
  YGNodeInsertChild(sv, cc, 0);
  YGNodeRef rc = YGNodeNewWithConfig(cfg);
  YGNodeInsertChild(cc, rc, 0);
  YGNodeRef a = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlex(a, 1);
  YGNodeInsertChild(rc, a, 0);
  YGNodeRef s = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(s, 24);
  YGNodeInsertChild(a, s, 0);
  YGNodeRef p = a;
  for (int i = 0; i < 2; i++) {
    YGNodeRef m = YGNodeNewWithConfig(cfg);
    YGNodeInsertChild(p, m, YGNodeGetChildCount(p));
    p = m;
  }
  YGNodeRef text = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlex(text, 1);
  YGNodeSetMeasureFunc(text, measure2019);
  YGNodeInsertChild(p, text, 0);
  auto layoutAt = [&](float w, float h) {
    YGNodeStyleSetMinWidth(root, w);
    YGNodeStyleSetMaxWidth(root, w);
    YGNodeStyleSetMinHeight(root, h);
    YGNodeStyleSetMaxHeight(root, h);
    layoutRoot(root, w, h);
  };
  layoutAt(400, 800);
  const float h1 = YGNodeLayoutGetHeight(text);
  layoutAt(800, 400);
  layoutAt(400, 800);
  const float h2 = YGNodeLayoutGetHeight(text);
  std::printf("[2019 default] portrait1=%.2f portrait2=%.2f\n", h1, h2);
  EXPECT_FLOAT_EQ(h1, h2);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

PR #2020 (fix for #2019): `git apply --check` fails on four files, and a
three-way merge against this base conflicts in `tests/YGRelayoutTest.cpp`,
`yoga/algorithm/CalculateLayout.cpp`, `yoga/node/Node.cpp` and `yoga/node/Node.h`.
Its base is `48182a31`, before the flex-basis code was rewritten (#1997). It
cannot be applied as it is. Recommendation: port the fix onto this base; the
PR's own test (`measured_flex_basis_is_not_reused_after_relayout_at_new_size`)
is the regression test. The PR's tests were not run, because the patch does not
apply.

### #2084 text keeps the height it measured at a narrow width after a wider relayout (issue)

Diagnosis. A text inside a row whose width is a percentage is laid out at a
narrow owner (width limit 14.95, where its 56-wide word overflows), then at a
wider one (width 58.65). The measurement from the narrow pass is taken through
`canUseCachedMeasurement` and `sizeIsExactAndMatchesOldMeasuredSize`, because
the text's computed width (56) equals the old measured width, so the measure
function is not called at the new size. The text keeps 30 tall where a fresh
tree gives 20. The report's numbers are the ones the reproduction prints.

Result: `relaid text h=30.00 fresh text h=20.00`: **reproduces: yes**.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2084(YGNodeConstRef, float w, YGMeasureMode wm, float, YGMeasureMode) {
  const float words[] = {21, 23, 56};
  const float limit = wm == YGMeasureModeUndefined ? std::numeric_limits<float>::infinity() : w;
  int lines = 1;
  float current = words[0];
  float widest = 0;
  for (int i = 1; i < 3; i++) {
    if (current + 2 + words[i] <= limit) {
      current += 2 + words[i];
    } else {
      widest = std::max(widest, current);
      current = words[i];
      lines++;
    }
  }
  widest = std::max(widest, current);
  return YGSize{widest, static_cast<float>(lines) * 10.0f};
}

YGNodeRef build2084(YGConfigRef cfg) {
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef row = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetWidthPercent(row, 23);
  YGNodeInsertChild(root, row, 0);
  YGNodeRef text = YGNodeNewWithConfig(cfg);
  YGNodeSetMeasureFunc(text, measure2084);
  YGNodeInsertChild(row, text, 0);
  return root;
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2084_TextRelayoutWiderOwner) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = build2084(cfg);
  layoutRoot(root, 65, 346);
  layoutRoot(root, 255, 346);
  YGNodeRef text = YGNodeGetChild(YGNodeGetChild(root, 0), 0);
  const float relaid = YGNodeLayoutGetHeight(text);
  YGNodeRef fresh = build2084(cfg);
  layoutRoot(fresh, 255, 346);
  const float freshH = YGNodeLayoutGetHeight(YGNodeGetChild(YGNodeGetChild(fresh, 0), 0));
  std::printf("[2084] relaid text h=%.2f fresh text h=%.2f\n", relaid, freshH);
  EXPECT_FLOAT_EQ(relaid, freshH);
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2085 measure cache compares sizes on the pixel grid (issue)

Diagnosis. A node whose exact height differs from its cached one by less than a
pixel is treated as the same size, because the cache comparison works on the
rounded (pixel-grid) value. Here a leaf keeps 8 tall where a fresh tree gives 7.

Result: `relaid leaf top=271.00 h=8.00 | fresh top=271.00 h=7.00`:
**reproduces: yes**.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2085(YGNodeConstRef, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
  return YGSize{wm == YGMeasureModeExactly ? w : 47.0f, hm == YGMeasureModeExactly ? h : 10.0f};
}

YGNodeRef build2085(YGConfigRef cfg, float boxHeight) {
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef box = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(box, boxHeight);
  YGNodeStyleSetFlexShrink(box, 1);
  YGNodeInsertChild(root, box, 0);
  YGNodeRef leaf = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexShrink(leaf, 1);
  YGNodeSetMeasureFunc(leaf, measure2085);
  YGNodeInsertChild(root, leaf, 1);
  return root;
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2085_MeasureCacheSubPixelExactHeight) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = build2085(cfg, 378.18f);
  layoutRoot(root, 324, 278);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 388.18f);
  layoutRoot(root, 324, 278);
  YGNodeRef leaf = YGNodeGetChild(root, 1);
  const float relaidTop = YGNodeLayoutGetTop(leaf);
  const float relaidH = YGNodeLayoutGetHeight(leaf);
  YGNodeRef fresh = build2085(cfg, 388.18f);
  layoutRoot(fresh, 324, 278);
  YGNodeRef freshLeaf = YGNodeGetChild(fresh, 1);
  std::printf("[2085] relaid leaf top=%.2f h=%.2f | fresh top=%.2f h=%.2f\n", relaidTop, relaidH,
              YGNodeLayoutGetTop(freshLeaf), YGNodeLayoutGetHeight(freshLeaf));
  EXPECT_FLOAT_EQ(relaidTop, YGNodeLayoutGetTop(freshLeaf));
  EXPECT_FLOAT_EQ(relaidH, YGNodeLayoutGetHeight(freshLeaf));
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2083 relayout at a larger owner keeps a clamped height (issue)

Result: `relaid box=63.00 fresh box=63.00`: the box is laid out at 63 on the
second call, as a fresh tree gives. **Reproduces: no.** The report's values
(box 58) were from an older base.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2083(YGNodeConstRef, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
  const float content = 40;
  return YGSize{wm == YGMeasureModeExactly ? w : 10.0f,
                hm == YGMeasureModeExactly ? h
                    : hm == YGMeasureModeAtMost ? std::min(content, h)
                                                : content};
}

YGNodeRef build2083(YGConfigRef cfg) {
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef column = YGNodeNewWithConfig(cfg);
  YGNodeInsertChild(root, column, 0);
  YGNodeRef box = YGNodeNewWithConfig(cfg);
  YGNodeInsertChild(column, box, 0);
  YGNodeRef leaf = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(leaf, 10);
  YGNodeStyleSetMargin(leaf, YGEdgeTop, 23);
  YGNodeSetMeasureFunc(leaf, measure2083);
  YGNodeInsertChild(box, leaf, 0);
  return root;
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2083_RelayoutLargerOwnerKeepsClampedHeight) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = build2083(cfg);
  layoutRoot(root, 185, 58);
  layoutRoot(root, 185, 373);
  YGNodeRef box = YGNodeGetChild(YGNodeGetChild(root, 0), 0);
  const float relaidBox = YGNodeLayoutGetHeight(box);
  YGNodeRef fresh = build2083(cfg);
  layoutRoot(fresh, 185, 373);
  YGNodeRef freshBox = YGNodeGetChild(YGNodeGetChild(fresh, 0), 0);
  std::printf("[2083] relaid box=%.2f fresh box=%.2f\n", relaidBox, YGNodeLayoutGetHeight(freshBox));
  EXPECT_FLOAT_EQ(relaidBox, YGNodeLayoutGetHeight(freshBox));
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2072 container cache not keyed on its owner size (PR, follow-up to #2042)

Diagnosis. A container of fixed size reuses its cached layout after its owner
changes size, even when its items resolve a min or max percentage against that
owner (`FlexItemPercentMinMaxAgainstContainerOwner` is on by default). The
flex steps read the owner's size, but the cache key does not include it.

Result: `relaid item h=50.00 fresh item h=100.00`: **reproduces: yes**. The
PR changes `CalculateLayout.cpp` and `Style.h`; a three-way merge conflicts in
`yoga/algorithm/CalculateLayout.cpp` and `yoga/style/Style.h`, so the PR does
not apply. Recommendation: port.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2072_ContainerCacheKeyedOnOwnerForMinHeightPercent) {
  YGConfigRef cfg = YGConfigNew();
  auto build = [&]() {
    YGNodeRef root = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef container = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetFlexDirection(container, YGFlexDirectionColumn);
    YGNodeStyleSetHeight(container, 50);
    YGNodeStyleSetWidth(container, 100);
    YGNodeInsertChild(root, container, 0);
    YGNodeRef item = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetMinHeightPercent(item, 50);
    YGNodeInsertChild(container, item, 0);
    return root;
  };
  YGNodeRef root = build();
  layoutRoot(root, 100, 100);
  layoutRoot(root, 100, 200);
  YGNodeRef item = YGNodeGetChild(YGNodeGetChild(root, 0), 0);
  const float relaid = YGNodeLayoutGetHeight(item);
  YGNodeRef fresh = build();
  layoutRoot(fresh, 100, 200);
  const float freshH = YGNodeLayoutGetHeight(YGNodeGetChild(YGNodeGetChild(fresh, 0), 0));
  std::printf("[2072] relaid item h=%.2f fresh item h=%.2f\n", relaid, freshH);
  EXPECT_FLOAT_EQ(relaid, freshH);
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2074 root keeps its unrounded size on a cache hit (PR; #877)

Diagnosis. The layout cache stores unrounded measurements, and a cache hit at
the root copies them into the public dimensions without the rounding pass.
The PR claims a root that is laid out twice with identical constraints changes
from 58 to 57.666668. A three-way merge applies cleanly (the `git apply --check`
fails only because the PR is based on an older main).

Result on this base, with a fixed-width column root and a child 57.666668 tall:
`first=58.000000 second=58.000000`. **Reproduces: no** for this tree. The PR
merges three-way and, applied in the scratch copy, adds three tests that pass with
the full suite (section 4); its own 58 to 57.67 case did not reproduce here.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2074_RootRoundedSizeOnCacheHit) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(child, 57.666668f);
  YGNodeInsertChild(root, child, 0);
  layoutRoot(root, YGUndefined, YGUndefined);
  const float first = YGNodeLayoutGetHeight(root);
  layoutRoot(root, YGUndefined, YGUndefined);
  const float second = YGNodeLayoutGetHeight(root);
  std::printf("[2074] first=%.6f second=%.6f\n", first, second);
  EXPECT_FLOAT_EQ(first, second);
  EXPECT_FLOAT_EQ(second, 58);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2053 measured nodes in a cached subtree grow each pass (issue), #2054 (PR)

Diagnosis. With a point scale factor set, `roundLayoutResultsToPixelGrid`
visits every node on each `calculateLayout`, including descendants served from
the cache. Their `dimension()` still holds the rounded value of the previous
pass, and rounding starts from that value, so a measured node grows by a
rounding step each pass while its ancestor is cached.

Result: the simple tree reproduces no drift. The issue's own tree, ported from
the JavaScript report to the C API (point scale 100, 30 measured labels in a
cached absolute list, the root relaid out five times), also gives no drift
(`worst label height error after 5 relayouts=0.0000`). **Reproduces: no** on
this base. PR #2054 applies cleanly and the full suite passes with it; three of its
four new tests fail on this base without its `PixelGrid.cpp` change (section 4).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2053(YGNodeConstRef, float, YGMeasureMode, float, YGMeasureMode) {
  return YGSize{50.4f, 20.3f};
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2053_CachedSubtreeMeasuredNodeDrift) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 300);
  YGNodeRef bar = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(bar, 10);
  YGNodeInsertChild(root, bar, 0);
  YGNodeRef container = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(container, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(container, 100);
  YGNodeInsertChild(root, container, 1);
  YGNodeRef text = YGNodeNewWithConfig(cfg);
  YGNodeSetMeasureFunc(text, measure2053);
  YGNodeInsertChild(container, text, 0);
  layoutRoot(root, 200, 300);
  const float firstH = YGNodeLayoutGetHeight(text);
  const float firstW = YGNodeLayoutGetWidth(text);
  float lastH = firstH;
  float lastW = firstW;
  for (int frame = 0; frame < 6; frame++) {
    YGNodeStyleSetHeight(bar, frame % 2 == 0 ? 11 : 10);
    layoutRoot(root, 200, 300);
    lastH = YGNodeLayoutGetHeight(text);
    lastW = YGNodeLayoutGetWidth(text);
  }
  std::printf("[2053] text first=%.4fx%.4f after 6 frames=%.4fx%.4f\n", firstW, firstH, lastW, lastH);
  EXPECT_FLOAT_EQ(firstH, lastH);
  EXPECT_FLOAT_EQ(firstW, lastW);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2053_PortCachedListLabelsStable) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetPointScaleFactor(cfg, 100);
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 620);
  YGNodeStyleSetPadding(root, YGEdgeAll, 24.3f);
  YGNodeRef bar = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(bar, 8);
  YGNodeStyleSetWidth(bar, 10);
  YGNodeInsertChild(root, bar, 0);
  YGNodeRef spacer = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(spacer, 517.37f);
  YGNodeInsertChild(root, spacer, 1);
  YGNodeRef anchor = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(anchor, 50.8f);
  YGNodeInsertChild(root, anchor, 2);
  YGNodeRef list = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetPositionType(list, YGPositionTypeAbsolute);
  YGNodeStyleSetPositionPercent(list, YGEdgeBottom, 110);
  YGNodeInsertChild(anchor, list, 0);
  YGNodeRef labels[30];
  for (int i = 0; i < 30; i++) {
    YGNodeRef row = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetPadding(row, YGEdgeVertical, 10);
    labels[i] = YGNodeNewWithConfig(cfg);
    YGNodeSetMeasureFunc(labels[i], [](YGNodeConstRef, float, YGMeasureMode, float, YGMeasureMode) {
      return YGSize{70.37f, 28.8f};
    });
    YGNodeInsertChild(row, labels[i], 0);
    YGNodeInsertChild(list, row, i);
  }
  float worst = 0;
  for (int frame = 0; frame < 5; frame++) {
    YGNodeStyleSetWidth(bar, 10 + static_cast<float>(frame % 2));
    layoutRoot(root, YGUndefined, YGUndefined);
    for (int i = 0; i < 30; i++) {
      worst = std::max(worst, std::fabs(YGNodeLayoutGetHeight(labels[i]) - 28.8f));
    }
  }
  std::printf("[2053 port] worst label height error after 5 relayouts=%.4f\n", worst);
  EXPECT_LT(worst, 0.005f);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1965 measure cache compares net and gross space with a margin (PR)

Diagnosis. `newSizeIsStricterAndStillValid` receives the new size without the
margin, but the cached size with the margin. The comparison can then decide a
container grew when it shrank or the reverse, and reuse a truncated measurement.

Result: the PR's scenario as written here (a child with a top margin of 5 in a
column of fixed width) gives `compressed=3.00 grown=10.00`, which is correct.
**Reproduces: no** for this tree. The PR's own test
(`remeasure_when_container_grows_with_child_margin`) fails before the fix in
its author's run. A three-way merge conflicts in `yoga/algorithm/Cache.cpp`, so
the PR was not applied.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1965_MeasureCacheWithMarginWhenContainerGrows) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef container = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(container, YGFlexDirectionColumn);
  YGNodeInsertChild(root, container, 0);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetMargin(child, YGEdgeTop, 5);
  YGNodeInsertChild(container, child, 0);
  YGNodeSetMeasureFunc(child, [](YGNodeConstRef, float, YGMeasureMode, float h, YGMeasureMode hm) {
    return YGSize{10, hm == YGMeasureModeAtMost ? std::min(h, 10.0f) : 10.0f};
  });
  layoutRoot(root, 100, 8);
  const float compressed = YGNodeLayoutGetHeight(child);
  layoutRoot(root, 100, 100);
  const float grown = YGNodeLayoutGetHeight(child);
  std::printf("[1965] compressed=%.2f grown=%.2f (expected 10)\n", compressed, grown);
  EXPECT_FLOAT_EQ(grown, 10);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1003 cached child height ignores min and max percentages (issue)

Result: `child h=12.00 (expected 12)`: **reproduces: no**. The parent is laid
out at undefined height, then at 30, and the child gets 12.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1003_CachedChildMinMaxPercent) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef parent = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(parent, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(parent, 100);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(child, 10);
  YGNodeStyleSetMinHeightPercent(child, 40);
  YGNodeStyleSetMaxHeightPercent(child, 60);
  YGNodeInsertChild(parent, child, 0);
  layoutRoot(parent, YGUndefined, YGUndefined);
  layoutRoot(parent, 100, 30);
  std::printf("[1003] child h=%.2f (expected 12)\n", YGNodeLayoutGetHeight(child));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(child), 12);
  YGNodeFreeRecursive(parent);
  YGConfigFree(cfg);
}
```

### #683 a leaf shrinks on each layout when an ancestor moves across an axis (issue)

Result: the leaf stays 100 wide over 100 moves of its ancestor by 1.75 points:
`smallest leaf width over 100 moves=100.00`. **Reproduces: no.** The shrinking
the report describes does not occur on this base. Note that the report says the
same happens with absolute positioning, which this test does not cover.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I683_LeafShrinksWhenAncestorMoves) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef top = YGNodeNewWithConfig(cfg);
  YGNodeRef mid = YGNodeNewWithConfig(cfg);
  YGNodeRef leaf = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(leaf, 100);
  YGNodeStyleSetHeight(leaf, 100);
  YGNodeInsertChild(mid, leaf, 0);
  YGNodeInsertChild(top, mid, 0);
  YGNodeInsertChild(root, top, 0);
  YGNodeStyleSetPosition(top, YGEdgeLeft, 5);
  YGNodeStyleSetPosition(top, YGEdgeTop, 5);
  layoutRoot(root, YGUndefined, YGUndefined);
  float minWidth = YGNodeLayoutGetWidth(leaf);
  for (int i = 0; i < 100; i++) {
    const float pos = YGNodeLayoutGetLeft(top);
    YGNodeStyleSetPosition(top, YGEdgeLeft, pos - 1.75f);
    layoutRoot(root, YGUndefined, YGUndefined);
    minWidth = std::min(minWidth, YGNodeLayoutGetWidth(leaf));
  }
  std::printf("[683] smallest leaf width over 100 moves=%.2f (expected 100)\n", minWidth);
  EXPECT_FLOAT_EQ(minWidth, 100);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2043 FitContent measurements reused (PR)

Diagnosis. `computeFlexBasisForChild` measures a child of a column container with
the container's height as the FitContent available height. In a scroll view
that height is the height of all the content, so every added row invalidates
the measurement, and the measurement is only reused when the available size
matches. The PR reuses unconstrained measurements.

No reproduction was written for this item: its behaviour is performance, and
the PR's own tests (`unconstrained_fit_content_height_measure_is_reused` and
others, all counting measure calls) are the evidence. The PR applies cleanly and
the full suite passes with it (section 4).

### #1964 `fixFlexBasisFitContent` collapses a node on relayout (PR)

Diagnosis. The PR fixes a relayout path of the experimental feature
`FixFlexBasisFitContent` that collapses a node to 0. The path is behind an
experimental flag that nacar does not set, and #1980 proposes removing the
flag. A three-way merge conflicts in `yoga/algorithm/CalculateLayout.cpp`.
**Reproduces: unclear** (the XML fixture was not ported).

### #1552 flexBasis does not recalculate on rotation (issue, React Native)

Diagnosis. The report is a React Native Android rotation case. It is the same
symptom as #2019 (a flex basis that stays at the previous orientation's value).
**Reproduces: unclear** here (not ported); the #2019 reproduction above
reproduces that mechanism. A fix for #2019 should be tested against this one.

### #1161 stale flex basis with cached values (PR, old)

Diagnosis. An old fix for the same stale-basis family as #2019, from 2022. Its
test (`YGMeasureCacheTest.cpp`) conflicts on this base. It is superseded in
purpose by #2020. **Reproduces: unclear** (not run); recommendation: needs a
decision, because the fix should be taken from #2020.

### #1017, #1681 (PRs, old)

#1017 (missing invalidation when the owner size is undefined, fixing #1003) and
#1681 (cleanup of `canUseCachedMeasurement`) do not apply: three-way conflicts in
`tests/YGRelayoutTest.cpp`, `yoga/YGLayout.h` (modify/delete) and
`yoga/algorithm/Cache.cpp`. #1003 itself does not reproduce on this base (see
above), so #1017 is not needed for that report. Not run.

### #2089 cloneChildrenIfNeeded calls cloneChildIfNeeded out of line (issue)

Diagnosis. #2058 changed `Node::cloneChildrenIfNeeded` (`yoga/node/Node.cpp:425`)
into a loop that calls `cloneChildIfNeeded(i)` for every child, where it used
to run the clone steps inline. The out-of-line call costs a function call and an
index check per child on every layout. In a 1,000-child column laid out 11 times
the report measures a regression.

On this base the function is still the loop (`Node.cpp:425-429`). Reproduction
not timed (it is a constant-factor cost, and this pass did not have a baseline
build to compare it against). **Reproduces: unclear.** Recommendation: write a
fix (restore the inline loop) and measure with `benchmark/captures`.

### #2007 min-content recursion (issue)

Diagnosis. `computeMinContentMainSize` is per axis, and the container branch
recurses into every child twice (once per axis). The report says the time doubles
per nesting level.

Reproduction (timing only, 200 layouts per depth, a row of nested containers
with one sibling each, errata `None`):

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2007_MinContentDepthTiming) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetErrata(cfg, YGErrataNone);
  for (int depth : {10, 12, 14, 16, 18}) {
    YGNodeRef root = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef node = root;
    for (int d = 0; d < depth; d++) {
      YGNodeRef container = YGNodeNewWithConfig(cfg);
      YGNodeStyleSetFlexShrink(container, 1);
      YGNodeInsertChild(node, container, 0);
      YGNodeRef sibling = YGNodeNewWithConfig(cfg);
      YGNodeStyleSetWidth(sibling, 5);
      YGNodeStyleSetHeight(sibling, 5);
      YGNodeInsertChild(node, sibling, 1);
      node = container;
    }
    YGNodeRef leaf = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(leaf, 20);
    YGNodeStyleSetHeight(leaf, 20);
    YGNodeInsertChild(node, leaf, 0);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 200; i++) {
      YGNodeStyleSetHeight(leaf, 20 + static_cast<float>(i % 2));
      layoutRoot(root, 100, YGUndefined);
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start);
    std::printf("[2007] depth=%d 200 layouts: %.2f ms\n", depth, elapsed.count());
    YGNodeFreeRecursive(root);
  }
  YGConfigFree(cfg);
}
```

Result on this base (two runs): depth 10: 262 to 272 ms; 12: 336 to 414 ms; 14:
473 to 509 ms; 16: 638 to 691 ms; 18: 839 to 918 ms. The growth is about 1.16 per
level, not 2. The tree is not the report's tree, so the doubling is not
confirmed or excluded. **Reproduces: unclear.** The double recursion is visible
in the code and a fix is cheap (compute both axes in one walk).

### #2232 a relayout allocates once per flex line (issue)

Diagnosis. `calculateFlexLine` (`yoga/algorithm/FlexLine.cpp:32`) declares
`itemsInFlow` and calls `reserve(node->getChildCount())` for every line of every
container it lays out. A relayout that changes one leaf therefore allocates
once per line, even when nothing else changed. For an application that wants no
allocation per frame this is the only steady-state allocation in a plain flex tree.

Reproduction: `operator new` is counted around a relayout after one leaf changes
(12 leaves of 40 by 10, row wrap in 100 points, 6 lines). Result:
`allocations during relayout with one changed leaf = 6`. **Reproduces: yes.**

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2232_RelayoutAllocatesPerFlexLine) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 300);
  YGNodeRef leaves[12];
  for (int i = 0; i < 12; i++) {
    leaves[i] = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(leaves[i], 40);
    YGNodeStyleSetHeight(leaves[i], 10);
    YGNodeInsertChild(root, leaves[i], i);
  }
  layoutRoot(root, 100, 300);
  YGNodeStyleSetHeight(leaves[0], 11);
  gAllocations = 0;
  gCountAllocations = true;
  layoutRoot(root, 100, 300);
  gCountAllocations = false;
  std::printf("[2232] allocations during relayout with one changed leaf = %zu\n", gAllocations);
  EXPECT_EQ(gAllocations, 0U);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

The reproduction replaces the global `operator new` in the test binary for the
duration of the test. It is a temporary scratch file; a real test would need to
scope the counter.

### #2098 aspect ratio whose height overflows float (issue)

Diagnosis. A column root holds an item with width 100 and aspect ratio 1e-37, so
the implied height is 1e39, past `float`'s range. The item is laid out at 0 by 0
instead of keeping its width. This is a non-finite intermediate that reaches a
layout, so it is listed under NaN or infinity.

Result: `item 0 x 0`, expected width 100 and a finite height: **reproduces: yes**.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2098_AspectRatioHeightOverflowsFloat) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeRef item = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(item, 100);
  YGNodeStyleSetAspectRatio(item, 1e-37f);
  YGNodeInsertChild(root, item, 0);
  layoutRoot(root, 750, 1334);
  std::printf("[2098] item %.4g x %.4g\n", YGNodeLayoutGetWidth(item), YGNodeLayoutGetHeight(item));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(item), 100);
  EXPECT_TRUE(std::isfinite(YGNodeLayoutGetHeight(item)));
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

## 2.2 Flex sizing, wrap and cross-axis alignment

Every reproduction below is a test in `tests/TriageReproScratch.cpp` (the
scratch file, not committed). "Reproduces: yes" means the assertion fails on
`nacar` HEAD `triage` (upstream main b38f9324 plus NACAR.md). The expected
values are CSS values unless noted.

### #2070 flex-shrink weights use the border-box basis (issue)

Diagnosis. Each shrinking item's share of the negative free space is its
shrink factor times its basis. `FlexLine.cpp:117` accumulates
`totalFlexShrinkScaledFactors` from `computedFlexBasis`, which for Yoga is the
border-box size (padding and border included). CSS scales by the inner flex base
size (the content box). An item with padding gives up more space than CSS allows,
and `distributeFreeSpaceSecondPass` (`CalculateLayout.cpp:841`) then applies that
weight to the free space.

Result: `a=87.00 b=113.00`; CSS gives `85 115` (b has 30 of padding, so its inner
base is 100, the same as a). **Reproduces: yes.** The default errata do not
matter here.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2070_FlexShrinkWeightsInnerBaseSize) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 100);
  YGNodeRef a = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(a, 100);
  YGNodeStyleSetFlexShrink(a, 1);
  YGNodeRef b = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(b, 130);
  YGNodeStyleSetPadding(b, YGEdgeRight, 30);
  YGNodeStyleSetFlexShrink(b, 1);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(root, b, 1);
  layoutRoot(root, YGUndefined, YGUndefined);
  std::printf("[2070] a=%.2f b=%.2f\n", YGNodeLayoutGetWidth(a), YGNodeLayoutGetWidth(b));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(a), 85);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(b), 115);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2230 a wrapping row breaks its line with a zero basis for a flexible item (issue)

Diagnosis. `computeFlexBasisForChildren` (`yoga/algorithm/FlexBasis.h`, around
line 790) sets the computed flex basis of a single flexible child to 0 when the
main axis is `StretchFit`, so that child is sized to fill the remaining space.
`calculateFlexLine` (`FlexLine.cpp:77`) uses `computedFlexBasis` to decide how
many items fit on a line. With a wrapping row the zero basis lets the next item
onto the first line instead of wrapping it.

Result: both items share the first line; the first item is 150 wide where 300
is expected, and the second item sits at left 150, top 0. **Reproduces: yes.**
The flexible child is the first of two items, which is the case the basis rule
targets.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2230_WrapBreaksLineWithFlexibleBasis) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeRef first = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexGrow(first, 1);
  YGNodeStyleSetFlexShrink(first, 1);
  YGNodeStyleSetFlexBasis(first, 200);
  YGNodeStyleSetHeight(first, 20);
  YGNodeRef second = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(second, 150);
  YGNodeStyleSetHeight(second, 20);
  YGNodeInsertChild(root, first, 0);
  YGNodeInsertChild(root, second, 1);
  layoutRoot(root, YGUndefined, YGUndefined);
  std::printf("[2230] first w=%.2f | second left=%.2f top=%.2f w=%.2f\n",
              YGNodeLayoutGetWidth(first), YGNodeLayoutGetLeft(second),
              YGNodeLayoutGetTop(second), YGNodeLayoutGetWidth(second));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(first), 300);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(second), 20);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(second), 0);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2200 flex overflow check tolerates float rounding (PR)

Diagnosis (from the PR body). The check that sets `HadOverflow` compares the
float sum of item sizes exactly. Nine items of 333.3 in a row of 2999.7 fill the
row in decimal arithmetic, but the float sum is slightly larger, so the flag is
set. The PR body says #1374 moved the flex check to the current line and #2115
applied the same rounding fix to grid; the PR adds the same tolerance to flex,
with no change in layout.

Result: `hadOverflow=1`, expected 0. **Reproduces: yes.** The PR applies with
`git apply --check`, and the full suite passes with it applied (section 4).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2200_FlexOverflowFloatTolerance) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef row = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetWidth(row, 2999.7f);
  for (size_t i = 0; i < 9; i++) {
    YGNodeRef item = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(item, 333.3f);
    YGNodeInsertChild(row, item, i);
  }
  layoutRoot(row, YGUndefined, YGUndefined);
  std::printf("[2200] hadOverflow=%d\n", YGNodeLayoutGetHadOverflow(row));
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(row));
  YGNodeFreeRecursive(row);
  YGConfigFree(cfg);
}
```

### #1033 flex-grow below one gives a different size when flex-shrink changes (issue)

Result: with `flexShrink: 0` the item grows to 75; with `flexShrink: 1` it stays
at 50. The grow factor 0.5 is applied in one case and not the other, and the
item has free space in both. The cause was not isolated here; the default errata
include `FlexFactorSumBelowOneIgnored` (`yoga/config/Config.h`), which is the
first thing to check. **Reproduces: yes.** Whether the expected value is 75 in
both cases (CSS) or 50 in both (the errata) is a decision for the owner, so the
recommendation is "needs a decision".

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1033_FlexGrowBelowOneIgnoresShrink) {
  float widths[2];
  for (int i = 0; i < 2; i++) {
    YGConfigRef cfg = YGConfigNew();
    YGNodeRef root = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(root, 100);
    YGNodeStyleSetHeight(root, 10);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeRef child = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(child, 50);
    YGNodeStyleSetFlexGrow(child, 0.5f);
    YGNodeStyleSetFlexShrink(child, static_cast<float>(i));
    YGNodeInsertChild(root, child, 0);
    layoutRoot(root, YGUndefined, YGUndefined);
    widths[i] = YGNodeLayoutGetWidth(child);
    YGNodeFreeRecursive(root);
    YGConfigFree(cfg);
  }
  std::printf("[1033] shrink 0 -> w=%.2f, shrink 1 -> w=%.2f (both expected 75)\n", widths[0], widths[1]);
  EXPECT_FLOAT_EQ(widths[0], 75);
  EXPECT_FLOAT_EQ(widths[1], 75);
}
```

### #2048 auto cross margin ignored in wrapping rows and baseline rows (issue), #2059 (PR)

Diagnosis (from the #2048 body and the #2059 diff). With `flexWrap` set, or in a
row where an item uses `baseline` alignment, a child with an auto cross-axis
margin goes through the alignment switch in the cross-axis pass, which ignores
the auto margins. The #2059 diff adds a branch before that switch that resolves
the auto margins against the line's remaining cross space and places the child
directly (with the `continue`). The PR body also asks for the final line size
to be used and for wrap-reverse and relative offsets to be handled.

Result: the second item is at top 0; CSS gives 40 (50 is the line height, 10 is
the item). **Reproduces: yes.** #2059 conflicts with the base in
`yoga/algorithm/CalculateLayout.cpp` (three-way merge fails), so it is not
applied; a port is needed.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2048_AutoCrossMarginInWrappingRow) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef row = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(row, YGWrapWrap);
  YGNodeStyleSetWidth(row, 200);
  YGNodeStyleSetHeight(row, 100);
  YGNodeRef tall = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(tall, 50);
  YGNodeStyleSetHeight(tall, 50);
  YGNodeRef shortItem = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(shortItem, 50);
  YGNodeStyleSetHeight(shortItem, 10);
  YGNodeStyleSetMarginAuto(shortItem, YGEdgeTop);
  YGNodeInsertChild(row, tall, 0);
  YGNodeInsertChild(row, shortItem, 1);
  layoutRoot(row, 200, 100);
  std::printf("[2048] short top=%.2f (expected 40)\n", YGNodeLayoutGetTop(shortItem));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(shortItem), 40);
  YGNodeFreeRecursive(row);
  YGConfigFree(cfg);
}
```

### #2060 main-axis margins dropped when stretching an item with an aspect ratio (PR), issue #1788

Diagnosis (from the #2060 diff). In `computeFlexBasisForChild`, the stretch
branch that derives an item's height from its aspect ratio computes
`(childWidth - marginRow) / ratio` but does not add the vertical margin back
(`marginColumn`). The PR adds `marginColumn` (and the mirrored `marginRow` in the
other branch). The PR's gentest fixtures cover the issue 1788 layout (a 200 by
300 column, `align-self: stretch`, `aspect-ratio: 2`, `margin: 20px`).

Result: the child is 80 by 40 at top 130. CSS gives 160 by 80 at top 110.
**Reproduces: yes.** The PR conflicts in `CalculateLayout.cpp` and in the
JavaScript generated tests, so it is not applied; a port of the two-line formula
change is the fix.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2060_AspectRatioStretchMarginColumn) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 300);
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeStyleSetJustifyContent(root, YGJustifyCenter);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetAspectRatio(child, 2);
  YGNodeStyleSetAlignSelf(child, YGAlignStretch);
  YGNodeStyleSetMargin(child, YGEdgeAll, 20);
  YGNodeInsertChild(root, child, 0);
  layoutRoot(root, 200, 300);
  std::printf("[2060] child left=%.2f top=%.2f w=%.2f h=%.2f (CSS: 20 110 160 80)\n",
              YGNodeLayoutGetLeft(child), YGNodeLayoutGetTop(child),
              YGNodeLayoutGetWidth(child), YGNodeLayoutGetHeight(child));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(child), 160);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(child), 80);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(child), 110);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1993 space between wrapped lines with `center` or `flex-end` items (PR)

Diagnosis (from the PR body). The PR body says `lineHeight += crossDimLead` is
applied before item alignment, which makes `align-items: center` or `flex-end`
extend past the line when `align-content` is `space-between` or `space-around`
and the container wraps. The PR changes `yoga/Yoga.cpp` and adds gentest,
Java and JavaScript fixtures; it does not touch `CalculateLayout.cpp`.

Result: on this base the PR scenario (width 150, height 100, five items 50 by 10,
row wrap, `flex-end`) places the last item at top 90 and the centre variant
places it at top 85 for the centred line. The two-line `space-between` case
gives 190. **Reproduces: no.** The base already contains `0d960153`
(Move min-content walk and multi-line alignment out of CalculateLayout,
#2226), which is in this history (`git merge-base --is-ancestor` passes); the
reproduction passes whether or not that commit is the reason. Recommendation:
already fixed on this base, apply the PR's fixtures only if they still add
coverage.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1993_PrScenarioFlexEndSpaceBetween) {
  for (const YGAlign alignItems : {YGAlignFlexEnd, YGAlignCenter}) {
    YGConfigRef cfg = YGConfigNew();
    YGNodeRef root = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(root, YGWrapWrap);
    YGNodeStyleSetAlignContent(root, YGAlignSpaceBetween);
    YGNodeStyleSetAlignItems(root, alignItems);
    YGNodeStyleSetWidth(root, 150);
    YGNodeStyleSetHeight(root, 100);
    for (int i = 0; i < 5; i++) {
      YGNodeRef c = YGNodeNewWithConfig(cfg);
      YGNodeStyleSetWidth(c, 50);
      YGNodeStyleSetHeight(c, 10);
      YGNodeInsertChild(root, c, i);
    }
    layoutRoot(root, 150, 100);
    std::printf("[1993 pr align=%d] child0 top=%.2f child3 top=%.2f (expected 0 and 90)\n",
                static_cast<int>(alignItems), YGNodeLayoutGetTop(YGNodeGetChild(root, 0)),
                YGNodeLayoutGetTop(YGNodeGetChild(root, 3)));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 3)), 90) << "align " << alignItems;
    YGNodeFreeRecursive(root);
    YGConfigFree(cfg);
  }
}
```

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1993_AlignContentCenterWithCenteredItems) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetAlignContent(root, YGAlignCenter);
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 200);
  YGNodeRef first = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(first, 150);
  YGNodeStyleSetHeight(first, 20);
  YGNodeRef second = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(second, 150);
  YGNodeStyleSetHeight(second, 10);
  YGNodeInsertChild(root, first, 0);
  YGNodeInsertChild(root, second, 1);
  layoutRoot(root, 200, 200);
  std::printf("[1993 center] first top=%.2f (line 1 spans 85..105, centred top 85) second top=%.2f\n",
              YGNodeLayoutGetTop(first), YGNodeLayoutGetTop(second));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(first), 85);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1993_CenteredItemInSpaceBetweenLines) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetAlignContent(root, YGAlignSpaceBetween);
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 200);
  YGNodeRef first = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(first, 150);
  YGNodeStyleSetHeight(first, 20);
  YGNodeRef second = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(second, 150);
  YGNodeStyleSetHeight(second, 10);
  YGNodeInsertChild(root, first, 0);
  YGNodeInsertChild(root, second, 1);
  layoutRoot(root, 200, 200);
  std::printf("[1993] second top=%.2f bottom=%.2f (line 2 is 10 tall, spans 190..200)\n",
              YGNodeLayoutGetTop(second), YGNodeLayoutGetTop(second) + YGNodeLayoutGetHeight(second));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(second), 190);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1792 `alignContent: stretch` does not stretch wrapped lines (issue)

The report (an Expo snack) is about `flexDirection: column` with `flexWrap: wrap`.
The snack was not opened (no network is used for this work), so the scenario is
rebuilt from the description. Both variants were run.

Result: row (four 60 by 20 items in 200 by 200): the fourth item is at top 100,
as CSS does. Column (four 60 by 80 items in 200 by 200): the third item is at left
100, as CSS does. **Reproduces: no** for both. Recommendation: no core change;
ask the reporter for the snack's style.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1792_AlignContentStretchWrappingRow) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetAlignContent(root, YGAlignStretch);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 200);
  for (int i = 0; i < 4; i++) {
    YGNodeRef c = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(c, 60);
    YGNodeStyleSetHeight(c, 20);
    YGNodeInsertChild(root, c, i);
  }
  layoutRoot(root, 200, 200);
  std::printf("[1792] item3 top=%.2f item0 top=%.2f (expected 100)\n",
              YGNodeLayoutGetTop(YGNodeGetChild(root, 3)), YGNodeLayoutGetTop(YGNodeGetChild(root, 0)));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 3)), 100);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1792_AlignContentStretchWrappingColumn) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetAlignContent(root, YGAlignStretch);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 200);
  for (int i = 0; i < 4; i++) {
    YGNodeRef c = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(c, 60);
    YGNodeStyleSetHeight(c, 80);
    YGNodeInsertChild(root, c, i);
  }
  layoutRoot(root, 200, 200);
  std::printf("[1792col] item2 left=%.2f item0 left=%.2f (CSS: 100, 0)\n",
              YGNodeLayoutGetLeft(YGNodeGetChild(root, 2)), YGNodeLayoutGetLeft(YGNodeGetChild(root, 0)));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(YGNodeGetChild(root, 2)), 100);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1796 `maxWidth` below `paddingLeft` (issue)

Expected (from the report): the container is 10 wide. Result: 100 wide. In CSS
with `box-sizing: border-box` the used width cannot be below the padding plus
border, so 100 is the CSS value. **Reproduces: no** (not a bug in the core).
Recommendation: not relevant to the core; answer the reporter.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1796_MaxWidthBelowPadding) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetMaxWidth(root, 10);
  YGNodeStyleSetPadding(root, YGEdgeLeft, 100);
  layoutRoot(root, YGUndefined, YGUndefined);
  std::printf("[1796] width=%.2f (border-box: padding 100 is the floor)\n", YGNodeLayoutGetWidth(root));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(root), 100);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1974 guard for a near-zero total shrink factor (PR), #1783 (issue)

Diagnosis (from the #1974 body). When all flex children are frozen at their
minimum in the first pass, `totalFlexShrinkScaledFactors` cancels to a value
near zero rather than exactly zero, and the guard in `distributeFreeSpaceSecondPass`
uses exact equality. The #1783 reporter suggests `<= 0.001`; the PR body links
#1665. The PR conflicts in `tests/YGFlexShrinkBorderBugTest.cpp` (add/add) and in
`CalculateLayout.cpp`. **Reproduces: unclear.** No input that reaches the
near-zero sum was constructed here. Recommendation: apply after a port; the
guard is a few lines.

### #1980 remove the gated flex-basis `fit-content` behaviour (PR, meta-exported), #1911 back-out (PR)

#1980 removes the runtime gate of `FixFlexBasisFitContent` and the generated
feature-flag surface. Its merge conflicts are in `enums.py`,
`yoga/YGEnums.cpp` and the generated JavaScript and Kotlin enums. #1911 backs
out `fixYogaFlexBasisFitContentInMainAxis` "due to bugs" (its body names
react-native#55897); it conflicts in `enums.py`, `YogaErrata.java` and generated
fixtures. Both are meta-exported, so they cannot be applied without the enum
generator. **Not run.** Recommendation: needs a decision (the ungated behaviour
is also the subject of #1964, a PR about layout collapse on re-layout).

### #1849, #1704 flex and alignment reports (issues)

Not reproduced. #1849 (`flex-wrap` plus `align-items` under web defaults) is
two images. #1704 (`alignItems: center` lets content exceed its container)
links a playground. Neither gives a tree that can be run here. **Reproduces:
unclear.** Recommendation: needs a decision; ask for the tree.

### #1998 `flex-wrap: balance` (issue, feature)

Feature request. Chromium ships `flex-wrap: balance`; Yoga has no equivalent
enum value in this base. **Not applicable** as a bug. Recommendation: needs a
decision, a feature for the owner.

## 2.3 Min, max, aspect ratio, percentages, absolute positioning and pixel rounding

### #2098 aspect ratio whose derived height overflows float (issue)

Diagnosis (from the issue body). A column root holds one item of width 100 with
`aspectRatio: 1e-37`. The derived height, 1e39, is outside the range of `float`,
so the item is laid out at its padding and border only. The NaN-or-infinity
class of bug: the result depends on an intermediate value that is not finite.

Result: the item is 0 by 0; the expected width is 100. **Reproduces: yes.**
Recommendation: write a fix (clamp or reject a derived size that is not
finite, and keep the item at its specified width).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2098_AspectRatioHeightOverflowsFloat) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeRef item = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(item, 100);
  YGNodeStyleSetAspectRatio(item, 1e-37f);
  YGNodeInsertChild(root, item, 0);
  layoutRoot(root, 750, 1334);
  std::printf("[2098] item %.4g x %.4g\n", YGNodeLayoutGetWidth(item), YGNodeLayoutGetHeight(item));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(item), 100);
  EXPECT_TRUE(std::isfinite(YGNodeLayoutGetHeight(item)));
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2027 `space-around` misplaces the first child when children have a measure function (issue)

Diagnosis. The issue's JavaScript example shows that fixed-size children lay out
correctly and measured children do not. The C++ reproduction measures the first
child with a fixed measure function; the first child's left edge is 0 where it
should be 1 (the free space is split around the children). With the measure
output set to zero the result is correct, which points at the measured size
entering the free-space calculation.

Result: `a.left=0`, expected 1. **Reproduces: yes** (measured case only).
Recommendation: write a fix. Relevance to nacar is high: nacar uses text
measure functions and can set `justify: space-around`.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

YGSize measure2027(YGNodeConstRef, float, YGMeasureMode, float, YGMeasureMode) {
  return YGSize{1, 1};
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2027_SpaceAroundFirstChildWithMeasure) {
  for (const bool measured : {false, true}) {
    YGNodeRef root = YGNodeNew();
    YGNodeStyleSetWidth(root, 5);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetJustifyContent(root, YGJustifySpaceAround);
    YGNodeRef a = YGNodeNew();
    YGNodeRef b = YGNodeNew();
    if (measured) {
      YGNodeSetMeasureFunc(a, measure2027);
      YGNodeSetMeasureFunc(b, measure2027);
    } else {
      YGNodeStyleSetWidth(a, 1);
      YGNodeStyleSetHeight(a, 1);
      YGNodeStyleSetWidth(b, 1);
      YGNodeStyleSetHeight(b, 1);
    }
    YGNodeInsertChild(root, a, 0);
    YGNodeInsertChild(root, b, 1);
    layoutRoot(root, YGUndefined, YGUndefined);
    std::printf("[2027] measured=%d a.left=%.2f b.left=%.2f\n", measured,
                YGNodeLayoutGetLeft(a), YGNodeLayoutGetLeft(b));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(a), 1) << "measured=" << measured;
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(b), 3) << "measured=" << measured;
    YGNodeFreeRecursive(root);
  }
}
```

### #2215 half-pixel percentage edges round one pixel away from Chrome (issue)

Diagnosis (from the issue body). A percentage length can put an edge exactly on
a half pixel. Yoga rounds it up and Chrome rounds it down, so a box can be one
pixel wider or narrower than in Chrome. The issue's tree is the gentest template
(column flex, `box-sizing: border-box`, width 101).

Result: width 46, Chrome 45. **Reproduces: yes**, but this is a tie-breaking
choice, not a layout error. Recommendation: needs a decision (keep round-half-up
for consistency, or match Chrome).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2215_PercentEdgeHalfPixelRoundsLikeChrome) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetPointScaleFactor(cfg, 1.0f);
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(root, 101);
  YGNodeStyleSetHeight(root, 10);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetMarginPercent(child, YGEdgeLeft, 5);
  YGNodeStyleSetWidthPercent(child, 45);
  YGNodeStyleSetHeight(child, 10);
  YGNodeInsertChild(root, child, 0);
  layoutRoot(root, YGUndefined, YGUndefined);
  std::printf("[2215] left=%.2f width=%.2f (Chrome: width 45)\n", YGNodeLayoutGetLeft(child),
              YGNodeLayoutGetWidth(child));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(child), 45);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2222 intrinsic width of a single-line column whose item has an aspect ratio (PR)

Diagnosis (from the PR body). A content-sized single-line column can derive its
width from an item's height after flexing. The max-content width should come from
the largest intrinsic width contribution of the items (PR body). The PR is stacked
on #2226, which is already in the base.

Result: width 270, expected 180. **Reproduces: yes.** `git apply --check` passes;
the full-suite run is in section 4. Recommendation: apply the PR.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2222_ColumnWidthFromAspectRatioItem) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef column = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(column, YGFlexDirectionColumn);
  YGNodeStyleSetHeight(column, 200);
  YGNodeRef aspect = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetAspectRatio(aspect, 2);
  YGNodeStyleSetFlexGrow(aspect, 0.5f);
  YGNodeStyleSetFlexBasisPercent(aspect, 45);
  YGNodeStyleSetPaddingPercent(aspect, YGEdgeTop, 50);
  YGNodeRef sibling = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(sibling, 180);
  YGNodeStyleSetHeight(sibling, 20);
  YGNodeInsertChild(column, aspect, 0);
  YGNodeInsertChild(column, sibling, 1);
  YGNodeInsertChild(root, column, 0);
  layoutRoot(root, YGUndefined, YGUndefined);
  std::printf("[2222] column w=%.2f aspect w=%.2f (Chrome: 180, 180)\n",
              YGNodeLayoutGetWidth(column), YGNodeLayoutGetWidth(aspect));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(column), 180);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(aspect), 180);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2228 `max-content` honoured in width, height and flex-basis (PR; supersedes #2012)

Diagnosis (from the PR body). Yoga stores the `max-content` keyword for width,
height and flex-basis but lays it out as `auto`, so a box with `max-content`
takes whatever space its parent offers. The PR body says it supersedes #2012 (its
first version). #2012 is therefore not separately applied.

Result (`I2228_MaxContentWidthHonoured`): width 150, expected 200. **Reproduces:
yes.** Relevance: nacar does not set `max-content` (its width is point, percent or
auto), so the effect is medium at most. Recommendation: apply the PR, close #2012.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2228_MaxContentWidthHonoured) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef column = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(column, 150);
  YGNodeRef row = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidthMaxContent(row);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeRef leaf = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(leaf, 200);
  YGNodeStyleSetHeight(leaf, 10);
  YGNodeInsertChild(row, leaf, 0);
  YGNodeInsertChild(column, row, 0);
  layoutRoot(column, 150, YGUndefined);
  std::printf("[2228] max-content row width=%.2f (expected 200)\n", YGNodeLayoutGetWidth(row));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(row), 200);
  YGNodeFreeRecursive(column);
  YGConfigFree(cfg);
}
```

### #2067 child pinned with `bottom: 0` ends a pixel above its parent (issue), fixed by #2068 (PR)

Diagnosis (from the issue and PR bodies). `roundLayoutResultsToPixelGrid`
(`yoga/algorithm/PixelGrid.cpp`) takes a node's position from its relative offset
but its size from the absolute edges. On a fractional parent, a child pinned to the
bottom edge ends one pixel short. #2068 takes the position from the same absolute
edges as the size.

Result: top 0, expected 1 (the parent's rounded top is 0 with height 11, the child
height is 10). **Reproduces: yes.** Section 4 records the #2068 cycle: it applies,
builds, and passes the full suite with its five new tests.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2067_PinnedBottomChildFlushWithFractionalParent) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetPointScaleFactor(cfg, 1.0f);
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef parent = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetPositionType(parent, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(parent, YGEdgeTop, 0.25f);
  YGNodeStyleSetWidth(parent, 100);
  YGNodeStyleSetHeight(parent, 10.5f);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(child, YGEdgeBottom, 0);
  YGNodeStyleSetWidth(child, 100);
  YGNodeStyleSetHeight(child, 10.25f);
  YGNodeInsertChild(parent, child, 0);
  YGNodeInsertChild(root, parent, 0);
  layoutRoot(root, YGUndefined, YGUndefined);
  std::printf("[2067] parent top=%.2f h=%.2f | child top=%.2f h=%.2f\n", YGNodeLayoutGetTop(parent),
              YGNodeLayoutGetHeight(parent), YGNodeLayoutGetTop(child), YGNodeLayoutGetHeight(child));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(child), 1);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(child), 10);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2060 is in section 2.2; #2054 (PR, rounding in cached subtrees) is in section 2.1

### #2224 `YGNodeLayoutGetMargin` returns 0 for an auto margin (issue)

Diagnosis (from the issue body). The getter reports the margin style value, so an
auto margin reads 0, while the layout placed the item by the margin it took.
Result: the left margin reads 0, expected 200 (the space the margin took in a row
300 by 100). **Reproduces: yes.** Recommendation: write a fix in the C API getter.
Relevance to nacar: low (nacar sets no margins).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2224_LayoutGetMarginAutoIsUsedSpace) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef item = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(item, 50);
  YGNodeStyleSetHeight(item, 20);
  YGNodeStyleSetMarginAuto(item, YGEdgeLeft);
  YGNodeRef sibling = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(sibling, 50);
  YGNodeStyleSetHeight(sibling, 20);
  YGNodeInsertChild(root, item, 0);
  YGNodeInsertChild(root, sibling, 1);
  layoutRoot(root, 300, 100);
  std::printf("[2224] item left=%.2f margin left=%.2f\n", YGNodeLayoutGetLeft(item),
              YGNodeLayoutGetMargin(item, YGEdgeLeft));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(item), 200);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetMargin(item, YGEdgeLeft), 200);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1523 flex shorthand under web defaults sets the basis to `auto` (issue)

Diagnosis (from the issue body). With `UseWebDefaults`, `flex: 1` should set the
basis to zero (CSS), but the shorthand leaves it `auto`. Result: unit `auto`
(3), the value is NaN, and CSS expects a point value 0. The NaN is the reason it
ranks high. **Reproduces: yes.** Relevance to nacar is low (nacar does not enable
web defaults); the fix is small. Recommendation: write a fix.

```cpp
std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1523_WebDefaultsFlexShorthandBasis) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetUseWebDefaults(cfg, true);
  YGNodeRef node = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlex(node, 1);
  const YGValue basis = YGNodeStyleGetFlexBasis(node);
  std::printf("[1523] flex:1 under web defaults -> basis value=%.2f unit=%d (point=%d, auto=%d)\n", basis.value,
              static_cast<int>(basis.unit), static_cast<int>(YGUnitPoint), static_cast<int>(YGUnitAuto));
  EXPECT_EQ(basis.unit, YGUnitPoint);
  EXPECT_FLOAT_EQ(basis.value, 0);
  YGNodeFreeRecursive(node);
  YGConfigFree(cfg);
}
```

### #677 aspect ratio does not respect max-width (issue)

Result: a 100 by 200 box where the item should be 100 by 50 with a max width.
**Reproduces: yes.** Recommendation: write a fix (apply the max-width constraint
before the aspect-ratio result is used for height).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I677_AspectRatioRespectsMaxWidth) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeRef child = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(child, 400);
  YGNodeStyleSetMaxWidth(child, 100);
  YGNodeStyleSetAspectRatio(child, 2);
  YGNodeInsertChild(root, child, 0);
  layoutRoot(root, 1080, 768);
  std::printf("[677] child %.2f x %.2f (expected 100 x 50)\n", YGNodeLayoutGetWidth(child),
              YGNodeLayoutGetHeight(child));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(child), 100);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(child), 50);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1827 percentage width in an auto-width, centred parent (issue)

Result: width 0, expected 125 (50% of a 250 parent). The report's own numbers
confirm the expectation. **Reproduces: yes.** Recommendation: write a fix.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1827_PercentWidthInAutoWidthParent) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 350);
  YGNodeStyleSetHeight(root, 150);
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeRef wrap = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetPadding(wrap, YGEdgeAll, 10);
  YGNodeInsertChild(root, wrap, 0);
  YGNodeRef fixed = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(fixed, 250);
  YGNodeStyleSetHeight(fixed, 60);
  YGNodeRef half = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidthPercent(half, 50);
  YGNodeStyleSetHeight(half, 30);
  YGNodeInsertChild(wrap, fixed, 0);
  YGNodeInsertChild(wrap, half, 1);
  layoutRoot(root, 350, 150);
  std::printf("[1827] half width=%.2f (expected 125)\n", YGNodeLayoutGetWidth(half));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(half), 125);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1769 `minHeight: 100%` inside a padded parent (issue)

Result with the default errata: 160, expected 60 (the report's expected value).
The default errata include `FlexItemPercentMinMaxAgainstContainerOwner`
(`yoga/config/Config.h`). The reproduction was not run with that erratum cleared,
so the cause is not isolated. **Reproduces: yes** under the default errata.
Recommendation: needs a decision (the errata is the documented behaviour; the
issue asks for the other one).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I1769_MinHeightPercentInPaddedParent) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 350);
  YGNodeStyleSetHeight(root, 200);
  YGNodeStyleSetPadding(root, YGEdgeAll, 20);
  YGNodeRef mid = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetHeight(mid, 60);
  YGNodeRef leaf = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetMinHeightPercent(leaf, 100);
  YGNodeInsertChild(mid, leaf, 0);
  YGNodeInsertChild(root, mid, 0);
  layoutRoot(root, 350, 200);
  std::printf("[1769] leaf h=%.2f (expected 60)\n", YGNodeLayoutGetHeight(leaf));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(leaf), 60);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #1409 automatic minimum size under the default errata (issue)

Result with the default config: item width 17, CSS automatic minimum 80.
`MinSizeUndefinedInsteadOfAuto` is in the default errata, so the automatic
minimum is off by default. nacar does not call `YGConfigSetErrata`, so nacar sees
this result. **Reproduces: yes** (with the default errata). Recommendation: needs a
decision (the errata are the owner's choice). The auto-minimum bugs with the
errata set to none (#2078, #2079, #2080, #2082, #2088) are separate and do not
affect nacar's default configuration.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, Variant_I1409_DefaultErrataAutoMin) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef row = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetWidth(row, 100);
  YGNodeRef item = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(item, YGFlexDirectionRow);
  YGNodeStyleSetWidth(item, 200);
  YGNodeStyleSetFlexShrink(item, 1);
  YGNodeInsertChild(row, item, 0);
  YGNodeRef sized = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(sized, 80);
  YGNodeStyleSetHeight(sized, 20);
  YGNodeInsertChild(item, sized, 0);
  YGNodeRef sibling = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(sibling, 1000);
  YGNodeStyleSetFlexShrink(sibling, 1);
  YGNodeInsertChild(row, sibling, 1);
  layoutRoot(row, YGUndefined, YGUndefined);
  std::printf("[1409 default] item width=%.2f (CSS automatic minimum: 80)\n", YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(item), 80);
  YGNodeFreeRecursive(row);
  YGConfigFree(cfg);
}
```

### #1033 flex-grow below one ignores flex-shrink (issue)

Recorded in section 2.2 with the flex items.

### #2083, #2084, #2085 measure and relayout (issues)

Recorded in section 2.1 with the cache and relayout items.

### #2016 measured width rounding (PR)

Result: 23 physical pixels, which is the expected value. **Reproduces: no** on
this base. The PR (rounds a measure-function node so it is never below its
measured width) conflicts with the base in `YGRoundingMeasureFuncTest.cpp` and
`PixelGrid.cpp`, and was not run in section 4. Recommendation: already fixed
for this case; port the PR's test only if its own tests fail on the base.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

YGSize measure2016(YGNodeConstRef, float, YGMeasureMode, float, YGMeasureMode) {
  return YGSize{23.0f / 2.75f, 10};
}

TEST(TriageRepro, I2016_MeasuredWidthNotRoundedBelow) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetPointScaleFactor(cfg, 2.75f);
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetWidth(root, 500);
  YGNodeStyleSetHeight(root, 100);
  YGNodeRef leaf = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetPositionType(leaf, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(leaf, YGEdgeLeft, 103.9999008f / 2.75f);
  YGNodeSetMeasureFunc(leaf, measure2016);
  YGNodeInsertChild(root, leaf, 0);
  layoutRoot(root, 500, 100);
  const float physicalWidth = YGNodeLayoutGetWidth(leaf) * 2.75f;
  std::printf("[2016] leaf width in physical px=%.4f (measured 23)\n", physicalWidth);
  EXPECT_GE(physicalWidth, 23.0f - 0.01f);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

## 2.4 Measure functions, baseline and grid

### #2142 grid and grid-lanes items placed in document order, not `order` (PR, stacked on #2136)

Diagnosis (from the PR body). Grid auto-placement and grid-lanes placement walk
the children in document order. CSS places them in order-modified document order
(css-grid-1 section 8.5). Flex honours `order`; grid does not.

Result: children a, b, c with `order` set so that b comes first. Yoga places a at 0,
b at 50, c at 100; the expected positions are b 0, c 50, a 100. **Reproduces:
yes.** The PR conflicts with the base in the grid-lanes files (merge check), so it
must be ported. Relevance to nacar: high, because nacar plans grid.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2142_GridPlacementHonoursOrder) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef grid = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 3);
  for (size_t i = 0; i < 3; i++) {
    YGNodeStyleSetGridTemplateColumn(grid, i, YGGridTrackTypePoints, 50);
  }
  YGNodeRef a = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetOrder(a, 2);
  YGNodeRef b = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetOrder(b, 0);
  YGNodeRef c = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetOrder(c, 1);
  YGNodeInsertChild(grid, a, 0);
  YGNodeInsertChild(grid, b, 1);
  YGNodeInsertChild(grid, c, 2);
  layoutRoot(grid, 150, 50);
  std::printf("[2142] a.left=%.2f b.left=%.2f c.left=%.2f (order: b, c, a)\n", YGNodeLayoutGetLeft(a),
              YGNodeLayoutGetLeft(b), YGNodeLayoutGetLeft(c));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(b), 0);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(c), 50);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(a), 100);
  YGNodeFreeRecursive(grid);
  YGConfigFree(cfg);
}
```

### #2146 auto and fr grid columns sized from max-content, not min-content (PR, stacked on #2136)

Diagnosis (from the PR body). An auto or fr column is no narrower than its items'
automatic minimum size, which comes from their min-content size (css-grid-1 section
6.6). Yoga measures the item at max-content there, so a column of text is as wide as
the text on one line and never wraps.

Result: a column of text is 135 wide and 10 tall; Chrome wraps it to three lines
(height 30). **Reproduces: yes.** `git apply --check` passes; the PR is stacked on
#2136, which is not in the base. Its full-suite run is in section 4.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

YGSize measureWrapText2146(YGNodeConstRef, float w, YGMeasureMode wm, float, YGMeasureMode) {
  const float words[] = {40, 30, 30, 20};
  const float limit = wm == YGMeasureModeUndefined ? std::numeric_limits<float>::infinity() : w;
  int lines = 1;
  float current = words[0];
  float widest = 0;
  for (int i = 1; i < 4; i++) {
    if (current + 5 + words[i] <= limit) {
      current += 5 + words[i];
    } else {
      widest = std::max(widest, current);
      current = words[i];
      lines++;
    }
  }
  return YGSize{std::max(widest, current), static_cast<float>(lines) * 10.0f};
}

TEST(TriageRepro, I2146_AutoGridColumnWrapsText) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef grid = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetWidth(grid, 100);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 1);
  YGNodeStyleSetGridTemplateColumn(grid, 0, YGGridTrackTypeAuto, 0);
  YGNodeRef text = YGNodeNewWithConfig(cfg);
  YGNodeSetMeasureFunc(text, measureWrapText2146);
  YGNodeInsertChild(grid, text, 0);
  layoutRoot(grid, 100, YGUndefined);
  std::printf("[2146] text %.2f x %.2f (Chrome: wraps to three lines, 30 tall)\n", YGNodeLayoutGetWidth(text),
              YGNodeLayoutGetHeight(text));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(text), 30);
  YGNodeFreeRecursive(grid);
  YGConfigFree(cfg);
}
```

### #2027 is in section 2.3; #2084 and #2085 are in section 2.1

### #1973 grid track index validated (PR)

Diagnosis (from the PR body). The grid track setters pass the caller's index to
`Style::setGrid*At`, which writes a `GridTrackList` vector through `operator[]`
without a bounds check. This is undefined behaviour, not a wrong layout. The PR
applies to the base with a three-way merge (`build/patches/1973-3way.diff`). It is
not observable without a sanitizer, so the reproduction is "unclear". Section 4
records the cycle.

### #1649, #867, #2147, #2145, #2136, #1887, #1865 grid features (issues and PRs)

Feature work for grid (not reproduced, no bug). #1649 and #867 are issues with
high nacar relevance; the PRs (#2145, #2147, #2136, #1887, #1865) are stacked or
conflicting, and #1887 and #1865 could not be fetched (diff over 300 files, HTTP
406). Recommendation: needs a decision on which grid features nacar takes first.

### #1933 NaN from baseline alignment (PR)

The body says `calculateBaseline` can return NaN when the baseline child has not
been measured (fixing #1932). The conflict is in generated files and
`CalculateLayout.cpp` (merge check). The NaN was not reproduced here (not run).
**Reproduces: unclear.** Recommendation: needs a decision (port only the baseline
change, after a repro).

### #1358 baseline layout disagreement (issue)

The body links a test in the repository rather than giving a tree that can be run
here. **Reproduces: unclear** (not run). Recommendation: needs a decision.

### #1784 stale measure width after relayout (issue)

The report: a wrapping text panel resized slowly gets its measure function called
with a width one step behind (for example 120 for 140). The scratch test did not
reproduce it. **Reproduces: unclear.** Recommendation: needs a decision (ask for
the exact resize sequence).

### #455 measure function layout (issue)

The body is a log of measure calls (exact and at-most modes), not a tree.
**Reproduces: unclear** (not run). Recommendation: needs a decision.

### #2095 measure-function API and cache change (PR)

Conflicts in `YGNode.h`, `Cache.cpp` and `CalculateLayout.cpp`; API-level, not a
layout bug. Relevance medium (nacar sets measure functions). Recommendation: needs
a decision (take the API change only with a test).

## 2.5 C API, undefined behaviour, threading and build

No open item in this set was verified as a threading bug.

### #1971 child index validated in `YGNodeSwapChild` and `YGNodeInsertChild` (PR)

Diagnosis (from the PR body). `YGNodeSwapChild` forwards the index to
`Node::replaceChild`, which reads and writes `children_[index]` without a bounds
check. `YGNodeInsertChild` accepts an index greater than the child count and
builds an invalid child list. Both are undefined behaviour. The result is not a
wrong size, so it is not observable without a sanitizer. **Reproduces: unclear**
(not run with a sanitizer). Relevance to nacar: medium (nacar inserts children
at computed indices). `git apply --check` passes; section 4 records the cycle.

### #1973 grid track index validated (PR)

Recorded in section 2.4.

### #2224 margin getter returns 0 for an auto margin (issue)

Recorded in section 2.3 (reproduces: yes).

### #1825, #1630, #1158, #2003 C API reports

#1825 (C API, API, medium): needs a decision. #1630 (C API, wrong layout):
the report is not reproduced here; needs a decision. #1158 (C API, wrong layout,
low): needs a decision. #2003 (C API feature, low): needs a decision.

### #1053 C API API change (issue)

Not relevant to the core. **Reproduces: not applicable.**

### Build, packaging, docs, JavaScript, Java, Apple and other bindings

Classified as not relevant to the core (the 'N' rows in the table). They cover
packaging, CI, the Java, JavaScript and Swift bindings, the docs and the generated
enum and fixture surfaces. None was built, because the bindings are not part of
the C++ core and nacar does not use them. PRs that touch these only (for example
#2061, #2062, #2063, #2032, #2033, #1690) are marked "not run" in section 4.

## 2.6 Performance

### #2232 one allocation per flex line on every relayout (issue)

Diagnosis (from the issue body). `calculateFlexLine` (`yoga/algorithm/FlexLine.cpp`
lines 31 and 32) declares a `std::vector<yoga::Node*> itemsInFlow` and calls
`reserve(node->getChildCount())` for each flex line. A relayout that changes one
leaf allocates once per line of every container it lays out, even when nothing
else changed.

Result: a global `operator new` counter in the scratch test shows 6 allocations for
a relayout of a six-line container, where 0 are expected. **Reproduces: yes.**
Recommendation: write a fix (reuse a per-node buffer, or reserve once per layout).
Relevance to nacar: high, because every relayout of a wrapping container pays it.

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2232_RelayoutAllocatesPerFlexLine) {
  YGConfigRef cfg = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(cfg);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 300);
  YGNodeRef leaves[12];
  for (int i = 0; i < 12; i++) {
    leaves[i] = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(leaves[i], 40);
    YGNodeStyleSetHeight(leaves[i], 10);
    YGNodeInsertChild(root, leaves[i], i);
  }
  layoutRoot(root, 100, 300);
  YGNodeStyleSetHeight(leaves[0], 11);
  gAllocations = 0;
  gCountAllocations = true;
  layoutRoot(root, 100, 300);
  gCountAllocations = false;
  std::printf("[2232] allocations during relayout with one changed leaf = %zu\n", gAllocations);
  EXPECT_EQ(gAllocations, 0U);
  YGNodeFreeRecursive(root);
  YGConfigFree(cfg);
}
```

### #2007 minimum-content recursion (issue)

The issue says layout time doubles per nesting level because
`computeMinContentMainSize` recurses into each child once per axis. The code path
named in the issue was not read here. The timing run in the scratch test builds
chains of depth 10, 12, 14, 16 and 18: 262, 336, 473, 638 and 839 ms (the upper end
of each range is 272, 414, 509, 691 and 918 ms). The growth is about 1.16x per level,
not 2x. **Reproduces: unclear** (the claimed factor does not match the measurement).
Recommendation: needs a decision (count calls before changing the code).

```cpp
void layoutRoot(YGNodeRef root, float w, float h) {
  YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

std::size_t gAllocations = 0;

bool gCountAllocations = false;

void* operator new(std::size_t size) {
  if (gCountAllocations) {
    ++gAllocations;
  }
  void* p = std::malloc(size == 0 ? 1 : size);
  if (p == nullptr) {
    throw std::bad_alloc();
  }
  return p;
}

void operator delete(void* p) noexcept { std::free(p); }

void operator delete(void* p, std::size_t) noexcept { std::free(p); }

TEST(TriageRepro, I2007_MinContentDepthTiming) {
  YGConfigRef cfg = YGConfigNew();
  YGConfigSetErrata(cfg, YGErrataNone);
  for (int depth : {10, 12, 14, 16, 18}) {
    YGNodeRef root = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef node = root;
    for (int d = 0; d < depth; d++) {
      YGNodeRef container = YGNodeNewWithConfig(cfg);
      YGNodeStyleSetFlexShrink(container, 1);
      YGNodeInsertChild(node, container, 0);
      YGNodeRef sibling = YGNodeNewWithConfig(cfg);
      YGNodeStyleSetWidth(sibling, 5);
      YGNodeStyleSetHeight(sibling, 5);
      YGNodeInsertChild(node, sibling, 1);
      node = container;
    }
    YGNodeRef leaf = YGNodeNewWithConfig(cfg);
    YGNodeStyleSetWidth(leaf, 20);
    YGNodeStyleSetHeight(leaf, 20);
    YGNodeInsertChild(node, leaf, 0);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 200; i++) {
      YGNodeStyleSetHeight(leaf, 20 + static_cast<float>(i % 2));
      layoutRoot(root, 100, YGUndefined);
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start);
    std::printf("[2007] depth=%d 200 layouts: %.2f ms\n", depth, elapsed.count());
    YGNodeFreeRecursive(root);
  }
  YGConfigFree(cfg);
}
```

### #2089 `cloneChildrenIfNeeded` calls `cloneChildIfNeeded` out of line (issue)

The issue's timing case (1,000 children, 11 layouts) was not timed here.
**Reproduces: unclear.** Recommendation: needs a decision (time it first).

### #2043 unconstrained FitContent height measurements reused (PR)

Diagnosis (from the PR body). `computeFlexBasisForChild` measures a column child with
the container's height as a FitContent available height. In a scroll view that
height is the height of all the content, so it changes whenever a row is added, and
the cached measurement is not reused. The PR reuses a cached measurement
when its constraint did not apply (taken as max-content, or the measured size plus
margin stayed below the old available size) and the measured size still fits the
new one. Its performance effect was not timed. **Reproduces: unclear.**
`git apply --check` passes; section 4 records the full-suite cycle.

### #2160 draft fast path (PR)

Draft, not built. **Reproduces: not applicable** (no bug, a speedup). Recommendation:
needs a decision (benchmark it before taking it).

### #2076 FMA and floating point (issue)

The effect depends on the FMA build flag; it cannot be observed with the default
GCC debug build. **Reproduces: unclear.** Recommendation: needs a decision.

### #1338, #1455, #734, #425, #423, #422 other performance reports

Not reproduced in this pass (report-only or measured by the reporter). Listed in
the table with their classification.

## 2.7 Feature requests and block layout

### Block layout stack (#2117 to #2127, #2148, #2149, #2150, #1865, #1887)

These PRs add `display: block` and its layout. nacar sets only `display: flex` and
`display: none` (`src/layout/yoga-style.cc` on that nacar branch), so they are not
relevant to nacar now. Several are stacked; #2125, #2126, #2127, #2148, #2149, #2150,
#1865 and #1887 could not be fetched (diff over 300 files). #2117 to #2124 pass
`git apply --check` but were not run. Recommendation: not relevant to the core for
nacar today; revisit with the block display decision.

### #2078 `display: contents` in automatic minimum size (issue)

With the errata cleared (automatic minimum on), a child with `display: contents`
is not walked (40 instead of 80). **Reproduces: yes**, but only with the errata
cleared, which nacar does not do. Relevance: low.

### #2110, #1874, #1126 percentage and min/max features

Feature requests (not bugs) in percentages and min/max. Recommendation: needs a
decision.

### #1298 flex feature request, #1998 `flex-wrap: balance` (issue)

Feature requests. `flex-wrap: balance` has no enum value in this base (checked:
`grep` over `yoga/` finds only a comment about conformance). Recommendation: needs
a decision.

### #2012 max-content (PR, superseded by #2228)

Superseded by #2228 (section 2.3). Recommendation: close when #2228 lands.

## 3. nacar relevance: which Yoga features nacar uses

Read from `src/layout/yoga-style.cc` and `layout-tree.cc` on that nacar branch
(read only). The relevance column in section 1 follows these facts.

- Display: `YGDisplayFlex` and `YGDisplayNone` only. `YOGA_DISPLAYS` lists no other
  value, and the reverse mapping aborts on `YGDisplayContents`. Block, contents
  and grid displays are not used. Bugs that need `display: contents` or block
  therefore have low relevance (for example #2078, which needs the errata cleared).
- Position: relative and absolute, with `inset` (`YGNodeStyleSetPosition`,
  `...PositionPercent`, `...PositionAuto`). Absolute bugs such as #2067 are relevant.
- Flex: all four directions, three wrap modes, six justify values, the align set
  including `baseline` and the space values, grow, shrink and basis (points, percent
  and auto). Flex bugs (sections 2.2) are relevant.
- Size: width, height, min and max (points, percent and auto); aspect ratio;
  padding; border; gap (points or percent); overflow (visible, hidden, scroll);
  direction.
- Not used: no margin setters (`grep` finds no `margin` in the two files), no
  `YGConfigSetErrata` (nacar runs the default errata), no web defaults, no
  experimental features, no grid. Margin bugs (#2060, #2224, #2048, #2059) have low
  relevance for nacar, and the errata-specific auto-minimum bugs (#2078, #2079,
  #2080, #2082, #2088) do not affect the default configuration.
- Measure functions: `YGNodeSetMeasureFunc` for text. Measure and cache bugs
  (sections 2.1 and 2.4) are high relevance.
- Relayout: `YGNodeCalculateLayout` in `compute()`, `YGNodeMarkDirty`,
  `YGNodeHasNewLayout`, and a point scale changed by `YGConfigSetPointScaleFactor`
  on rescale. History dependence through the cache (section 2.1) is high relevance,
  and so is per-relayout allocation (#2232).
- Children are inserted with `YGNodeInsertChild(parent, child, placement.index)`
  (`layout-tree.cc:204`). Index validation (#1971) is medium relevance.
- Grid: nacar plans grid, so grid items matter even though display grid is not set
  today. Grid placement (#2142), min-content grid columns (#2146) and the grid track
  index bugs (#1973) are high relevance for that plan.

## 4. Open pull requests: apply and test

Every PR was checked with `git apply --check` against the base and, for the conflicting ones, with `git merge-tree --write-tree` against the fetched PR head. The scratch column is a real run: the PR applied to a clean copy of HEAD under `build/scratch/pr-2054`, was built with the same CMake target (no `-j`), the full suite ran with `ctest -j 2`, and the change was reverted. Patch-level results only; no PR was pushed or commented on.

| PR   | Title                                                                                      | git apply --check                 | 3-way merge vs HEAD | Scratch cycle (apply, build, full suite, revert)                                                                                                               |
| ---- | ------------------------------------------------------------------------------------------ | --------------------------------- | ------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 659  | Transfer current layout before calling baseline function                                   | conflict                          | conflict            | not run                                                                                                                                                        |
| 688  | Fix negative value rounding issue for nodes across an axis                                 | conflict                          | conflict            | not run                                                                                                                                                        |
| 702  | Fixed rounding issues with YGRoundValueToPixelGrid and negative floats                     | conflict                          | conflict            | not run                                                                                                                                                        |
| 744  | Fix test failure about zero_size_with_child                                                | conflict                          | conflict            | not run                                                                                                                                                        |
| 858  | minus total outer flex basis for available width or height, when compute flex basis for ch | conflict                          | conflict            | not run                                                                                                                                                        |
| 902  | [bugfix] rm duplication process dimension                                                  | conflict                          | conflict            | not run                                                                                                                                                        |
| 1014 | Fix margin auto with smaller parent lead to negative position                              | conflict                          | conflict            | not run                                                                                                                                                        |
| 1015 | Fix wrong min-width percentage calculation for child                                       | conflict                          | conflict            | not run                                                                                                                                                        |
| 1016 | Fix absolute position when padding on parent in place                                      | conflict                          | conflict            | not run                                                                                                                                                        |
| 1017 | Fix missing invalidation if owner has undefined dimensions                                 | conflict                          | conflict            | not run                                                                                                                                                        |
| 1161 | Stale flex basis value used with cached values                                             | conflict                          | conflict            | not run                                                                                                                                                        |
| 1194 | Add newer fixtures                                                                         | conflict                          | conflict            | not run                                                                                                                                                        |
| 1681 | update:yoga-caching-algorithm                                                              | conflict                          | conflict            | not run                                                                                                                                                        |
| 1690 | Add support for using Yoga from swift on non Darwin platforms.                             | conflict                          | clean               | not run                                                                                                                                                        |
| 1693 | Bump webpack from 5.89.0 to 5.94.0                                                         | conflict                          | conflict            | not run                                                                                                                                                        |
| 1694 | Bump micromatch from 4.0.5 to 4.0.8                                                        | conflict                          | conflict            | not run                                                                                                                                                        |
| 1699 | Bump express from 4.19.2 to 4.21.0                                                         | conflict                          | conflict            | not run                                                                                                                                                        |
| 1728 | Added document how to build Yoga for Java                                                  | applies                           | not checked         | not run                                                                                                                                                        |
| 1732 | Bump http-proxy-middleware from 2.0.6 to 2.0.7                                             | conflict                          | conflict            | not run                                                                                                                                                        |
| 1747 | Bump cross-spawn from 7.0.3 to 7.0.6                                                       | conflict                          | conflict            | not run                                                                                                                                                        |
| 1793 | allow for loading wasm without unsafe wasm execution                                       | conflict                          | conflict            | not run                                                                                                                                                        |
| 1814 | fix: remove non-ASCII comment to resolve C4819 encoding warning in VS2022 (zh-CN)          | applies                           | not checked         | not run                                                                                                                                                        |
| 1865 | CSS Grid                                                                                   | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 1874 | Add core Yoga support for `calc()`                                                         | conflict                          | conflict            | not run                                                                                                                                                        |
| 1878 | Make gentest headless by default                                                           | applies                           | not checked         | not run                                                                                                                                                        |
| 1887 | Split #1865 (CSS Grid)                                                                     | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 1911 | Back out "Add fixYogaFlexBasisFitContentInMainAxis flag to avoid unnecessary re-measuremen | conflict                          | conflict            | not run                                                                                                                                                        |
| 1933 | Fix baseline layout NaN asent value returned by calculateBaseline                          | conflict                          | conflict            | not run                                                                                                                                                        |
| 1935 | Add the BUILD_TESTS option to make building tests optional                                 | applies                           | not checked         | not run                                                                                                                                                        |
| 1938 | Pin Yoga fast-uri to 3.1.1                                                                 | conflict                          | conflict            | not run                                                                                                                                                        |
| 1964 | Fix fixFlexBasisFitContent causing layout collapse on re-layout                            | conflict                          | conflict            | not run                                                                                                                                                        |
| 1965 | fix: incorrect cache validation logic causing cache false hit                              | conflict                          | conflict            | not run                                                                                                                                                        |
| 1971 | validate child index in YGNodeSwapChild and YGNodeInsertChild                              | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1673] revert=0                                                                      |
| 1973 | validate grid track index in grid template and auto setters                                | conflict                          | clean               | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1676] revert=0                                                                      |
| 1974 | guard shrink-factor division against floating-point near-zero                              | conflict                          | conflict            | not run                                                                                                                                                        |
| 1980 | Remove gated Yoga flex-basis behavior (#1980)                                              | conflict                          | conflict            | not run                                                                                                                                                        |
| 1993 | Fix bug with cross-axis alignment when there is space between lines                        | conflict                          | conflict            | not run                                                                                                                                                        |
| 2003 | Add clip-path support to Yoga styles                                                       | conflict                          | conflict            | not run                                                                                                                                                        |
| 2012 | Add `max-content` support for `width`, `height`, and `flex-basis`                          | conflict                          | conflict            | not run                                                                                                                                                        |
| 2016 | Never round a node with a measure function below its measured width                        | conflict                          | conflict            | not run                                                                                                                                                        |
| 2020 | Do not retain a flex basis measured during a previous layout                               | conflict                          | conflict            | not run                                                                                                                                                        |
| 2032 | Restore the stack pointer when a JS measure function throws                                | applies                           | not checked         | not run                                                                                                                                                        |
| 2033 | Rethrow dirtied function exceptions after the Wasm call returns                            | applies                           | not checked         | not run                                                                                                                                                        |
| 2043 | Reuse unconstrained FitContent height measurements                                         | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1687] revert=0                                                                      |
| 2054 | fix: keep the rounded size of text nodes in cached subtrees                                | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1675] revert=0 (manual run; with PixelGrid.cpp reverted, 3 of its 4 new tests fail) |
| 2059 | Honor auto cross-axis margins in wrapping containers and baseline rows                     | conflict                          | conflict            | not run                                                                                                                                                        |
| 2060 | Preserve main-axis margins when stretching items with an aspect ratio                      | conflict                          | conflict            | not run                                                                                                                                                        |
| 2061 | Expose gap properties through YogaProps with compatible JVM defaults                       | conflict                          | clean               | not run                                                                                                                                                        |
| 2062 | Add dirtied callbacks to the Java binding                                                  | applies                           | not checked         | not run                                                                                                                                                        |
| 2063 | Preserve Yoga JNI dependency ownership (#2063)                                             | applies                           | not checked         | not run                                                                                                                                                        |
| 2068 | Round a node's position from the same absolute edges as its size                           | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1676] revert=0 (manual run, same cycle)                                             |
| 2072 | Key cached layouts on the owner size flex items resolve against                            | conflict                          | conflict            | not run                                                                                                                                                        |
| 2074 | fix(layout): preserve rounded root layouts on cache hits                                   | conflict                          | clean               | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1674] revert=0                                                                      |
| 2095 | Add YGNodeSetMeasureFuncFollowsMeasureModes                                                | conflict                          | conflict            | not run                                                                                                                                                        |
| 2096 | CMake: move enable_testing() to top-level                                                  | applies                           | not checked         | not run                                                                                                                                                        |
| 2110 | Add a length that sums points and a percentage (`calc(100% - 20px)`)                       | applies                           | not checked         | not run                                                                                                                                                        |
| 2117 | Add `display: block`: children stacked in a block formatting context                       | applies                           | not checked         | not run                                                                                                                                                        |
| 2118 | Resolve auto inline margins and `aspect-ratio` on block children                           | applies                           | not checked         | not run                                                                                                                                                        |
| 2119 | Collapse adjoining margins between block-level siblings                                    | applies                           | not checked         | not run                                                                                                                                                        |
| 2120 | Collapse margins through a block's edges; add `display: flow-root`                         | applies                           | not checked         | not run                                                                                                                                                        |
| 2121 | Keep an absolute child of a block container at its static position                         | applies                           | not checked         | not run                                                                                                                                                        |
| 2122 | Align the content of a block container with `align-content`                                | applies                           | not checked         | not run                                                                                                                                                        |
| 2123 | Measure a block container's min-content along the block axis                               | applies                           | not checked         | not run                                                                                                                                                        |
| 2124 | Add `float` and `clear` as styles                                                          | applies                           | clean               | not run                                                                                                                                                        |
| 2125 | Place floats in a block container                                                          | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 2126 | Honor `clear` in a block container                                                         | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 2127 | Hand a nested block's floats up to their formatting context                                | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 2136 | [Proposal] Align grid lanes items in the stacking axis                                     | applies                           | not checked         | not run                                                                                                                                                        |
| 2142 | Place grid and grid lanes items in `order`                                                 | conflict                          | conflict            | not run                                                                                                                                                        |
| 2145 | Add calc() sizes to grid tracks                                                            | applies                           | not checked         | not run                                                                                                                                                        |
| 2146 | Size grid tracks from their items' min-content widths                                      | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1707] revert=0                                                                      |
| 2147 | Add min-content grid tracks                                                                | applies                           | not checked         | not run                                                                                                                                                        |
| 2148 | Proposal: pass a formatting context's floats down into nested blocks                       | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 2149 | Resolve a block's percentage heights against a definite height only                        | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 2150 | Leave gaps out of a block container's automatic minimum size                               | not fetched (diff over 300 files) | not checked         | not run                                                                                                                                                        |
| 2160 | Add a fast path to YGNodeCalculateLayout                                                   | applies                           | not checked         | not run                                                                                                                                                        |
| 2188 | Resolve percentage flex bases against the container's current size                         | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1682] revert=0                                                                      |
| 2200 | Allow flex overflow checks to tolerate float rounding                                      | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1677] revert=0                                                                      |
| 2222 | Fix intrinsic widths of single-line columns with aspect-ratio items                        | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1740] revert=0                                                                      |
| 2228 | Honor `max-content` in width, height and flex-basis                                        | applies                           | not checked         | apply=OK build=0 ctest=0 summary=[100% tests passed, 0 tests failed out of 1753] revert=0                                                                      |
| 2231 | Consolidate vendored Yoga tests in the Yoga suite (#2231)                                  | applies                           | not checked         | not run                                                                                                                                                        |

## 5. Top 25 to fix first

Order: correctness and NaN first, then crashes, then performance, then features,
weighted by nacar relevance inside each class. "Reproduces" is from section 2.
Where a PR is the fix, the action says whether it applies and whether the full
suite passes with it (section 4).

| Rank | Item                                                                | Class        | nacar relevance             | Action                                                                              |
| ---- | ------------------------------------------------------------------- | ------------ | --------------------------- | ----------------------------------------------------------------------------------- |
| 1    | #2098 aspect ratio whose derived height overflows float (NaN class) | NaN          | medium                      | write a fix                                                                         |
| 2    | #2067 pinned-bottom child one pixel short                           | wrong layout | high                        | apply #2068 (applies; suite passes, +5)                                             |
| 3    | #2188 percentage flex basis after a size change                     | wrong layout | high                        | apply the PR (applies; suite passes, +11)                                           |
| 4    | #2019 stale flex basis after relayout                               | wrong layout | high                        | port #2020 (conflicts with base)                                                    |
| 5    | #2085 measure cache compares sizes on the pixel grid                | wrong layout | high                        | write a fix                                                                         |
| 6    | #2084 text keeps a narrow-width height after a wider relayout       | wrong layout | high                        | write a fix                                                                         |
| 7    | #2070 flex shrink weights use the border-box basis                  | wrong layout | high                        | write a fix                                                                         |
| 8    | #2230 wrapping row breaks its line with a zero basis                | wrong layout | high                        | write a fix                                                                         |
| 9    | #2072 container cache not keyed on owner size                       | wrong layout | high                        | port #2072 (conflicts with base)                                                    |
| 10   | #2027 space-around with a measure function                          | wrong layout | high                        | write a fix                                                                         |
| 11   | #2054 cached-subtree rounding (PR; issue #2053 did not reproduce)   | wrong layout | high                        | apply the PR (applies; suite passes, +4; 3 of 4 new tests fail without it)          |
| 12   | #2146 grid auto column sized from max-content (PR)                  | wrong layout | high (grid plan)            | apply the PR (applies; suite passes, +36; stacked on #2136)                         |
| 13   | #2142 grid items placed in document order, not `order` (PR)         | wrong layout | high (grid plan)            | port #2142 (conflicts with base)                                                    |
| 14   | #2215 half-pixel percentage edges round differently from Chrome     | wrong layout | high                        | needs a decision (tie rounding)                                                     |
| 15   | #1033 flex-grow below one ignores flex-shrink                       | wrong layout | high                        | needs a decision (CSS 75 or errata 50)                                              |
| 16   | #2222 column width from an aspect-ratio item (PR)                   | wrong layout | medium                      | apply the PR (applies; suite passes, +69)                                           |
| 17   | #2228 `max-content` honoured (PR; supersedes #2012)                 | wrong layout | medium                      | apply the PR (applies; suite passes, +82)                                           |
| 18   | #2200 flex overflow check tolerates float rounding (PR)             | wrong layout | medium                      | apply the PR (applies; suite passes, +6)                                            |
| 19   | #677 aspect ratio ignores max-width                                 | wrong layout | medium                      | write a fix                                                                         |
| 20   | #1827 percentage width in an auto-width centred parent              | wrong layout | medium                      | write a fix                                                                         |
| 21   | #1523 flex shorthand under web defaults gives a NaN basis           | NaN          | low (web defaults not used) | write a fix                                                                         |
| 22   | #1971 child index validated in swap and insert (PR)                 | crash or UB  | medium                      | apply the PR (applies; suite passes, +2; UB not observable without a sanitizer)     |
| 23   | #1973 grid track index validated (PR)                               | crash or UB  | medium                      | apply the PR (3-way clean; suite passes, +5; UB not observable without a sanitizer) |
| 24   | #2232 one allocation per flex line on every relayout                | performance  | high                        | write a fix (6 allocations measured, 0 expected)                                    |
| 25   | #2043 unconstrained FitContent measurements reused (PR)             | performance  | high                        | apply the PR (applies; suite passes, +16; speedup not timed)                        |

Placement notes. #1523 is a NaN, so by the rule it sits in the correctness class;
it is placed at 21 because nacar does not use web defaults. #1769 (percentage
minimum height inside a padded parent) and #1409 (automatic minimum under the default
errata) are real results but depend on an erratum decision, so they are not in the
top 25. #2007 and #2089 (performance) are unclear and were not timed. #2074 passes
the suite but its own case did not reproduce, so it is a decision, not a fix.

## 6. Counts

Totals: 193 items (112 issues, 81 pull requests); 139 C++ core, 54 not core.

| Area                 | Items | Core |
| -------------------- | ----- | ---- |
| flex sizing          | 33    | 33   |
| build or packaging   | 23    | 1    |
| cache and relayout   | 17    | 17   |
| min and max          | 15    | 15   |
| pixel rounding       | 12    | 12   |
| percentages          | 12    | 11   |
| block layout         | 12    | 12   |
| JS bindings          | 10    | 0    |
| grid                 | 10    | 10   |
| Java/Android         | 8     | 0    |
| C API                | 7     | 6    |
| absolute positioning | 6     | 6    |
| measure functions    | 6     | 6    |
| question             | 5     | 0    |
| aspect ratio         | 5     | 5    |
| docs                 | 4     | 0    |
| Apple/Swift          | 3     | 0    |
| baseline             | 2     | 2    |
| gap                  | 2     | 2    |
| display contents     | 1     | 1    |

| Kind            | Items | Core |
| --------------- | ----- | ---- |
| wrong layout    | 90    | 89   |
| n/a             | 33    | 0    |
| feature         | 24    | 23   |
| API             | 21    | 8    |
| performance     | 13    | 13   |
| crash or UB     | 8     | 2    |
| NaN or infinity | 4     | 4    |

Core items by reproduction result: unclear 46, not applicable 42, yes 32, no 19.
Recommendations (all items): needs a decision 92, not relevant to the core 51, already fixed upstream 16, apply the PR 14, write a fix 11, port the PR 9.

## 7. What was not verified

- Open PRs that were not built or run: JavaScript, Java, Swift and gentest-only
  PRs (#2061, #2062, #2063, #2032, #2033, #1690, #1980, #1911, #1964 and others),
  because those bindings and the generator are not built here.
- Stacked PRs whose diff could not be fetched (over 300 files, HTTP 406): #2125,
  #2126, #2127, #2148, #2149, #2150, #1865, #1887.
- PRs that conflict with the base (three-way merge fails): the list in section 4 is
  exact; these were not ported, so their tests were not run.
- Reproductions that depend on an environment not available here: #2076 (needs a
  FMA build), #1971 and #1973 (undefined behaviour, needs a sanitizer), #2089 and
  #2043 (performance not timed), #2007 (timing ratio about 1.16x, not 2x).
- Reports with no runnable tree: playground, HTML, Kotlin, YogaKit and image-only
  reports (#1704, #1849, #1685, #1661, #1528, #1358, #1158, #1058, #1630), the
  Expo snack (#1792; the row and column variants were rebuilt from the description),
  and reports that only describe a symptom (#455, #1784, #1683).
- NaN-inflated differential counts from those earlier scratch runs were not
  re-run; the counts in those logs are upper bounds because `sameLayout` compares
  NaN with `==`.
- The stacked block-layout PRs #2117 to #2124 passed the apply check but were not
  built; #2125 to #2127 and #2148 to #2150 were not fetched (see above).
- Items marked "unclear" in section 1 were not reproduced and not refuted.
