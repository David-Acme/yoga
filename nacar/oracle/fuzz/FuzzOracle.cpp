/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Scenario.h"

extern "C" int LLVMFuzzerTestOneInput(
    const std::uint8_t* data,
    std::size_t size) {
  const auto scenario = nacar::oracle::decode(data, size);
  const auto report = nacar::oracle::runScenario(scenario);
  if (report.asserted || report.mismatchSteps() != 0 ||
      report.nonFiniteSteps() != 0) {
    std::abort();
  }
  return 0;
}
