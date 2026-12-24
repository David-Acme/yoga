/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstddef>
#include <utility>

namespace facebook::yoga::test {

struct AllocationCount {
  std::size_t allocations;
  std::size_t bytes;
  std::size_t deallocations;
};

// Totals of the global operator new and operator delete calls made since the
// program started. The counters are not atomic: the tests run on one thread.
AllocationCount totalAllocationCount() noexcept;

// Makes the global operator new throw std::bad_alloc once, after it has served
// `count` more calls.
void failAllocationAfter(std::size_t count) noexcept;

// The allocations, requested bytes and deallocations made while `operation`
// runs. `operation` must not use the test assertions, which allocate.
template <typename Operation>
AllocationCount countAllocations(Operation&& operation) {
  const AllocationCount before = totalAllocationCount();
  std::forward<Operation>(operation)();
  const AllocationCount after = totalAllocationCount();
  return AllocationCount{
      .allocations = after.allocations - before.allocations,
      .bytes = after.bytes - before.bytes,
      .deallocations = after.deallocations - before.deallocations};
}

// Allocations minus deallocations: the calls that have not been freed yet.
inline std::ptrdiff_t liveAllocations(const AllocationCount& count) {
  return static_cast<std::ptrdiff_t>(count.allocations) -
      static_cast<std::ptrdiff_t>(count.deallocations);
}

inline std::ptrdiff_t liveAllocations() {
  const AllocationCount total = totalAllocationCount();
  return liveAllocations(total);
}

} // namespace facebook::yoga::test
