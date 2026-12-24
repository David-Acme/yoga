/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Expect.h"
#include "nacar/oracle/src/Model.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Repro.h"
#include "nacar/oracle/src/Scenario.h"
#include "nacar/oracle/src/Shrink.h"

namespace {

using nacar::oracle::FailureKind;
using nacar::oracle::Scenario;

constexpr std::uint64_t FNV_OFFSET_BASIS = 1469598103934665603ULL;
constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;

using Baseline = std::map<std::string, std::string>;

std::uint64_t envNumber(const char* name, std::uint64_t fallback) {
  const char* text = std::getenv(name);
  if (text == nullptr || *text == '\0') {
    return fallback;
  }
  return std::stoull(text);
}

/** The totals `nacar_oracle_run` prints for the same seeds, counted the same
 * way: a seed is a mismatch seed when it has mismatching steps. */
struct Totals {
  std::uint64_t mismatchSteps = 0;
  std::uint64_t mismatchSeeds = 0;
  std::uint64_t nonFiniteSteps = 0;
  std::uint64_t nonFiniteSeeds = 0;
  std::uint64_t dirtySteps = 0;
  std::uint64_t roundingSteps = 0;
  std::uint64_t overflowSteps = 0;
  std::uint64_t overflowSeeds = 0;
  std::uint64_t silentSteps = 0;
  std::uint64_t assertSeeds = 0;
  std::uint64_t firstMismatchSeed = 0;
  std::uint64_t firstNonFiniteSeed = 0;
  std::uint64_t fingerprint = FNV_OFFSET_BASIS;
};

/** One of the generators of the flex, grid and grid lanes passes. */
using Generator = Scenario (*)(std::uint64_t seed, std::size_t steps);

Scenario flexScenario(std::uint64_t seed, std::size_t steps) {
  return nacar::oracle::generate(seed, false, steps);
}

Scenario gridScenario(std::uint64_t seed, std::size_t steps) {
  return nacar::oracle::generate(seed, true, steps);
}

Totals sweep(Generator generator, std::uint64_t seeds, std::uint64_t steps) {
  Totals totals;
  for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
    const auto report = nacar::oracle::runScenario(generator(seed, steps));
    totals.fingerprint = (totals.fingerprint ^ report.fingerprint) * FNV_PRIME;
    if (report.asserted) {
      totals.assertSeeds += 1;
    }
    totals.mismatchSteps += report.mismatchSteps();
    totals.nonFiniteSteps += report.nonFiniteSteps();
    totals.dirtySteps += report.dirtySteps;
    totals.roundingSteps += report.roundingSteps;
    totals.overflowSteps += report.overflowSteps;
    totals.overflowSeeds += report.overflowSteps != 0 ? 1 : 0;
    totals.silentSteps += report.silentSteps;
    if (report.mismatchSteps() != 0) {
      if (totals.mismatchSeeds == 0) {
        totals.firstMismatchSeed = seed;
      }
      totals.mismatchSeeds += 1;
    }
    if (report.nonFiniteSteps() != 0) {
      if (totals.nonFiniteSeeds == 0) {
        totals.firstNonFiniteSeed = seed;
      }
      totals.nonFiniteSeeds += 1;
    }
  }
  return totals;
}

/** The first failure of `kind` in one seed, with its minimized reproduction. */
std::string reproductionOf(
    Generator generator,
    std::uint64_t seed,
    std::uint64_t steps,
    FailureKind kind,
    const char* name) {
  const auto scenario = generator(seed, steps);
  const auto key =
      nacar::oracle::firstKey(nacar::oracle::runScenario(scenario), kind);
  return "seed " + std::to_string(seed) + " first " + key + "\n" +
      nacar::oracle::reproduce(
             nacar::oracle::shrink(scenario, kind, key), name);
}

Baseline readBaseline(const char* path) {
  Baseline values;
  std::ifstream file{path};
  if (!file) {
    ADD_FAILURE() << "cannot read the baseline " << path;
    return values;
  }
  std::string line;
  while (std::getline(file, line)) {
    if (line.empty() || line.front() == '#') {
      continue;
    }
    const auto equals = line.find('=');
    if (equals == std::string::npos) {
      ADD_FAILURE() << "malformed baseline line in " << path << ": " << line;
      continue;
    }
    values[line.substr(0, equals)] = line.substr(equals + 1);
  }
  return values;
}

std::string baselineText(const Baseline& baseline, const std::string& key) {
  const auto found = baseline.find(key);
  if (found == baseline.end()) {
    ADD_FAILURE() << "the baseline has no " << key;
    return "";
  }
  return found->second;
}

std::uint64_t baselineNumber(const Baseline& baseline, const std::string& key) {
  const auto text = baselineText(baseline, key);
  return text.empty() ? 0 : std::stoull(text);
}

std::string hexOf(std::uint64_t value) {
  std::ostringstream text;
  text << std::hex << std::setw(16) << std::setfill('0') << value;
  return text.str();
}

/** Returns whether `actual` equals the baseline. Any difference fails, higher
 * or lower, so every improvement is a reviewed change to the baseline. */
template <typename T>
bool expectBaseline(
    const char* path,
    const char* name,
    const T& actual,
    const T& expected) {
  EXPECT_EQ(actual, expected)
      << name << " changed from " << expected << " to " << actual
      << ". A fix must lower the baseline in the same commit (update " << path
      << "); a higher count is a regression.";
  return actual == expected;
}

/** Runs one pass and compares its counts and fingerprint with the baseline at
 * `path`. The seed count and the steps come from the baseline, so the counts
 * only mean something at the recorded values. */
void expectBaselinePass(Generator generator, const char* path) {
  const auto baseline = readBaseline(path);
  const auto steps = baselineNumber(baseline, "steps");
  const auto totals =
      sweep(generator, baselineNumber(baseline, "seeds"), steps);
  bool drifted = false;
  drifted |= !expectBaseline<std::uint64_t>(
      path,
      "mismatch_steps",
      totals.mismatchSteps,
      baselineNumber(baseline, "mismatch_steps"));
  drifted |= !expectBaseline<std::uint64_t>(
      path,
      "mismatch_seeds",
      totals.mismatchSeeds,
      baselineNumber(baseline, "mismatch_seeds"));
  drifted |= !expectBaseline<std::uint64_t>(
      path,
      "nonfinite_steps",
      totals.nonFiniteSteps,
      baselineNumber(baseline, "nonfinite_steps"));
  drifted |= !expectBaseline<std::uint64_t>(
      path,
      "nonfinite_seeds",
      totals.nonFiniteSeeds,
      baselineNumber(baseline, "nonfinite_seeds"));
  drifted |= !expectBaseline<std::string>(
      path,
      "fingerprint",
      hexOf(totals.fingerprint),
      baselineText(baseline, "fingerprint"));
  EXPECT_EQ(totals.assertSeeds, 0U) << "seeds that threw";
  EXPECT_EQ(totals.dirtySteps, 0U) << "layout steps left a dirty node";
  EXPECT_EQ(totals.roundingSteps, 0U)
      << "layouts with a value a full rounding pass changes, or with a changed "
         "box that hasNewLayout does not lead to";
  expectBaseline<std::uint64_t>(
      path,
      "overflow_steps",
      totals.overflowSteps,
      baselineNumber(baseline, "overflow_steps"));
  expectBaseline<std::uint64_t>(
      path,
      "overflow_seeds",
      totals.overflowSeeds,
      baselineNumber(baseline, "overflow_seeds"));
  EXPECT_EQ(totals.silentSteps, 0U)
      << "layouts with a container that does not report the overflow of an item";
  if (drifted && totals.mismatchSeeds != 0) {
    ADD_FAILURE() << reproductionOf(
        generator,
        totals.firstMismatchSeed,
        steps,
        FailureKind::Mismatch,
        "FirstMismatch");
  }
  if (drifted && totals.nonFiniteSeeds != 0) {
    ADD_FAILURE() << reproductionOf(
        generator,
        totals.firstNonFiniteSeed,
        steps,
        FailureKind::NonFinite,
        "FirstNonFinite");
  }
}

/** Per-class counts of the extended pass, as `nacar_oracle_run --pass extended`
 * prints them: a seed counts for a class when it has a finding of that class.
 */
struct ExtendedTotals {
  std::array<std::uint64_t, nacar::oracle::FAILURE_KIND_COUNT> steps{};
  std::array<std::uint64_t, nacar::oracle::FAILURE_KIND_COUNT> seeds{};
  std::array<std::uint64_t, nacar::oracle::FAILURE_KIND_COUNT> firstSeed{};
  std::uint64_t assertSeeds = 0;
  std::uint64_t roundingSteps = 0;
  std::uint64_t overflowSteps = 0;
  std::uint64_t overflowSeeds = 0;
  std::uint64_t silentSteps = 0;
};

ExtendedTotals
sweepExtended(std::uint64_t seeds, std::uint64_t steps, bool historyErrata) {
  ExtendedTotals totals;
  for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
    const auto report = nacar::oracle::runScenario(
        nacar::oracle::generateExtended(seed, steps, historyErrata));
    if (report.asserted) {
      totals.assertSeeds += 1;
    }
    totals.roundingSteps += report.roundingSteps;
    totals.overflowSteps += report.overflowSteps;
    totals.overflowSeeds += report.overflowSteps != 0 ? 1 : 0;
    totals.silentSteps += report.silentSteps;
    for (std::size_t index = 0; index < nacar::oracle::FAILURE_KIND_COUNT;
         ++index) {
      const auto count = report.findingSteps(static_cast<FailureKind>(index));
      if (count == 0) {
        continue;
      }
      if (totals.seeds[index] == 0) {
        totals.firstSeed[index] = seed;
      }
      totals.steps[index] += count;
      totals.seeds[index] += 1;
    }
  }
  return totals;
}

/** The first finding of `kind` in one extended seed, minimized. */
std::string extendedReproductionOf(
    std::uint64_t seed,
    std::uint64_t steps,
    FailureKind kind,
    const std::string& name,
    bool historyErrata) {
  const auto scenario =
      nacar::oracle::generateExtended(seed, steps, historyErrata);
  const auto key =
      nacar::oracle::firstKey(nacar::oracle::runScenario(scenario), kind);
  return "seed " + std::to_string(seed) + " first " + key + "\n" +
      nacar::oracle::reproduce(
             nacar::oracle::shrink(scenario, kind, key), name);
}

/** Returns whether `actual` stayed at or below the baseline. Only a rise
 * fails; a fall passes, and the baseline is lowered in the fixing commit. */
template <typename T>
bool expectNoRise(
    const char* path,
    const std::string& name,
    T actual,
    T allowed) {
  EXPECT_LE(actual, allowed)
      << name << " rose from " << allowed << " to " << actual
      << ". A higher count is a regression (baseline: " << path << ").";
  return actual <= allowed;
}

/** Gates the extended pass: each class's steps and seeds may only fall. The
 * fingerprint is recorded for reference but not gated, since any fix changes
 * it. */
void expectExtendedBaselinePass(const char* path) {
  const auto baseline = readBaseline(path);
  const auto steps = baselineNumber(baseline, "steps");
  const auto totals =
      sweepExtended(baselineNumber(baseline, "seeds"), steps, false);
  EXPECT_EQ(totals.assertSeeds, 0U) << "extended seeds that threw";
  EXPECT_EQ(totals.roundingSteps, 0U)
      << "layouts with a value a full rounding pass changes, or with a changed "
         "box that hasNewLayout does not lead to";
  expectNoRise<std::uint64_t>(
      path,
      "overflow_steps",
      totals.overflowSteps,
      baselineNumber(baseline, "overflow_steps"));
  expectNoRise<std::uint64_t>(
      path,
      "overflow_seeds",
      totals.overflowSeeds,
      baselineNumber(baseline, "overflow_seeds"));
  EXPECT_EQ(totals.silentSteps, 0U)
      << "extended layouts with a container that does not report the overflow "
         "of an item";
  for (std::size_t index = 0; index < nacar::oracle::FAILURE_KIND_COUNT;
       ++index) {
    const auto kind = static_cast<FailureKind>(index);
    const std::string name = nacar::oracle::failureKindName(kind);
    bool rose = !expectNoRise<std::uint64_t>(
        path,
        name + "_steps",
        totals.steps[index],
        baselineNumber(baseline, name + "_steps"));
    rose |= !expectNoRise<std::uint64_t>(
        path,
        name + "_seeds",
        totals.seeds[index],
        baselineNumber(baseline, name + "_seeds"));
    if (rose && totals.seeds[index] != 0) {
      ADD_FAILURE() << extendedReproductionOf(
          totals.firstSeed[index],
          steps,
          kind,
          "FirstExtended" + std::to_string(index),
          false);
    }
  }
}

/** Gates the run of the same seeds that also draws the errata that keep results
 * that depend on the history. A live tree may differ from a fresh one under
 * them, so mismatches and the grid rule are printed, not compared. Every other
 * class must be empty. A crash ends the test; the runner's --history-errata
 * isolates each seed. */
void expectExtendedHistoryPass(const char* path) {
  const auto baseline = readBaseline(path);
  const auto steps = baselineNumber(baseline, "steps");
  const auto totals =
      sweepExtended(baselineNumber(baseline, "seeds"), steps, true);
  EXPECT_EQ(totals.assertSeeds, 0U) << "extended seeds that threw";
  EXPECT_EQ(totals.roundingSteps, 0U)
      << "layouts with a value a full rounding pass changes, or with a changed "
         "box that hasNewLayout does not lead to";
  EXPECT_EQ(totals.silentSteps, 0U)
      << "extended layouts with a container that does not report the overflow "
         "of an item";
  std::cout << "expected overflow_steps " << totals.overflowSteps << " seeds "
            << totals.overflowSeeds << "\n";
  for (std::size_t index = 0; index < nacar::oracle::FAILURE_KIND_COUNT;
       ++index) {
    const auto kind = static_cast<FailureKind>(index);
    const std::string name = nacar::oracle::failureKindName(kind);
    if (kind == FailureKind::Mismatch || kind == FailureKind::Grid ||
        kind == FailureKind::CloneMismatch || kind == FailureKind::CloneGrid) {
      std::cout << "expected " << name << "_steps " << totals.steps[index]
                << " seeds " << totals.seeds[index] << "\n";
      continue;
    }
    EXPECT_EQ(totals.steps[index], 0U) << name;
    if (totals.seeds[index] != 0) {
      ADD_FAILURE() << extendedReproductionOf(
          totals.firstSeed[index],
          steps,
          kind,
          "FirstHistory" + std::to_string(index),
          true);
    }
  }
}

/** Every erratum that some config of the first extended seeds draws, planned as
 * the runs plan them. */
std::uint32_t errataDrawnBy(
    const std::function<Scenario(std::uint64_t)>& scenarioOf) {
  std::uint32_t drawn = 0;
  for (std::uint64_t seed = 1; seed <= 100; ++seed) {
    const auto scenario = scenarioOf(seed);
    nacar::oracle::ExtPlanner planner{scenario};
    std::vector<nacar::oracle::Edit> edits;
    planner.planRoot(edits);
    for (const auto& step : scenario.steps) {
      planner.planStep(step, edits);
    }
    for (const auto& edit : edits) {
      if (edit.kind == nacar::oracle::EditKind::ConfigNew ||
          edit.kind == nacar::oracle::EditKind::ConfigErrata) {
        drawn |= edit.errata;
      }
    }
  }
  return drawn;
}

/** The flags that YGErrata names, so a flag added to the enum is one of them.
 */
std::uint32_t namedErrata() {
  std::uint32_t named = 0;
  for (std::uint32_t bit = 0; bit < 31; ++bit) {
    const std::uint32_t flag = 1U << bit;
    if (std::string{YGErrataToString(static_cast<YGErrata>(flag))} !=
        "unknown") {
      named |= flag;
    }
  }
  return named;
}

/** The errata that keep, on purpose, a layout that depends on earlier ones.
 * None in a Yoga without them. */
template <typename Errata>
constexpr std::uint32_t keptHistory() {
  if constexpr (requires { Errata::YGErrataFlexBasisKeptBetweenPasses; }) {
    return Errata::YGErrataPixelGridRoundingFeedsLayout |
        Errata::YGErrataCacheReusesNearbySizes |
        Errata::YGErrataFlexBasisKeptBetweenPasses;
  } else {
    return 0;
  }
}
constexpr std::uint32_t KEPT_HISTORY = keptHistory<YGErrata>();

} // namespace

TEST(HistoryOracle, ExtendedRunDrawsEveryErratumButTheHistoryOnes) {
  EXPECT_EQ(
      errataDrawnBy([](std::uint64_t seed) {
        return nacar::oracle::generateExtended(
            seed, nacar::oracle::DEFAULT_STEPS);
      }),
      namedErrata() & ~KEPT_HISTORY);
}

TEST(HistoryOracle, HistoryRunDrawsEveryErratum) {
  EXPECT_EQ(
      errataDrawnBy([](std::uint64_t seed) {
        return nacar::oracle::generateExtended(
            seed, nacar::oracle::DEFAULT_STEPS, true);
      }),
      namedErrata());
}

TEST(HistoryOracle, DefaultsMatchYoga) {
  auto* node = YGNodeNew();
  for (std::size_t index = 0; index < nacar::oracle::PROP_COUNT; ++index) {
    const auto prop = static_cast<nacar::oracle::Prop>(index);
    if (!nacar::oracle::isEnabled(prop, false) ||
        !nacar::oracle::hasReadback(prop)) {
      continue;
    }
    for (std::size_t sub = 0; sub < nacar::oracle::subCount(prop); ++sub) {
      EXPECT_EQ(
          nacar::oracle::readProperty(node, prop, sub),
          nacar::oracle::defaultValue(prop))
          << nacar::oracle::propName(prop) << " sub " << sub;
    }
  }
  YGNodeFree(node);
}

TEST(HistoryOracle, ModelAgreesWithYogaGetters) {
  const auto seeds = envNumber("NACAR_ORACLE_CHECK_SEEDS", 200);
  for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
    const auto report = nacar::oracle::runScenario(
        nacar::oracle::generate(seed, false, nacar::oracle::DEFAULT_STEPS),
        {.checkModel = true});
    ASSERT_TRUE(report.modelMismatch.empty())
        << "seed " << seed << ": " << report.modelMismatch;
  }
}

TEST(HistoryOracle, SameSeedSameResult) {
  const auto seeds = envNumber("NACAR_ORACLE_DETERMINISM_SEEDS", 300);
  for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
    const auto scenario =
        nacar::oracle::generate(seed, false, nacar::oracle::DEFAULT_STEPS);
    EXPECT_EQ(
        scenario,
        nacar::oracle::generate(seed, false, nacar::oracle::DEFAULT_STEPS));
    EXPECT_EQ(
        nacar::oracle::runScenario(scenario).fingerprint,
        nacar::oracle::runScenario(scenario).fingerprint)
        << "seed " << seed;
  }
}

/** The CI gate for the flex pass: an exact ratchet on flex-baseline.txt. */
TEST(HistoryOracle, FlexPass) {
  expectBaselinePass(flexScenario, NACAR_ORACLE_FLEX_BASELINE);
}

/** The CI gate for the grid pass: an exact ratchet on grid-baseline.txt. */
TEST(HistoryOracle, GridPass) {
  if (!nacar::oracle::HAS_GRID) {
    GTEST_SKIP() << "this Yoga has no grid API";
  }
  expectBaselinePass(gridScenario, NACAR_ORACLE_GRID_BASELINE);
}

/** The grid lanes share of the grid pass: an exact ratchet on
 * grid-lanes-baseline.txt. */
TEST(HistoryOracle, GridLanesPass) {
  if (!nacar::oracle::HAS_GRID_LANES) {
    GTEST_SKIP() << "this Yoga has no grid lanes";
  }
  expectBaselinePass(
      nacar::oracle::generateLanes, NACAR_ORACLE_GRID_LANES_BASELINE);
}

/** The CI gate for the extended pass: a ratchet on extended-baseline.txt that
 * fails only when a class's counts rise. */
TEST(HistoryOracle, ExtendedPass) {
  if (!nacar::oracle::HAS_EXTENDED) {
    GTEST_SKIP() << "this Yoga lacks YGNodeClone, YGNodeSetNodeType or "
                    "YGConfigSetErrata";
  }
  expectExtendedBaselinePass(NACAR_ORACLE_EXTENDED_BASELINE);
}

/** The second run of the extended seeds, with every erratum drawn. */
TEST(HistoryOracle, ExtendedHistoryErrataPass) {
  if (!nacar::oracle::HAS_EXTENDED) {
    GTEST_SKIP() << "this Yoga lacks YGNodeClone, YGNodeSetNodeType or "
                    "YGConfigSetErrata";
  }
  expectExtendedHistoryPass(NACAR_ORACLE_EXTENDED_BASELINE);
}

YGSize measureLeafOf14By22(
    YGNodeConstRef,
    float,
    YGMeasureMode,
    float,
    YGMeasureMode) {
  return YGSize{.width = 14.0F, .height = 22.0F};
}

void buildRetainedBasisShape(YGNodeRef root, YGNodeRef child) {
  YGNodeStyleSetMaxHeight(root, 37.0F);
  YGNodeStyleSetPaddingPercent(root, YGEdgeAll, 15.0F);
  YGNodeSetMeasureFunc(child, measureLeafOf14By22);
  YGNodeStyleSetFlexBasisPercent(child, 100.0F);
  YGNodeInsertChild(root, child, 0);
}

/** The scenarios of one seed that checks without a baseline lay out. Their
 * extended trees draw every erratum: no result here depends on the history. */
std::vector<Scenario> everyScenarioOf(std::uint64_t seed, std::size_t steps) {
  std::vector<Scenario> scenarios{flexScenario(seed, steps)};
  if (nacar::oracle::HAS_GRID) {
    scenarios.push_back(gridScenario(seed, steps));
  }
  if (nacar::oracle::HAS_GRID_LANES) {
    scenarios.push_back(nacar::oracle::generateLanes(seed, steps));
  }
  if (nacar::oracle::HAS_EXTENDED) {
    scenarios.push_back(nacar::oracle::generateExtended(seed, steps, true));
  }
  return scenarios;
}

// Rounding skips what it says cannot have changed: after every layout each
// public value must be the one a pass over the whole tree writes, and following
// hasNewLayout from the root must reach every box that changed. The passes
// above check it at the seeds' own scales, this one at each scale of the list,
// flex, grid and grid lanes trees and clones alike.
TEST(HistoryOracle, SkippedRoundingMatchesFullPass) {
  constexpr std::size_t steps = nacar::oracle::DEFAULT_STEPS;
  const auto seeds = envNumber("NACAR_ORACLE_ROUNDING_SEEDS", 300);
  for (const float scale : {1.0F, 1.5F, 2.0F, 3.0F, 100.0F}) {
    for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
      for (const auto& scenario : everyScenarioOf(seed, steps)) {
        const auto report =
            nacar::oracle::runScenario(scenario, {.scale = scale});
        ASSERT_EQ(report.roundingSteps, 0U)
            << "scale " << scale << " seed " << seed << " grid "
            << scenario.grid << " lanes " << scenario.lanes << " extended "
            << scenario.extended << " " << report.roundingDetail;
      }
    }
  }
}

// Depth and z come from the styles and the inputs alone, so unlike the 2D
// passes this one has no history-dependent mismatch to ratchet
TEST(HistoryOracle, DepthPass) {
#if NACAR_ORACLE_HAS_DEPTH
  const nacar::oracle::RunOptions options{.depth = true};
  constexpr std::size_t steps = nacar::oracle::DEFAULT_STEPS;
  for (std::uint64_t seed = 1; seed <= 1000; ++seed) {
    for (const auto& scenario : everyScenarioOf(seed, steps)) {
      const auto report = nacar::oracle::runScenario(scenario, options);
      ASSERT_EQ(report.depthSteps, 0U)
          << "seed " << seed << " " << report.depthDetail;
    }
  }
#else
  GTEST_SKIP() << "no depth API";
#endif
}

TEST(HistoryOracle, RetainedPercentFlexBasisAfterRelayout) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef child = YGNodeNewWithConfig(config);
  buildRetainedBasisShape(root, child);
  YGNodeCalculateLayout(root, 319.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef freshRoot = YGNodeNewWithConfig(config);
  YGNodeRef freshChild = YGNodeNewWithConfig(config);
  buildRetainedBasisShape(freshRoot, freshChild);
  YGNodeCalculateLayout(freshRoot, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetHeight(freshRoot), YGNodeLayoutGetHeight(root));
  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetHeight(freshChild), YGNodeLayoutGetHeight(child));

  YGNodeFreeRecursive(freshRoot);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

std::size_t countOccurrences(
    const std::string& text,
    const std::string& needle) {
  std::size_t count = 0;
  for (auto at = text.find(needle); at != std::string::npos;
       at = text.find(needle, at + needle.size())) {
    ++count;
  }
  return count;
}

TEST(HistoryOracle, ReproChecksEveryLayout) {
  const auto scenario = nacar::oracle::generate(1, false, 12);
  const auto text = nacar::oracle::reproduce(scenario, "Seed1");
  const auto layouts = countOccurrences(text, "YGNodeCalculateLayout(n0, ");
  EXPECT_GT(layouts, 1U);
  EXPECT_EQ(
      layouts,
      countOccurrences(text, "// Fresh tree built from this step's state"));
}

TEST(HistoryOracle, ScenarioRoundTripsThroughText) {
  auto scenario = nacar::oracle::generate(7, true, 9);
  scenario.dropped = {1, 4};
  EXPECT_EQ(
      scenario, nacar::oracle::deserialize(nacar::oracle::serialize(scenario)));
  const auto lanes = nacar::oracle::generateLanes(7, 9);
  EXPECT_EQ(lanes.lanes, nacar::oracle::HAS_GRID_LANES);
  EXPECT_EQ(lanes, nacar::oracle::deserialize(nacar::oracle::serialize(lanes)));
  EXPECT_THROW(nacar::oracle::deserialize("9 0 0 0 0"), std::invalid_argument);
}

TEST(HistoryOracle, ExtendedScenarioRoundTripsThroughText) {
  for (const bool historyErrata : {false, true}) {
    const auto scenario = nacar::oracle::generateExtended(3, 12, historyErrata);
    EXPECT_TRUE(scenario.extended);
    EXPECT_EQ(
        scenario,
        nacar::oracle::deserialize(nacar::oracle::serialize(scenario)));
  }
}

TEST(HistoryOracle, ShrinkNeverAcceptsWhatTheBaselineRejects) {
  // Which seeds fail changes with the engine. The run with every erratum always
  // has some, because its configs draw errata that keep results that depend on
  // the history
  Scenario scenario;
  nacar::oracle::Report report;
  for (std::uint64_t seed = 1; seed <= 1000; ++seed) {
    scenario = nacar::oracle::generateExtended(
        seed, nacar::oracle::DEFAULT_STEPS, true);
    report = nacar::oracle::runScenario(scenario);
    if (report.firstFinding(FailureKind::Mismatch) != nullptr) {
      break;
    }
  }
  const auto* failure = report.firstFinding(FailureKind::Mismatch);
  ASSERT_NE(nullptr, failure);
  const auto minimal = nacar::oracle::shrink(
      scenario, FailureKind::Mismatch, failure->key, [](const Scenario&) {
        return false;
      });
  EXPECT_EQ(failure->step + 1, minimal.steps.size());
  EXPECT_TRUE(minimal.dropped.empty());
}

namespace {

void expectNoDirtyNodes(YGNodeRef node, const char* label) {
  EXPECT_FALSE(YGNodeIsDirty(node)) << label;
  for (uint32_t i = 0; i < YGNodeGetChildCount(node); i++) {
    expectNoDirtyNodes(YGNodeGetChild(node, i), label);
  }
}

int gDirtiedCount = 0;

void countDirtied(YGNodeConstRef) {
  gDirtiedCount++;
}

YGNodeRef makeDisplayNoneTree(
    YGConfigRef config,
    float dWidth,
    YGNodeRef* a,
    YGNodeRef* d) {
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 100.0F);
  YGNodeStyleSetHeight(root, 100.0F);
  *a = YGNodeNewWithConfig(config);
  *d = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(*d, dWidth);
  YGNodeStyleSetHeight(*d, 10.0F);
  YGNodeInsertChild(*a, *d, 0);
  YGNodeRef b = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(b, 10.0F);
  YGNodeStyleSetHeight(b, 10.0F);
  YGNodeInsertChild(root, *a, 0);
  YGNodeInsertChild(root, b, 1);
  return root;
}

} // namespace

TEST(HistoryOracle, DisplayNoneSubtreeLeavesNoDirtyDescendant) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef a = nullptr;
  YGNodeRef d = nullptr;
  YGNodeRef root = makeDisplayNoneTree(config, 10.0F, &a, &d);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(a, YGDisplayNone);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(d, 20.0F);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  expectNoDirtyNodes(root, "after restyling a display none descendant");

  YGNodeStyleSetDisplay(a, YGDisplayFlex);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  expectNoDirtyNodes(root, "after display flex again");

  YGNodeRef freshA = nullptr;
  YGNodeRef freshD = nullptr;
  YGNodeRef fresh = makeDisplayNoneTree(config, 20.0F, &freshA, &freshD);
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  nacar::oracle::expectSameLayout(root, fresh, "root");
  nacar::oracle::expectSameLayout(a, freshA, "a");
  nacar::oracle::expectSameLayout(d, freshD, "d");
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(HistoryOracle, DirtiedCallbackFiresOnCleanToDirtyOnly) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef a = nullptr;
  YGNodeRef d = nullptr;
  YGNodeRef root = makeDisplayNoneTree(config, 10.0F, &a, &d);
  YGNodeSetDirtiedFunc(d, countDirtied);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(a, YGDisplayNone);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  gDirtiedCount = 0;

  YGNodeStyleSetWidth(d, 20.0F);
  EXPECT_EQ(gDirtiedCount, 1);
  YGNodeStyleSetWidth(d, 25.0F);
  EXPECT_EQ(gDirtiedCount, 1);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(d, 30.0F);
  EXPECT_EQ(gDirtiedCount, 2);

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

namespace {

struct CountedLeaf {
  int calls = 0;
};

YGSize measureCountedLeaf(
    YGNodeConstRef node,
    float,
    YGMeasureMode,
    float,
    YGMeasureMode) {
  static_cast<CountedLeaf*>(YGNodeGetContext(node))->calls += 1;
  return YGSize{10.0F, 10.0F};
}

void expectLayoutUnchanged(
    const nacar::oracle::LayoutValues& before,
    YGNodeConstRef node,
    const char* label) {
  const auto after = nacar::oracle::readLayout(node);
  for (std::size_t field = 0; field < nacar::oracle::LAYOUT_FIELD_COUNT;
       ++field) {
    EXPECT_EQ(
        nacar::oracle::bitsOf(before[field]),
        nacar::oracle::bitsOf(after[field]))
        << label << " " << nacar::oracle::LAYOUT_FIELD_NAMES[field];
  }
}

} // namespace

TEST(HistoryOracle, DisplayNoneThenFlexMatchesFreshAfterDeepRestyle) {
  YGConfigRef config = YGConfigNew();
  CountedLeaf liveLeaf;
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 100.0F);
  YGNodeStyleSetHeight(root, 100.0F);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef a = YGNodeNewWithConfig(config);
  YGNodeRef b = YGNodeNewWithConfig(config);
  YGNodeRef c = YGNodeNewWithConfig(config);
  YGNodeRef d = YGNodeNewWithConfig(config);
  YGNodeRef e = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexGrow(a, 1.0F);
  YGNodeStyleSetFlexGrow(b, 1.0F);
  YGNodeStyleSetFlexGrow(c, 1.0F);
  YGNodeSetMeasureFunc(d, measureCountedLeaf);
  YGNodeSetContext(d, &liveLeaf);
  YGNodeStyleSetWidth(e, 30.0F);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(root, e, 1);
  YGNodeInsertChild(a, b, 0);
  YGNodeInsertChild(b, c, 0);
  YGNodeInsertChild(c, d, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const int callsBeforeNone = liveLeaf.calls;
  YGNodeStyleSetDisplay(a, YGDisplayNone);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(liveLeaf.calls, callsBeforeNone) << "measured while display none";
  YGNodeStyleSetDisplay(a, YGDisplayFlex);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_GT(liveLeaf.calls, callsBeforeNone)
      << "the zeroed cache answered the measure of a clean leaf";
  YGNodeStyleSetWidth(d, 20.0F);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef fresh = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(fresh, 100.0F);
  YGNodeStyleSetHeight(fresh, 100.0F);
  YGNodeStyleSetFlexDirection(fresh, YGFlexDirectionRow);
  YGNodeRef fa = YGNodeNewWithConfig(config);
  YGNodeRef fb = YGNodeNewWithConfig(config);
  YGNodeRef fc = YGNodeNewWithConfig(config);
  YGNodeRef fd = YGNodeNewWithConfig(config);
  YGNodeRef fe = YGNodeNewWithConfig(config);
  CountedLeaf freshLeaf;
  YGNodeStyleSetFlexGrow(fa, 1.0F);
  YGNodeStyleSetFlexGrow(fb, 1.0F);
  YGNodeStyleSetFlexGrow(fc, 1.0F);
  YGNodeSetMeasureFunc(fd, measureCountedLeaf);
  YGNodeSetContext(fd, &freshLeaf);
  YGNodeStyleSetWidth(fd, 20.0F);
  YGNodeStyleSetWidth(fe, 30.0F);
  YGNodeInsertChild(fresh, fa, 0);
  YGNodeInsertChild(fresh, fe, 1);
  YGNodeInsertChild(fa, fb, 0);
  YGNodeInsertChild(fb, fc, 0);
  YGNodeInsertChild(fc, fd, 0);
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  nacar::oracle::expectSameLayout(root, fresh, "root");
  nacar::oracle::expectSameLayout(a, fa, "a");
  nacar::oracle::expectSameLayout(b, fb, "b");
  nacar::oracle::expectSameLayout(c, fc, "c");
  nacar::oracle::expectSameLayout(d, fd, "d");
  nacar::oracle::expectSameLayout(e, fe, "e");
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(HistoryOracle, DisplayNoneCloneLayoutLeavesSourceDirty) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef a = nullptr;
  YGNodeRef d = nullptr;
  YGNodeRef root = makeDisplayNoneTree(config, 10.0F, &a, &d);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(a, YGDisplayNone);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(d, 20.0F);

  const auto sourceRoot = nacar::oracle::readLayout(root);
  const auto sourceA = nacar::oracle::readLayout(a);
  const auto sourceD = nacar::oracle::readLayout(d);
  YGNodeRef clone = YGNodeClone(root);
  YGNodeCalculateLayout(clone, YGUndefined, YGUndefined, YGDirectionLTR);

  expectNoDirtyNodes(clone, "clone after layout");
  EXPECT_TRUE(YGNodeIsDirty(a)) << "source a lost its dirty flag";
  EXPECT_TRUE(YGNodeIsDirty(d)) << "source d lost its dirty flag";
  expectLayoutUnchanged(sourceRoot, root, "source root");
  expectLayoutUnchanged(sourceA, a, "source a");
  expectLayoutUnchanged(sourceD, d, "source d");

  YGNodeRef freshA = nullptr;
  YGNodeRef freshD = nullptr;
  YGNodeRef fresh = makeDisplayNoneTree(config, 20.0F, &freshA, &freshD);
  YGNodeStyleSetDisplay(freshA, YGDisplayNone);
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  nacar::oracle::expectSameLayout(clone, fresh, "clone root");
  nacar::oracle::expectSameLayout(YGNodeGetChild(clone, 0), freshA, "clone a");
  nacar::oracle::expectSameLayout(
      YGNodeGetChild(YGNodeGetChild(clone, 0), 0), freshD, "clone d");
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(clone);
  YGConfigFree(config);
}

TEST(HistoryOracle, DisplayContentsMeasuredThenLaidOutLeavesNoDirtyNode) {
  // A display: contents node whose absolute descendant is restyled. The
  // parent is measured measure-only for its flex basis, which clears the
  // contents node's dirty flag before the descendant is laid out.
  const auto build = [](YGConfigRef config, float top, YGNodeRef* absolute) {
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, 200.0F);
    YGNodeStyleSetHeight(root, 100.0F);
    YGNodeRef parent = YGNodeNewWithConfig(config);
    YGNodeStyleSetHeight(parent, 40.0F);
    YGNodeRef contents = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(contents, YGDisplayContents);
    *absolute = YGNodeNewWithConfig(config);
    YGNodeStyleSetPositionType(*absolute, YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(*absolute, YGEdgeTop, top);
    YGNodeStyleSetWidth(*absolute, 10.0F);
    YGNodeStyleSetHeight(*absolute, 10.0F);
    YGNodeInsertChild(root, parent, 0);
    YGNodeInsertChild(parent, contents, 0);
    YGNodeInsertChild(contents, *absolute, 0);
    return root;
  };
  YGConfigRef config = YGConfigNew();
  YGNodeRef absolute = nullptr;
  YGNodeRef root = build(config, 10.0F, &absolute);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetPosition(absolute, YGEdgeTop, 20.0F);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectNoDirtyNodes(root, "measured then laid out");

  YGNodeRef freshAbsolute = nullptr;
  YGNodeRef fresh = build(config, 20.0F, &freshAbsolute);
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  nacar::oracle::expectSameLayout(root, fresh, "root");
  nacar::oracle::expectSameLayout(
      YGNodeGetChild(root, 0), YGNodeGetChild(fresh, 0), "parent");
  nacar::oracle::expectSameLayout(absolute, freshAbsolute, "absolute");
  YGNodeFreeRecursive(fresh);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}
