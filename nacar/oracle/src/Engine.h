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

/** Every class of failure the oracle counts. The first two belong to the
 * flex and grid passes; the rest to the extended pass. */
enum class FailureKind : std::uint8_t {
  Mismatch,
  NonFinite,
  Dirty,
  Grid,
  CloneMismatch,
  CloneNonFinite,
  CloneDirty,
  CloneGrid,
  CloneOriginalLayout,
  CloneOriginalDirty
};

inline constexpr std::size_t FAILURE_KIND_COUNT = 10;

/** Name of a kind as the runner and the baseline print it. */
const char* failureKindName(FailureKind kind);

/** One failing step of the extended pass. A step has at most one finding per
 * kind: the first one in the order the checks run. */
struct Finding {
  std::size_t step = 0;
  FailureKind kind = FailureKind::Mismatch;
  std::string label;
  std::string key;
  std::string detail;
};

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
  /** Layouts after which some public value of the live tree, or of the
   * original in a clone session, was not the one that rounding the whole tree
   * would write, or following hasNewLayout missed a changed box, and the first
   * of them. */
  std::size_t roundingSteps = 0;
  std::string roundingDetail;
  /** Layouts after which some node's overflow flag differed between the trees,
   * or changed on the original of a clone session, and the first of them. The
   * flags are not part of the fingerprint. */
  std::size_t overflowSteps = 0;
  std::string overflowDetail;
  /** Layouts after which a container of the live tree reported no overflow
   * while one of its items reported one, and the first of them. */
  std::size_t silentSteps = 0;
  std::string silentDetail;
  /** With RunOptions::depth: layouts after which a depth or z differs between
   * trees whose 2D layouts have the same bits, is not finite, or changed on the
   * original of a clone session, and the first of them. */
  std::size_t depthSteps = 0;
  std::string depthDetail;
  /** Droppable style settings numbered by the planner in this run. */
  std::size_t settingCount = 0;
  /** One line per compared field when RunOptions::trace is set. */
  std::vector<std::string> trace;

  std::size_t mismatchSteps() const;
  std::size_t nonFiniteSteps() const;
  /** First failing step of each class, or nullptr. */
  const StepFailure* firstMismatch() const;
  const StepFailure* firstNonFinite() const;
  /** Extended pass: failing steps of `kind`, and the first finding of it. */
  std::size_t findingSteps(FailureKind kind) const;
  const Finding* firstFinding(FailureKind kind) const;
  std::vector<Finding> findings;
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
  /** Also edits depth styles, lays out in 3D and compares depth and z. */
  bool depth = false;
  /** With depth: the 3D measure functions of the run ignore the depth they are
   * offered. The control for what a depth limit does to the 2D tree. */
  bool depthBlind = false;
  /** With a value above 0, the point scale of every config in place of the
   * scenario's own. The unrounded reference keeps scale 0. */
  float scale = 0.0F;
};

/** Runs one scenario: after each step, lays out the live tree and compares it
 * bit for bit with a fresh tree built from the model's current state. */
Report runScenario(const Scenario& scenario, RunOptions options = {});

} // namespace nacar::oracle
