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
#include <string>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Repro.h"
#include "nacar/oracle/src/Scenario.h"
#include "nacar/oracle/src/Shrink.h"

namespace {

using nacar::oracle::FailureKind;
using nacar::oracle::Scenario;

constexpr std::uint64_t CI_SEEDS = 30000;

std::uint64_t envNumber(const char* name, std::uint64_t fallback) {
  const char* text = std::getenv(name);
  if (text == nullptr || *text == '\0') {
    return fallback;
  }
  return std::stoull(text);
}

/** Runs `seeds` seeds and reports the first failure of each class with its
 * minimized reproduction, so the failure message is enough to start a fix. */
void expectHistoryIndependent(bool grid, std::uint64_t seeds) {
  std::uint64_t mismatchSteps = 0;
  std::uint64_t nonFiniteSteps = 0;
  std::uint64_t assertSeeds = 0;
  std::uint64_t firstMismatchSeed = 0;
  std::uint64_t firstNonFiniteSeed = 0;
  bool reportedMismatch = false;
  bool reportedNonFinite = false;
  const auto steps = nacar::oracle::DEFAULT_STEPS;
  for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
    const auto scenario = nacar::oracle::generate(seed, grid, steps);
    const auto report = nacar::oracle::runScenario(scenario);
    if (report.asserted) {
      assertSeeds += 1;
      ADD_FAILURE() << "seed " << seed << " step " << report.assertStep
                    << " threw: " << report.assertMessage;
      continue;
    }
    mismatchSteps += report.mismatchSteps();
    nonFiniteSteps += report.nonFiniteSteps();
    if (report.mismatchSteps() != 0 && !reportedMismatch) {
      reportedMismatch = true;
      firstMismatchSeed = seed;
      const auto key = nacar::oracle::firstKey(report, FailureKind::Mismatch);
      ADD_FAILURE() << "seed " << seed << " first mismatch " << key << "\n"
                    << nacar::oracle::reproduce(
                           nacar::oracle::shrink(
                               scenario, FailureKind::Mismatch, key),
                           "FirstMismatch");
    }
    if (report.nonFiniteSteps() != 0 && !reportedNonFinite) {
      reportedNonFinite = true;
      firstNonFiniteSeed = seed;
      const auto key = nacar::oracle::firstKey(report, FailureKind::NonFinite);
      ADD_FAILURE() << "seed " << seed << " first non-finite " << key << "\n"
                    << nacar::oracle::reproduce(
                           nacar::oracle::shrink(
                               scenario, FailureKind::NonFinite, key),
                           "FirstNonFinite");
    }
  }
  EXPECT_EQ(mismatchSteps, 0U)
      << "failing steps; first seed " << firstMismatchSeed;
  EXPECT_EQ(nonFiniteSteps, 0U)
      << "NaN or infinity steps; first seed " << firstNonFiniteSeed;
  EXPECT_EQ(assertSeeds, 0U);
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

TEST(HistoryOracle, FlexPass) {
  expectHistoryIndependent(false, envNumber("NACAR_ORACLE_SEEDS", CI_SEEDS));
}

TEST(HistoryOracle, GridPass) {
  if (!nacar::oracle::HAS_GRID) {
    GTEST_SKIP() << "this Yoga has no grid API";
  }
  expectHistoryIndependent(
      true, envNumber("NACAR_ORACLE_GRID_SEEDS", CI_SEEDS));
}
