/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Repro.h"
#include "nacar/oracle/src/Scenario.h"
#include "nacar/oracle/src/Shrink.h"

namespace {

using nacar::oracle::FailureKind;

constexpr std::uint64_t FNV_OFFSET_BASIS = 1469598103934665603ULL;
constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;
constexpr std::uint64_t GRID_SEEDS = 10000;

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
  std::uint64_t assertSeeds = 0;
  std::uint64_t firstMismatchSeed = 0;
  std::uint64_t firstNonFiniteSeed = 0;
  std::uint64_t fingerprint = FNV_OFFSET_BASIS;
};

Totals sweep(bool grid, std::uint64_t seeds, std::uint64_t steps) {
  Totals totals;
  for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
    const auto report =
        nacar::oracle::runScenario(nacar::oracle::generate(seed, grid, steps));
    totals.fingerprint = (totals.fingerprint ^ report.fingerprint) * FNV_PRIME;
    if (report.asserted) {
      totals.assertSeeds += 1;
    }
    totals.mismatchSteps += report.mismatchSteps();
    totals.nonFiniteSteps += report.nonFiniteSteps();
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
    bool grid,
    std::uint64_t seed,
    std::uint64_t steps,
    FailureKind kind,
    const char* name) {
  const auto scenario = nacar::oracle::generate(seed, grid, steps);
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
bool expectBaseline(const char* name, const T& actual, const T& expected) {
  EXPECT_EQ(actual, expected)
      << name << " changed from " << expected << " to " << actual
      << ". A fix must lower the baseline in the same commit (update "
      << NACAR_ORACLE_FLEX_BASELINE << "); a higher count is a regression.";
  return actual == expected;
}

} // namespace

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

/** The CI gate. Seeds and steps come from the baseline, so the counts are only
 * comparable to the baseline when both are the recorded ones. */
TEST(HistoryOracle, FlexPass) {
  const auto baseline = readBaseline(NACAR_ORACLE_FLEX_BASELINE);
  const auto steps = baselineNumber(baseline, "steps");
  const auto totals = sweep(false, baselineNumber(baseline, "seeds"), steps);
  bool drifted = false;
  drifted |= !expectBaseline<std::uint64_t>(
      "mismatch_steps",
      totals.mismatchSteps,
      baselineNumber(baseline, "mismatch_steps"));
  drifted |= !expectBaseline<std::uint64_t>(
      "mismatch_seeds",
      totals.mismatchSeeds,
      baselineNumber(baseline, "mismatch_seeds"));
  drifted |= !expectBaseline<std::uint64_t>(
      "nonfinite_steps",
      totals.nonFiniteSteps,
      baselineNumber(baseline, "nonfinite_steps"));
  drifted |= !expectBaseline<std::uint64_t>(
      "nonfinite_seeds",
      totals.nonFiniteSeeds,
      baselineNumber(baseline, "nonfinite_seeds"));
  drifted |= !expectBaseline<std::string>(
      "fingerprint",
      hexOf(totals.fingerprint),
      baselineText(baseline, "fingerprint"));
  EXPECT_EQ(totals.assertSeeds, 0U) << "seeds that threw";
  if (drifted && totals.mismatchSeeds != 0) {
    ADD_FAILURE() << reproductionOf(
        false,
        totals.firstMismatchSeed,
        steps,
        FailureKind::Mismatch,
        "FirstMismatch");
  }
  if (drifted && totals.nonFiniteSeeds != 0) {
    ADD_FAILURE() << reproductionOf(
        false,
        totals.firstNonFiniteSeed,
        steps,
        FailureKind::NonFinite,
        "FirstNonFinite");
  }
}

/** Not in the CI gate: its grid fingerprint differs between GCC and Clang, so
 * no exact baseline can hold across toolchains. See README.md. */
TEST(HistoryOracle, GridPass) {
  if (!nacar::oracle::HAS_GRID) {
    GTEST_SKIP() << "this Yoga has no grid API";
  }
  const auto steps = nacar::oracle::DEFAULT_STEPS;
  const auto totals =
      sweep(true, envNumber("NACAR_ORACLE_GRID_SEEDS", GRID_SEEDS), steps);
  EXPECT_EQ(totals.mismatchSteps, 0U)
      << "failing steps; first seed " << totals.firstMismatchSeed;
  EXPECT_EQ(totals.nonFiniteSteps, 0U)
      << "NaN or infinity steps; first seed " << totals.firstNonFiniteSeed;
  EXPECT_EQ(totals.assertSeeds, 0U);
  if (totals.mismatchSeeds != 0) {
    ADD_FAILURE() << reproductionOf(
        true,
        totals.firstMismatchSeed,
        steps,
        FailureKind::Mismatch,
        "FirstMismatch");
  }
  if (totals.nonFiniteSeeds != 0) {
    ADD_FAILURE() << reproductionOf(
        true,
        totals.firstNonFiniteSeed,
        steps,
        FailureKind::NonFinite,
        "FirstNonFinite");
  }
}
