/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <string>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {

/**
 * Runs one extended-pass scenario: per-node configs with point scales and
 * errata, node types, display changes, and clone sessions with copy-on-write.
 * After every layout it checks, in order: live against fresh bit for bit,
 * finite output, no dirty node, and the public-position rule (gridCheck). A
 * clone session also checks that the original tree's layout and dirty flags do
 * not change. Each class is recorded as a Finding, at most one per step.
 */
Report runExtendedScenario(const Scenario& scenario, const RunOptions& options);

/** GoogleTest source that replays an extended-pass scenario, with the same
 * checks, using the Yoga C API only. */
std::string reproduceExtended(
    const Scenario& scenario,
    const std::string& testName);

} // namespace nacar::oracle
