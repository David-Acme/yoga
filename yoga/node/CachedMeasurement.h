/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cmath>
#include <cstdint>

#include <yoga/Yoga.h>

#include <yoga/algorithm/SizingMode.h>
#include <yoga/numeric/Comparison.h>

namespace facebook::yoga {

struct CachedMeasurement {
  // The bits of `reuse`
  static constexpr uint8_t kDefiniteForPercentages = 1 << 0;
  static constexpr uint8_t kDefiniteForFlexBases = 1 << 1;
  static constexpr uint8_t kReadsFlexBasisDefiniteness = 1 << 5;

  float availableWidth{-1};
  float availableHeight{-1};
  float computedWidth{-1};
  float computedHeight{-1};

  float ownerWidth{-1};
  float ownerHeight{-1};

  // Keep the two modes and the bits together in one four-byte slot
  SizingMode widthSizingMode{SizingMode::MaxContent};
  SizingMode heightSizingMode{SizingMode::MaxContent};

  // Whether the node's height was definite, so that its children's percentage
  // heights resolved against it; whether it was for their flex bases, which no
  // erratum widens; and whether the result can depend on the latter
  uint8_t reuse{kDefiniteForPercentages | kDefiniteForFlexBases};

  bool operator==(CachedMeasurement measurement) const {
    bool isEqual = widthSizingMode == measurement.widthSizingMode &&
        heightSizingMode == measurement.heightSizingMode &&
        reuse == measurement.reuse;

    if (!yoga::isUndefined(availableWidth) ||
        !yoga::isUndefined(measurement.availableWidth)) {
      isEqual = isEqual && availableWidth == measurement.availableWidth;
    }
    if (!yoga::isUndefined(availableHeight) ||
        !yoga::isUndefined(measurement.availableHeight)) {
      isEqual = isEqual && availableHeight == measurement.availableHeight;
    }
    if (!yoga::isUndefined(computedWidth) ||
        !yoga::isUndefined(measurement.computedWidth)) {
      isEqual = isEqual && computedWidth == measurement.computedWidth;
    }
    if (!yoga::isUndefined(computedHeight) ||
        !yoga::isUndefined(measurement.computedHeight)) {
      isEqual = isEqual && computedHeight == measurement.computedHeight;
    }
    if (!yoga::isUndefined(ownerWidth) ||
        !yoga::isUndefined(measurement.ownerWidth)) {
      isEqual = isEqual && ownerWidth == measurement.ownerWidth;
    }
    if (!yoga::isUndefined(ownerHeight) ||
        !yoga::isUndefined(measurement.ownerHeight)) {
      isEqual = isEqual && ownerHeight == measurement.ownerHeight;
    }

    return isEqual;
  }
};

} // namespace facebook::yoga
