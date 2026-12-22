/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/node/Node.h>

#include <yoga/algorithm/SizingMode.h>
#include <yoga/config/Config.h>
#include <yoga/numeric/Comparison.h>

namespace facebook::yoga {

// Whether two sizes of a cache key are the same: equal, or both undefined
inline bool isSameSize(const float size, const float lastSize) {
  return size == lastSize ||
      (yoga::isUndefined(size) && yoga::isUndefined(lastSize));
}

bool canUseCachedMeasurement(
    SizingMode widthMode,
    float availableWidth,
    SizingMode heightMode,
    float availableHeight,
    SizingMode lastWidthMode,
    float lastAvailableWidth,
    SizingMode lastHeightMode,
    float lastAvailableHeight,
    float lastComputedWidth,
    float lastComputedHeight,
    float marginRow,
    float marginColumn,
    const yoga::Config* config);

// Whether what an earlier layout cached for `node` no longer holds: the node or
// a descendant changed and has not been visited in this layout yet, or its
// config or the direction it inherits changed.
inline bool isCacheStale(
    const yoga::Node* const node,
    const Direction ownerDirection,
    const uint32_t generationCount) {
  const LayoutResults& layout = node->getLayout();
  return (node->isDirty() && layout.generationCount != generationCount) ||
      layout.configVersion != node->getConfig()->getVersion() ||
      layout.lastOwnerDirection != ownerDirection;
}

} // namespace facebook::yoga
