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

// Whether a cached result was computed for this available or owner size.
// CacheReusesNearbySizes also accepts one less than 0.0001 away.
inline bool isSameCachedSize(
    const yoga::Node* const node,
    const float cachedSize,
    const float size) {
  return isSameSize(cachedSize, size) ||
      std::fabs(cachedSize - size) < node->getConfig()->getCacheTolerance();
}

// Whether the request is the one the cached measurement was taken for. One that
// answersOnlyItsRequest may answer no other.
bool isSameRequest(
    const CachedMeasurement& cachedMeasurement,
    float availableWidth,
    float availableHeight,
    SizingMode widthMode,
    SizingMode heightMode);

// Whether the configs of `node` and of the nodes below it are those their
// cached layouts were computed with, given that `configCount` is the current
// count of config changes.
// With `remember`, the nodes below that the tree of `node` owns keep the
// answer; the caller says so only for a node that it may write.
bool hasCurrentConfigs(
    const yoga::Node* node,
    uint32_t configCount,
    bool remember);

// For a layout that starts at `node`, below other nodes. It brings the stamps
// under `node` past the config changes it reads, which what the nodes above
// cached has not seen, so clear their stamps if it finds one.
void showConfigChangesToOwners(yoga::Node* node);

// Whether what an earlier layout cached for `node` no longer holds: the node or
// a descendant changed and has not been visited in this layout yet, or the
// direction it inherits or a config at or below it changed.
inline bool isCacheStale(
    const yoga::Node* const node,
    const Direction ownerDirection,
    const uint32_t generationCount,
    const uint32_t configCount,
    const bool remember) {
  const LayoutResults& layout = node->getLayout();
  if ((node->isDirty() && layout.generationCount != generationCount) ||
      layout.lastOwnerDirection != ownerDirection) {
    return true;
  }
  return layout.configVersion != configCount &&
      !hasCurrentConfigs(node, configCount, remember);
}

} // namespace facebook::yoga
