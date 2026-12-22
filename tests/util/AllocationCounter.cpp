/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AllocationCounter.h"

#include <cstdlib>
#include <new>

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables,
// cppcoreguidelines-no-malloc)
namespace {

std::size_t gAllocations = 0;
std::size_t gBytes = 0;
std::size_t gDeallocations = 0;
// Calls left until one fails. Negative: none will.
std::ptrdiff_t gCallsBeforeFailure = -1;

void* allocate(std::size_t size) {
  if (gCallsBeforeFailure >= 0 && gCallsBeforeFailure-- == 0) {
    throw std::bad_alloc{};
  }
  ++gAllocations;
  gBytes += size;
  if (void* memory = std::malloc(size == 0 ? 1 : size)) {
    return memory;
  }
  throw std::bad_alloc{};
}

void deallocate(void* memory) noexcept {
  if (memory != nullptr) {
    ++gDeallocations;
    std::free(memory);
  }
}

} // namespace
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables,
// cppcoreguidelines-no-malloc)

namespace facebook::yoga::test {

void failAllocationAfter(std::size_t count) noexcept {
  gCallsBeforeFailure = static_cast<std::ptrdiff_t>(count);
}

AllocationCount totalAllocationCount() noexcept {
  return AllocationCount{
      .allocations = gAllocations,
      .bytes = gBytes,
      .deallocations = gDeallocations};
}

} // namespace facebook::yoga::test

void* operator new(std::size_t size) {
  return allocate(size);
}

void* operator new[](std::size_t size) {
  return allocate(size);
}

void operator delete(void* memory) noexcept {
  deallocate(memory);
}

void operator delete[](void* memory) noexcept {
  deallocate(memory);
}

void operator delete(void* memory, std::size_t /*size*/) noexcept {
  deallocate(memory);
}

void operator delete[](void* memory, std::size_t /*size*/) noexcept {
  deallocate(memory);
}

void* operator new(std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
  try {
    return allocate(size);
  } catch (...) {
    return nullptr;
  }
}

void* operator new[](std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
  try {
    return allocate(size);
  } catch (...) {
    return nullptr;
  }
}

void operator delete(void* memory, const std::nothrow_t& /*tag*/) noexcept {
  deallocate(memory);
}

void operator delete[](void* memory, const std::nothrow_t& /*tag*/) noexcept {
  deallocate(memory);
}
