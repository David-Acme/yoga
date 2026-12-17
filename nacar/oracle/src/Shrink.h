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

enum class FailureKind { Mismatch, NonFinite };

/** Key of the first failing step of `kind`, or empty when none. */
std::string firstKey(const Report& report, FailureKind kind);

/**
 * Delta-debugs `scenario` to a smaller one that still fails first with `key`.
 * Steps after the failing one are dropped first, then whole steps are removed
 * in chunks (ddmin), then each step's raw fields and the header are zeroed
 * wherever the failure survives.
 */
Scenario
shrink(const Scenario& scenario, FailureKind kind, const std::string& key);

} // namespace nacar::oracle
