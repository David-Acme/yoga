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

#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
float boundOverflowingTransfer(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float transferred,
    const float margin,
    const float axisSize,
    const float widthSize) {
  if (node->hasErrata(Errata::FlexAspectRatioTransferDropsSizes)) {
    return margin + transferred;
  }
  return yoga::finiteOrUndefined(
      margin +
      (yoga::isinf(transferred)
           ? boundAxis(node, axis, direction, transferred, axisSize, widthSize)
           : transferred));
}

} // namespace facebook::yoga
