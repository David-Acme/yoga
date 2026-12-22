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
  float availableWidth{-1};
  float availableHeight{-1};
  float computedWidth{-1};
  float computedHeight{-1};

  float ownerWidth{-1};
  float ownerHeight{-1};

  // Keep the two modes and the flags together in one four-byte slot
  SizingMode widthSizingMode{SizingMode::MaxContent};
  SizingMode heightSizingMode{SizingMode::MaxContent};

  // What a lookup tests besides the sizes, in one byte that the visit that
  // stores the entry fills (nacar/docs/reference/measurement-cache.md).

  // The height was definite: percentage heights of children resolved against it
  static constexpr uint8_t kDefiniteForPercentages = 1 << 0;
  // The same for their flex bases, which no erratum widens
  static constexpr uint8_t kDefiniteForFlexBases = 1 << 1;
  // The result depends on the owner's width or height
  static constexpr uint8_t kReadsOwnerWidth = 1 << 2;
  static constexpr uint8_t kReadsOwnerHeight = 1 << 3;
  // The result depends on kDefiniteForPercentages
  static constexpr uint8_t kReadsDefiniteness = 1 << 4;
  // The result can depend on kDefiniteForFlexBases
  static constexpr uint8_t kReadsFlexBasisDefiniteness = 1 << 5;
  // The computed size is not the one the content was measured at, so that it
  // says nothing about another request
  static constexpr uint8_t kAnswersOnlyItsRequest = 1 << 6;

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
