/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstdint>
#include <optional>
#include <utility>

#ifdef __linux__
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace facebook::yoga::test {

// The instructions this thread ran in user mode during `operation`, or nothing
// where they cannot be counted. `operation` runs in both cases. A count and not
// a time, so a busy machine does not change it.
template <typename Operation>
std::optional<uint64_t> countInstructions(Operation&& operation) {
#ifdef __linux__
  perf_event_attr attributes{};
  attributes.type = PERF_TYPE_HARDWARE;
  attributes.size = sizeof(attributes);
  attributes.config = PERF_COUNT_HW_INSTRUCTIONS;
  attributes.exclude_kernel = 1;
  attributes.exclude_hv = 1;
  const auto counter = static_cast<int>(
      syscall(SYS_perf_event_open, &attributes, 0, -1, -1, 0));
  if (counter >= 0) {
    uint64_t before = 0;
    uint64_t after = 0;
    bool counted = read(counter, &before, sizeof(before)) == sizeof(before);
    std::forward<Operation>(operation)();
    counted = read(counter, &after, sizeof(after)) == sizeof(after) && counted;
    close(counter);
    if (counted && after > before) {
      return after - before;
    }
    return std::nullopt;
  }
#endif
  std::forward<Operation>(operation)();
  return std::nullopt;
}

} // namespace facebook::yoga::test
