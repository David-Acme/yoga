/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nacar::oracle {

inline constexpr std::size_t LAYOUT_FIELD_COUNT = 18;

inline constexpr std::array<const char*, LAYOUT_FIELD_COUNT>
    LAYOUT_FIELD_NAMES = {
        "left",
        "top",
        "width",
        "height",
        "padding.left",
        "padding.top",
        "padding.right",
        "padding.bottom",
        "border.left",
        "border.top",
        "border.right",
        "border.bottom",
        "margin.left",
        "margin.top",
        "margin.right",
        "margin.bottom",
        "right",
        "bottom"};

using LayoutValues = std::array<float, LAYOUT_FIELD_COUNT>;

inline LayoutValues readLayout(YGNodeConstRef node) {
  constexpr std::array<YGEdge, 4> EDGES = {
      YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom};
  LayoutValues values{};
  values[0] = YGNodeLayoutGetLeft(node);
  values[1] = YGNodeLayoutGetTop(node);
  values[2] = YGNodeLayoutGetWidth(node);
  values[3] = YGNodeLayoutGetHeight(node);
  for (std::size_t edge = 0; edge < EDGES.size(); ++edge) {
    values[4 + edge] = YGNodeLayoutGetPadding(node, EDGES[edge]);
    values[8 + edge] = YGNodeLayoutGetBorder(node, EDGES[edge]);
    values[12 + edge] = YGNodeLayoutGetMargin(node, EDGES[edge]);
  }
  values[16] = YGNodeLayoutGetRight(node);
  values[17] = YGNodeLayoutGetBottom(node);
  return values;
}

inline std::uint32_t bitsOf(float value) {
  return std::bit_cast<std::uint32_t>(value);
}

struct LeafParams {
  float width = 0.0F;
  float height = 0.0F;
};

/**
 * Pure function of the leaf's parameters and the measure request, so the live
 * tree and a fresh tree always measure the same way.
 */
inline YGSize measureLeaf(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const auto* leaf = static_cast<const LeafParams*>(YGNodeGetContext(node));
  const float text = leaf->width;
  const float lineHeight = leaf->height;
  float resolvedWidth = text;
  float lines = 1.0F;
  if (widthMode != YGMeasureModeUndefined) {
    const float available = std::max(width, 1.0F);
    resolvedWidth = std::min(text, available);
    lines = std::min(8.0F, std::max(1.0F, std::ceil(text / available)));
    if (widthMode == YGMeasureModeExactly) {
      resolvedWidth = width;
    }
  }
  float resolvedHeight = lineHeight * lines;
  if (heightMode == YGMeasureModeExactly) {
    resolvedHeight = height;
  } else if (heightMode == YGMeasureModeAtMost) {
    resolvedHeight = std::min(resolvedHeight, height);
  }
  return YGSize{.width = resolvedWidth, .height = resolvedHeight};
}

} // namespace nacar::oracle
