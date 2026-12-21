/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {

struct StepFailure {
  std::size_t step = 0;
  std::string label;
  bool mismatch = false;
  std::string mismatchKey;
  std::string mismatchDetail;
  bool nonFinite = false;
  std::string nonFiniteKey;
  std::string nonFiniteDetail;
  double maxDelta = 0.0;
  bool visible = false;
};

struct Report {
  std::vector<StepFailure> failures;
  std::size_t stepsRun = 0;
  bool asserted = false;
  std::size_t assertStep = 0;
  std::string assertMessage;
  std::string modelMismatch;
  std::uint64_t fingerprint = 0;
  /** Layout steps after which the live tree still has a dirty node. */
  std::size_t dirtySteps = 0;
  /** Droppable style settings numbered by the planner in this run. */
  std::size_t settingCount = 0;
  /** One line per compared field when RunOptions::trace is set. */
  std::vector<std::string> trace;

  std::size_t mismatchSteps() const;
  std::size_t nonFiniteSteps() const;
  /** First failing step of each class, or nullptr. */
  const StepFailure* firstMismatch() const;
  const StepFailure* firstNonFinite() const;
};

struct RunOptions {
  /** Compares the model with Yoga's getters after every step. */
  bool checkModel = false;
  /** Lays out after every step. When false, only the last step is laid out,
   * so the live tree has no intermediate results to keep: a control that
   * isolates the edit path from layout history. */
  bool layoutEveryStep = true;
  /** Records the bits of every compared field in Report::trace. */
  bool trace = false;
  bool magnitudes = false;
};

/** Runs one scenario: after each step, lays out the live tree and compares it
 * bit for bit with a fresh tree built from the model's current state. */
Report runScenario(const Scenario& scenario, RunOptions options = {});

} // namespace nacar::oracle
