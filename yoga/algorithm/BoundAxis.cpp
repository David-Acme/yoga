/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/BoundAxis.h>

namespace facebook::yoga {

FloatOptional minDimensionAboveMax(
    const yoga::Node* const node,
    Direction direction,
    Dimension dimension,
    float axisSize,
    float widthSize) {
  const auto& style = node->style();
  const auto max =
      style.resolvedMaxDimension(direction, dimension, axisSize, widthSize);
  if (max >= FloatOptional{0}) {
    const auto min =
        style.resolvedMinDimension(direction, dimension, axisSize, widthSize);
    if (min > max &&
        !node->hasErrata(Errata::MaxDimensionOverridesMinDimension)) {
      return min;
    }
  }
  return FloatOptional{};
}

FloatOptional boundAxisWithAuthoredBounds(
    const yoga::Node* const node,
    Direction direction,
    Dimension dimension,
    FloatOptional value,
    float axisSize,
    float widthSize) {
  const auto& style = node->style();
  const auto max =
      style.resolvedMaxDimension(direction, dimension, axisSize, widthSize);
  if (max >= FloatOptional{0} && value > max) {
    if (node->hasErrata(Errata::MaxDimensionOverridesMinDimension)) {
      return max;
    }
    // The minimum is applied after the maximum, so it wins (css2 §10.4)
    value = max;
  }

  const auto min =
      style.resolvedMinDimension(direction, dimension, axisSize, widthSize);
  if (min >= FloatOptional{0} && value < min) {
    return min;
  }
  return value;
}

} // namespace facebook::yoga
