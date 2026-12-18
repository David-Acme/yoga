/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <string>

#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {

/**
 * GoogleTest source that replays `scenario` with the Yoga C API only: the live
 * tree after every step, then a fresh tree built from the final state, each
 * node compared bit for bit and checked for NaN and infinity.
 */
std::string reproduce(const Scenario& scenario, const std::string& testName);

} // namespace nacar::oracle
