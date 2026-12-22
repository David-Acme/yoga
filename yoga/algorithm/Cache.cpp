/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cmath>
#include <limits>

#include <yoga/algorithm/Cache.h>
#include <yoga/algorithm/PixelGrid.h>
#include <yoga/numeric/Comparison.h>

namespace facebook::yoga {

static bool hasCurrentConfigsBelow(
    const yoga::Node* const node,
    const uint32_t configCount,
    const bool remember);

// Whether the config of `node` is the one its cached layouts were computed with
static bool hasCurrentConfig(const yoga::Node* const node) {
  const uint32_t stamp = node->getLayout().configVersion;
  return stamp != 0 &&
      !isConfigChangeAfter(node->getConfig()->changedAt(), stamp);
}

static bool hasCurrentConfigsBelow(
    const yoga::Node* const node,
    const uint32_t configCount,
    const bool remember) {
  bool current = true;
  for (yoga::Node* const child : node->getChildren()) {
    // A hidden subtree keeps no cache, and showing it dirties it
    if (child->style().display() == Display::None ||
        child->getLayout().configVersion == configCount) {
      continue;
    }
    // A node shared with another tree is only read
    const bool keeps = remember && child->getOwner() == node;
    // A display: contents node below another has no layout, so nothing was
    // computed with its config. Asked for itself, as the root of a layout, it
    // is laid out like any other node
    const bool isBelowCurrent =
        hasCurrentConfigsBelow(child, configCount, keeps);
    const bool isChildCurrent = isBelowCurrent &&
        (child->style().display() == Display::Contents ||
         hasCurrentConfig(child));
    if (keeps) {
      child->getLayout().configVersion = isChildCurrent ? configCount : 0;
    }
    current = current && isChildCurrent;
  }
  return current;
}

bool hasCurrentConfigs(
    const yoga::Node* const node,
    const uint32_t configCount,
    const bool remember) {
  // The walk comes first, as each node below keeps what it finds
  const bool isBelowCurrent =
      hasCurrentConfigsBelow(node, configCount, remember);
  return isBelowCurrent && hasCurrentConfig(node);
}

void showConfigChangesToOwners(yoga::Node* const node) {
  const uint32_t configCount = configEpoch();
  if (node->getLayout().configVersion == configCount ||
      hasCurrentConfigs(node, configCount, true)) {
    return;
  }
  for (yoga::Node* owner = node->getOwner(); owner != nullptr;
       owner = owner->getOwner()) {
    owner->getLayout().configVersion = 0;
  }
}

// The comparison of CacheReusesNearbySizes
static bool isSameRoundedSize(
    const float availableSize,
    const float lastAvailableSize,
    const float pointScaleFactor) {
  // Keep rounding for extreme constraints whose rounded values could overflow
  if (availableSize == lastAvailableSize &&
      std::abs(availableSize) < std::numeric_limits<float>::max() / 4) {
    return true;
  }
  const float effectiveSize = pointScaleFactor == 0
      ? availableSize
      : roundValueToPixelGrid(availableSize, pointScaleFactor, false, false);
  const float effectiveLastSize = pointScaleFactor == 0
      ? lastAvailableSize
      : roundValueToPixelGrid(
            lastAvailableSize, pointScaleFactor, false, false);
  return yoga::inexactEquals(effectiveSize, effectiveLastSize);
}

template <bool ReusesNearbySizes>
static bool isCompatibleSize(
    const SizingMode sizeMode,
    const float availableSize,
    const SizingMode lastSizeMode,
    const float lastAvailableSize,
    const float lastComputedSize,
    const float margin,
    [[maybe_unused]] const float pointScaleFactor) {
  if (sizeMode == lastSizeMode) {
    if constexpr (ReusesNearbySizes) {
      if (isSameRoundedSize(
              availableSize, lastAvailableSize, pointScaleFactor)) {
        return true;
      }
    } else if (isSameSize(availableSize, lastAvailableSize)) {
      // A measurement belongs to the size it was taken at, so reusing it for
      // another size would make the layout depend on its history
      return true;
    }
  }

  const float size = availableSize - margin;
  if (sizeMode == SizingMode::StretchFit) {
    // The size and the computed size can differ by the float residue of one
    // layout, such as padding added and subtracted again
    return yoga::inexactEquals(size, lastComputedSize);
  }

  // Order the two outer constraints before checking whether the previous
  // measurement still fits inside the new margin-free size
  return sizeMode == SizingMode::FitContent &&
      (lastSizeMode == SizingMode::MaxContent ||
       (lastSizeMode == SizingMode::FitContent &&
        lastAvailableSize > availableSize && yoga::isDefined(size))) &&
      (lastComputedSize <= size || yoga::inexactEquals(size, lastComputedSize));
}

template <bool ReusesNearbySizes>
bool canUseCachedMeasurementComparing(
    const SizingMode widthMode,
    const float availableWidth,
    const SizingMode heightMode,
    const float availableHeight,
    const SizingMode lastWidthMode,
    const float lastAvailableWidth,
    const SizingMode lastHeightMode,
    const float lastAvailableHeight,
    const float lastComputedWidth,
    const float lastComputedHeight,
    const float marginRow,
    const float marginColumn,
    [[maybe_unused]] const yoga::Config* const config) {
  if (lastComputedHeight < 0 || lastComputedWidth < 0) {
    return false;
  }

  float pointScaleFactor = 0;
  if constexpr (ReusesNearbySizes) {
    pointScaleFactor = config->getPointScaleFactor();
  }

  return isCompatibleSize<ReusesNearbySizes>(
             widthMode,
             availableWidth,
             lastWidthMode,
             lastAvailableWidth,
             lastComputedWidth,
             marginRow,
             pointScaleFactor) &&
      isCompatibleSize<ReusesNearbySizes>(
             heightMode,
             availableHeight,
             lastHeightMode,
             lastAvailableHeight,
             lastComputedHeight,
             marginColumn,
             pointScaleFactor);
}

template bool canUseCachedMeasurementComparing<false>(
    SizingMode,
    float,
    SizingMode,
    float,
    SizingMode,
    float,
    SizingMode,
    float,
    float,
    float,
    float,
    float,
    const Config*);

template bool canUseCachedMeasurementComparing<true>(
    SizingMode,
    float,
    SizingMode,
    float,
    SizingMode,
    float,
    SizingMode,
    float,
    float,
    float,
    float,
    float,
    const Config*);

bool canUseCachedMeasurement(
    const SizingMode widthMode,
    const float availableWidth,
    const SizingMode heightMode,
    const float availableHeight,
    const SizingMode lastWidthMode,
    const float lastAvailableWidth,
    const SizingMode lastHeightMode,
    const float lastAvailableHeight,
    const float lastComputedWidth,
    const float lastComputedHeight,
    const float marginRow,
    const float marginColumn,
    const yoga::Config* const config) {
  return config->getCachedMeasurementTest()(
      widthMode,
      availableWidth,
      heightMode,
      availableHeight,
      lastWidthMode,
      lastAvailableWidth,
      lastHeightMode,
      lastAvailableHeight,
      lastComputedWidth,
      lastComputedHeight,
      marginRow,
      marginColumn,
      config);
}

bool isSameRequest(
    const CachedMeasurement& cachedMeasurement,
    const float availableWidth,
    const float availableHeight,
    const SizingMode widthMode,
    const SizingMode heightMode) {
  return cachedMeasurement.widthSizingMode == widthMode &&
      cachedMeasurement.heightSizingMode == heightMode &&
      isSameSize(cachedMeasurement.availableWidth, availableWidth) &&
      isSameSize(cachedMeasurement.availableHeight, availableHeight);
}

} // namespace facebook::yoga
