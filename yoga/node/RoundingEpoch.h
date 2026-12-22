/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/YGMacros.h>

#include <atomic>
#include <cstdint>

namespace facebook::yoga {

// Counts the changes that can alter what pixel rounding writes without a layout
// of the nodes concerned: a config's point scale factor, a node's
// config or type, the earlier rounding, and a write below a node that another
// tree may hold. A node remembers the count its subtree was rounded at, and
// rounding visits the subtree again once the count has moved. 0 stands for a
// subtree laid out since it was rounded, and the largest value for one that is
// never skipped, so the count takes neither.
// Exported: Node::setNodeType is inline, so code outside a shared library
// writes it too.
YG_EXPORT inline std::atomic<uint32_t> gRoundingEpoch{1};

inline uint32_t roundingEpoch() {
  return gRoundingEpoch.load(std::memory_order_relaxed);
}

inline void invalidateRounding() {
  uint32_t current = gRoundingEpoch.load(std::memory_order_relaxed);
  uint32_t next = 0;
  do {
    next = current + 1 == UINT32_MAX ? 1 : current + 1;
  } while (!gRoundingEpoch.compare_exchange_weak(
      current, next, std::memory_order_relaxed));
}

} // namespace facebook::yoga
