/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/algorithm/Flatten.h>
#include <yoga/algorithm/FlexDirection.h>
#include <yoga/enums/Dimension.h>
#include <yoga/enums/FlexDirection.h>
#include <yoga/node/Node.h>
#include <yoga/numeric/Comparison.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

// Copied into its callers: the linker keeps one copy of an inline function for
// all units, and each unit compiles it differently
YOGA_ALWAYS_INLINE
inline float paddingAndBorderForAxis(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float widthSize) {
  if (!node->style().hasPaddingOrBorder()) {
    return 0.0f;
  }
  return node->style().computeInlineStartPaddingAndBorder(
             axis, direction, widthSize) +
      node->style().computeInlineEndPaddingAndBorder(
          axis, direction, widthSize);
}

// The minimum dimension where it is above the maximum. It is then the size,
// whatever space is offered (css2 §10.4). Otherwise undefined, as it is with
// the errata MaxDimensionOverridesMinDimension.
FloatOptional minDimensionAboveMax(
    const yoga::Node* node,
    Direction direction,
    Dimension dimension,
    float axisSize,
    float widthSize);

// The maximum dimension, or the minimum dimension where that is above it
inline FloatOptional usedMaxDimension(
    const yoga::Node* node,
    Direction direction,
    Dimension dimension,
    float axisSize,
    float widthSize) {
  const auto max = node->style().resolvedMaxDimension(
      direction, dimension, axisSize, widthSize);
  if (max.isUndefined()) {
    return max;
  }
  return yoga::maxOrDefined(
      max,
      minDimensionAboveMax(node, direction, dimension, axisSize, widthSize));
}

FloatOptional boundAxisWithAuthoredBounds(
    const yoga::Node* node,
    Direction direction,
    Dimension dimension,
    FloatOptional value,
    float axisSize,
    float widthSize);

inline FloatOptional boundAxisWithinMinAndMax(
    const yoga::Node* const node,
    const Direction direction,
    const FlexDirection axis,
    const FloatOptional value,
    const float axisSize,
    const float widthSize) {
  const auto& style = node->style();
  const auto dimension = isColumn(axis) ? Dimension::Height : Dimension::Width;
  if (!style.hasMinOrMaxDimension(dimension) ||
      (dimension == Dimension::Width && !isRow(axis))) {
    return value;
  }
  return boundAxisWithAuthoredBounds(
      node, direction, dimension, value, axisSize, widthSize);
}

// Like boundAxisWithinMinAndMax but also ensures that the value doesn't
// go below the padding and border amount.
YOGA_ALWAYS_INLINE
inline float boundAxis(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float value,
    const float axisSize,
    const float widthSize) {
  return yoga::maxOrDefined(
      boundAxisWithinMinAndMax(
          node, direction, axis, FloatOptional{value}, axisSize, widthSize)
          .unwrap(),
      paddingAndBorderForAxis(node, axis, direction, widthSize));
}

// Bounds a ratio transfer past the float range as any size on `axis` is, and
// else gives no size. In BoundAxis.cpp, so the callers stay small.
float boundOverflowingTransfer(
    const yoga::Node* node,
    FlexDirection axis,
    Direction direction,
    float transferred,
    float margin,
    float axisSize,
    float widthSize);

// The size that an aspect ratio gives on `axis`, with `margin` added. A
// transfer past the float range is bounded or is not a size, unless
// Errata::FlexAspectRatioTransferDropsSizes keeps it.
inline float boundTransferredSize(
    const yoga::Node* const node,
    const FlexDirection axis,
    const Direction direction,
    const float transferred,
    const float margin,
    const float axisSize,
    const float widthSize) {
  const float size = margin + transferred;
  if (!yoga::isinf(size)) [[likely]] {
    return size;
  }
  return boundOverflowingTransfer(
      node, axis, direction, transferred, margin, axisSize, widthSize);
}

} // namespace facebook::yoga
