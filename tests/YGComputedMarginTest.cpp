/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <algorithm>
#include <array>
#include <cmath>

TEST(YogaTest, computed_layout_margin) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);
  YGNodeStyleSetMarginPercent(root, YGEdgeStart, 10);

  YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);

  ASSERT_FLOAT_EQ(10, YGNodeLayoutGetMargin(root, YGEdgeLeft));
  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetMargin(root, YGEdgeRight));

  YGNodeCalculateLayout(root, 100, 100, YGDirectionRTL);

  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetMargin(root, YGEdgeLeft));
  ASSERT_FLOAT_EQ(10, YGNodeLayoutGetMargin(root, YGEdgeRight));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, margin_side_overrides_horizontal_and_vertical) {
  const std::array<YGEdge, 6> edges = {
      {YGEdgeTop,
       YGEdgeBottom,
       YGEdgeStart,
       YGEdgeEnd,
       YGEdgeLeft,
       YGEdgeRight}};

  for (float edgeValue = 0; edgeValue < 2; ++edgeValue) {
    for (const auto& edge : edges) {
      YGEdge horizontalOrVertical = edge == YGEdgeTop || edge == YGEdgeBottom
          ? YGEdgeVertical
          : YGEdgeHorizontal;

      YGNodeRef root = YGNodeNew();
      YGNodeStyleSetWidth(root, 100);
      YGNodeStyleSetHeight(root, 100);
      YGNodeStyleSetMargin(root, horizontalOrVertical, 10);
      YGNodeStyleSetMargin(root, edge, edgeValue);

      YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);

      ASSERT_FLOAT_EQ(edgeValue, YGNodeLayoutGetMargin(root, edge));

      YGNodeFreeRecursive(root);
    }
  }
}

TEST(YogaTest, margin_side_overrides_all) {
  const std::array<YGEdge, 6> edges = {
      {YGEdgeTop,
       YGEdgeBottom,
       YGEdgeStart,
       YGEdgeEnd,
       YGEdgeLeft,
       YGEdgeRight}};

  for (float edgeValue = 0; edgeValue < 2; ++edgeValue) {
    for (const auto& edge : edges) {
      YGNodeRef root = YGNodeNew();
      YGNodeStyleSetWidth(root, 100);
      YGNodeStyleSetHeight(root, 100);
      YGNodeStyleSetMargin(root, YGEdgeAll, 10);
      YGNodeStyleSetMargin(root, edge, edgeValue);

      YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);

      ASSERT_FLOAT_EQ(edgeValue, YGNodeLayoutGetMargin(root, edge));

      YGNodeFreeRecursive(root);
    }
  }
}

TEST(YogaTest, margin_horizontal_and_vertical_overrides_all) {
  const std::array<YGEdge, 2> directions = {{YGEdgeHorizontal, YGEdgeVertical}};

  for (float directionValue = 0; directionValue < 2; ++directionValue) {
    for (const auto& direction : directions) {
      YGNodeRef root = YGNodeNew();
      YGNodeStyleSetWidth(root, 100);
      YGNodeStyleSetHeight(root, 100);
      YGNodeStyleSetMargin(root, YGEdgeAll, 10);
      YGNodeStyleSetMargin(root, direction, directionValue);

      YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);

      if (direction == YGEdgeVertical) {
        ASSERT_FLOAT_EQ(directionValue, YGNodeLayoutGetMargin(root, YGEdgeTop));
        ASSERT_FLOAT_EQ(
            directionValue, YGNodeLayoutGetMargin(root, YGEdgeBottom));
      } else {
        ASSERT_FLOAT_EQ(
            directionValue, YGNodeLayoutGetMargin(root, YGEdgeStart));
        ASSERT_FLOAT_EQ(directionValue, YGNodeLayoutGetMargin(root, YGEdgeEnd));
        ASSERT_FLOAT_EQ(
            directionValue, YGNodeLayoutGetMargin(root, YGEdgeLeft));
        ASSERT_FLOAT_EQ(
            directionValue, YGNodeLayoutGetMargin(root, YGEdgeRight));
      }

      YGNodeFreeRecursive(root);
    }
  }
}

static YGSize _measureTextLeaf(
    YGNodeConstRef,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float text = 31;
  float resolvedWidth = text;
  float lines = 1;
  if (widthMode != YGMeasureModeUndefined) {
    const float available = std::max(width, 1.0f);
    resolvedWidth = std::min(text, available);
    lines = std::min(8.0f, std::max(1.0f, std::ceil(text / available)));
    if (widthMode == YGMeasureModeExactly) {
      resolvedWidth = width;
    }
  }
  float resolvedHeight = 3 * lines;
  if (heightMode == YGMeasureModeExactly) {
    resolvedHeight = height;
  } else if (heightMode == YGMeasureModeAtMost) {
    resolvedHeight = std::min(resolvedHeight, height);
  }
  return YGSize{.width = resolvedWidth, .height = resolvedHeight};
}

static void _styleMeasuredMarginChild(YGNodeRef child) {
  YGNodeSetMeasureFunc(child, _measureTextLeaf);
  YGNodeStyleSetAspectRatio(child, 2);
  YGNodeStyleSetMinWidth(child, 17);
  YGNodeStyleSetMarginPercent(child, YGEdgeBottom, 47);
  YGNodeStyleSetMarginAuto(child, YGEdgeEnd);
}

TEST(YogaTest, layout_margin_matches_fresh_after_measure_at_other_owner_width) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 25);
  YGNodeStyleSetMinWidth(root, 20);
  YGNodeStyleSetPaddingPercent(root, YGEdgeAll, 99);
  YGNodeRef child = YGNodeNew();
  _styleMeasuredMarginChild(child);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeInsertChild(root, YGNodeNew(), 0);
  YGNodeCalculateLayout(root, 69, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef freshRoot = YGNodeNew();
  YGNodeStyleSetWidth(freshRoot, 25);
  YGNodeStyleSetMinWidth(freshRoot, 20);
  YGNodeStyleSetPaddingPercent(freshRoot, YGEdgeAll, 99);
  YGNodeRef freshChild = YGNodeNew();
  _styleMeasuredMarginChild(freshChild);
  YGNodeInsertChild(freshRoot, YGNodeNew(), 0);
  YGNodeInsertChild(freshRoot, freshChild, 1);
  YGNodeCalculateLayout(freshRoot, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_FLOAT_EQ(
      YGNodeLayoutGetMargin(freshChild, YGEdgeBottom),
      YGNodeLayoutGetMargin(child, YGEdgeBottom));

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
}

static void _stylePaddedMeasuredChild(YGNodeRef child) {
  YGNodeSetMeasureFunc(child, _measureTextLeaf);
  YGNodeStyleSetAspectRatio(child, 2);
  YGNodeStyleSetMinWidth(child, 17);
  YGNodeStyleSetPaddingPercent(child, YGEdgeBottom, 47);
}

TEST(YogaTest, layout_padding_matches_fresh_after_measure_at_other_owner_width) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 25);
  YGNodeStyleSetMinWidth(root, 20);
  YGNodeStyleSetPaddingPercent(root, YGEdgeAll, 99);
  YGNodeRef child = YGNodeNew();
  _stylePaddedMeasuredChild(child);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeInsertChild(root, YGNodeNew(), 0);
  YGNodeCalculateLayout(root, 69, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef freshRoot = YGNodeNew();
  YGNodeStyleSetWidth(freshRoot, 25);
  YGNodeStyleSetMinWidth(freshRoot, 20);
  YGNodeStyleSetPaddingPercent(freshRoot, YGEdgeAll, 99);
  YGNodeRef freshChild = YGNodeNew();
  _stylePaddedMeasuredChild(freshChild);
  YGNodeInsertChild(freshRoot, YGNodeNew(), 0);
  YGNodeInsertChild(freshRoot, freshChild, 1);
  YGNodeCalculateLayout(freshRoot, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_FLOAT_EQ(
      YGNodeLayoutGetPadding(freshChild, YGEdgeBottom),
      YGNodeLayoutGetPadding(child, YGEdgeBottom));

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
}
