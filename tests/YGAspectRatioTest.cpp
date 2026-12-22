/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cmath>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

static YGSize _measure(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  return YGSize{
      widthMode == YGMeasureModeExactly ? width : 50,
      heightMode == YGMeasureModeExactly ? height : 50,
  };
}

TEST(YogaTest, aspect_ratio_cross_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_main_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_both_dimensions_defined_row) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 100);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_both_dimensions_defined_column) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 100);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_align_stretch) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_flex_grow) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_flex_shrink) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 150);
  YGNodeStyleSetFlexShrink(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_flex_shrink_2) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeightPercent(root_child0, 100);
  YGNodeStyleSetFlexShrink(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNew();
  YGNodeStyleSetHeightPercent(root_child1, 100);
  YGNodeStyleSetFlexShrink(root_child1, 1);
  YGNodeStyleSetAspectRatio(root_child1, 1);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child1));
  ASSERT_EQ(50, YGNodeLayoutGetTop(root_child1));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child1));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child1));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_basis) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetFlexBasis(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_absolute_layout_width_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetPositionType(root_child0, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(root_child0, YGEdgeLeft, 0);
  YGNodeStyleSetPosition(root_child0, YGEdgeTop, 0);
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_absolute_layout_height_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetPositionType(root_child0, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(root_child0, YGEdgeLeft, 0);
  YGNodeStyleSetPosition(root_child0, YGEdgeTop, 0);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_with_max_cross_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetMaxWidth(root_child0, 40);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(40, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_with_max_main_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetMaxHeight(root_child0, 40);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(40, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(40, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_with_min_cross_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 30);
  YGNodeStyleSetMinWidth(root_child0, 40);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(40, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(30, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_with_min_main_defined) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 30);
  YGNodeStyleSetMinHeight(root_child0, 40);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(40, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(40, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_double_cross) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 2);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_half_cross) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 100);
  YGNodeStyleSetAspectRatio(root_child0, 0.5);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_double_main) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 0.5);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_half_main) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 100);
  YGNodeStyleSetAspectRatio(root_child0, 2);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_with_measure_func) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeSetMeasureFunc(root_child0, _measure);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_width_height_flex_grow_row) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 200);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_width_height_flex_grow_column) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_height_as_flex_basis) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 200);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNew();
  YGNodeStyleSetHeight(root_child1, 100);
  YGNodeStyleSetFlexGrow(root_child1, 1);
  YGNodeStyleSetAspectRatio(root_child1, 1);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(75, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(75, YGNodeLayoutGetHeight(root_child0));

  ASSERT_EQ(75, YGNodeLayoutGetLeft(root_child1));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child1));
  ASSERT_EQ(125, YGNodeLayoutGetWidth(root_child1));
  ASSERT_EQ(125, YGNodeLayoutGetHeight(root_child1));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_width_as_flex_basis) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 200);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNew();
  YGNodeStyleSetWidth(root_child1, 100);
  YGNodeStyleSetFlexGrow(root_child1, 1);
  YGNodeStyleSetAspectRatio(root_child1, 1);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(75, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(75, YGNodeLayoutGetHeight(root_child0));

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child1));
  ASSERT_EQ(75, YGNodeLayoutGetTop(root_child1));
  ASSERT_EQ(125, YGNodeLayoutGetWidth(root_child1));
  ASSERT_EQ(125, YGNodeLayoutGetHeight(root_child1));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_overrides_flex_grow_row) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 0.5);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(200, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_overrides_flex_grow_column) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 2);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(200, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_left_right_absolute) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetPositionType(root_child0, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(root_child0, YGEdgeLeft, 10);
  YGNodeStyleSetPosition(root_child0, YGEdgeTop, 10);
  YGNodeStyleSetPosition(root_child0, YGEdgeRight, 10);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(10, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(10, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(80, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(80, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_top_bottom_absolute) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetPositionType(root_child0, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(root_child0, YGEdgeLeft, 10);
  YGNodeStyleSetPosition(root_child0, YGEdgeTop, 10);
  YGNodeStyleSetPosition(root_child0, YGEdgeBottom, 10);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(10, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(10, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(80, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(80, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_width_overrides_align_stretch_row) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_height_overrides_align_stretch_column) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_allow_child_overflow_parent_size) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetWidth(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 4);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(200, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_defined_main_with_margin) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeStyleSetJustifyContent(root, YGJustifyCenter);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeStyleSetMargin(root_child0, YGEdgeLeft, 10);
  YGNodeStyleSetMargin(root_child0, YGEdgeRight, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_defined_cross_with_margin) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeStyleSetJustifyContent(root, YGJustifyCenter);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeStyleSetMargin(root_child0, YGEdgeLeft, 10);
  YGNodeStyleSetMargin(root_child0, YGEdgeRight, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_defined_cross_with_main_margin) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetAlignItems(root, YGAlignCenter);
  YGNodeStyleSetJustifyContent(root, YGJustifyCenter);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetAspectRatio(root_child0, 1);
  YGNodeStyleSetMargin(root_child0, YGEdgeTop, 10);
  YGNodeStyleSetMargin(root_child0, YGEdgeBottom, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(50, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, aspect_ratio_should_prefer_explicit_height) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetUseWebDefaults(config, true);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root_child0, YGFlexDirectionColumn);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child0_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root_child0_child0, YGFlexDirectionColumn);
  YGNodeStyleSetHeight(root_child0_child0, 100);
  YGNodeStyleSetAspectRatio(root_child0_child0, 2);
  YGNodeInsertChild(root_child0, root_child0_child0, 0);

  YGNodeCalculateLayout(root, 100, 200, YGDirectionLTR);

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(200, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  ASSERT_EQ(200, YGNodeLayoutGetWidth(root_child0_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0_child0));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, aspect_ratio_should_prefer_explicit_width) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetUseWebDefaults(config, true);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root_child0, YGFlexDirectionRow);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child0_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root_child0_child0, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root_child0_child0, 100);
  YGNodeStyleSetAspectRatio(root_child0_child0, 0.5);
  YGNodeInsertChild(root_child0, root_child0_child0, 0);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_EQ(200, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root_child0));

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0_child0));
  ASSERT_EQ(200, YGNodeLayoutGetHeight(root_child0_child0));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, aspect_ratio_should_prefer_flexed_dimension) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetUseWebDefaults(config, true);

  YGNodeRef root = YGNodeNewWithConfig(config);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root_child0, YGFlexDirectionColumn);
  YGNodeStyleSetAspectRatio(root_child0, 2);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child0_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetAspectRatio(root_child0_child0, 4);
  YGNodeStyleSetFlexGrow(root_child0_child0, 1);
  YGNodeInsertChild(root_child0, root_child0_child0, 0);

  YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_EQ(100, YGNodeLayoutGetHeight(root));

  ASSERT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  ASSERT_EQ(200, YGNodeLayoutGetWidth(root_child0_child0));
  ASSERT_EQ(50, YGNodeLayoutGetHeight(root_child0_child0));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, content_box_ratio_follows_item_config) {
  const auto legacy = YGConfigNew();
  const auto conformant = YGConfigNew();
  YGConfigSetErrata(
      conformant,
      static_cast<YGErrata>(
          YGConfigGetErrata(legacy) & ~YGErrataFlexAspectRatioUsesBorderBox));
  const auto root = YGNodeNewWithConfig(legacy);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 200);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  const auto item = YGNodeNewWithConfig(legacy);
  YGNodeStyleSetFlexBasis(item, 20);
  YGNodeStyleSetPaddingPercent(item, YGEdgeTop, 50);
  YGNodeStyleSetPaddingPercent(item, YGEdgeLeft, 10);
  YGNodeStyleSetBoxSizing(item, YGBoxSizingContentBox);
  YGNodeStyleSetAspectRatio(item, 2);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(140, YGNodeLayoutGetWidth(item));

  YGNodeSetConfig(item, conformant);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(item));

  YGNodeSetConfig(item, legacy);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(140, YGNodeLayoutGetWidth(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(conformant);
  YGConfigFree(legacy);
}

TEST(YogaTest, intrinsic_ratio_bound_uses_no_ancestor_height) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  const auto makeRow = [&] {
    const auto row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignFlexStart);
    YGNodeStyleSetWidth(row, 40);

    const auto column = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexBasis(column, 100);
    YGNodeStyleSetFlexShrink(column, 1);
    YGNodeInsertChild(row, column, 0);

    const auto item = YGNodeNewWithConfig(config);
    YGNodeStyleSetHeight(item, 100);
    YGNodeStyleSetMaxHeightPercent(item, 50);
    YGNodeStyleSetAspectRatio(item, 1);
    YGNodeStyleSetBoxSizing(item, YGBoxSizingContentBox);
    YGNodeInsertChild(column, item, 0);
    return row;
  };

  const auto row = makeRow();
  YGNodeCalculateLayout(row, YGUndefined, 100, YGDirectionLTR);
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetWidth(YGNodeGetChild(row, 0)));
  YGNodeCalculateLayout(row, YGUndefined, 200, YGDirectionLTR);
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetWidth(YGNodeGetChild(row, 0)));

  const auto freshRow = makeRow();
  YGNodeCalculateLayout(freshRow, YGUndefined, 200, YGDirectionLTR);
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetWidth(YGNodeGetChild(freshRow, 0)));

  YGNodeFreeRecursive(freshRow);
  YGNodeFreeRecursive(row);
  YGConfigFree(config);
}

TEST(YogaTest, aspect_ratio_stretch_leaves_undefined_cross_space_indefinite) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          YGConfigGetErrata(config) &
          ~YGErrataFlexAspectRatioOverridesCrossSize));
  YGConfigSetPointScaleFactor(config, 0);

  const auto root = YGNodeNewWithConfig(config);
  const auto wrapper = YGNodeNewWithConfig(config);
  const auto firstRow = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(firstRow, YGFlexDirectionRowReverse);
  YGNodeStyleSetMinWidth(firstRow, 75);
  YGNodeStyleSetJustifyContent(firstRow, YGJustifySpaceAround);
  const auto absolute = YGNodeNewWithConfig(config);
  YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
  YGNodeInsertChild(firstRow, absolute, 0);
  YGNodeInsertChild(wrapper, firstRow, 0);
  YGNodeInsertChild(root, wrapper, 0);

  const auto secondRow = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(secondRow, YGFlexDirectionRowReverse);
  const auto padded = YGNodeNewWithConfig(config);
  YGNodeStyleSetPaddingPercent(padded, YGEdgeStart, 300);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetAspectRatio(item, 1.5f);
  YGNodeInsertChild(padded, item, 0);
  YGNodeInsertChild(secondRow, padded, 0);
  YGNodeInsertChild(root, secondRow, 1);

  EXPECT_NO_THROW(
      YGNodeCalculateLayout(root, YGUndefined, 100, YGDirectionRTL));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, aspect_ratio_cross_size_follows_item_config) {
  const auto legacy = YGConfigNew();
  const auto conformant = YGConfigNew();
  YGConfigSetErrata(
      conformant,
      static_cast<YGErrata>(
          YGConfigGetErrata(legacy) &
          ~YGErrataFlexAspectRatioOverridesCrossSize));
  const auto root = YGNodeNewWithConfig(legacy);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  const auto item = YGNodeNewWithConfig(legacy);
  YGNodeStyleSetFlexBasis(item, 45);
  YGNodeStyleSetHeight(item, 40);
  YGNodeStyleSetAspectRatio(item, 2);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(23, YGNodeLayoutGetHeight(item));

  YGNodeSetConfig(item, conformant);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(40, YGNodeLayoutGetHeight(item));

  YGNodeSetConfig(item, legacy);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(23, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(conformant);
  YGConfigFree(legacy);
}

TEST(
    YogaTest,
    aspect_ratio_provides_cross_size_during_loose_percentage_measure) {
  const auto config = YGConfigNew();
  const auto errata = static_cast<YGErrata>(
      YGConfigGetErrata(config) & ~YGErrataFlexAspectRatioOverridesCrossSize);
  YGConfigSetErrata(config, errata);

  const auto column = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxWidth(column, 100);
  YGNodeStyleSetHeight(column, 100);
  YGNodeStyleSetAlignItems(column, YGAlignFlexStart);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidthPercent(item, 50);
  YGNodeStyleSetFlexBasis(item, 20);
  YGNodeStyleSetMinHeight(item, 0);
  YGNodeStyleSetAspectRatio(item, 1);
  YGNodeInsertChild(column, item, 0);
  const auto sibling = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(sibling, 100);
  YGNodeStyleSetHeight(sibling, 10);
  YGNodeInsertChild(column, sibling, 1);

  YGNodeCalculateLayout(column, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(20, YGNodeLayoutGetWidth(item));

  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          errata & ~YGErrataContentSizedPercentWidthUnresolved));
  YGNodeCalculateLayout(column, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(item));

  YGNodeFreeRecursive(column);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    row_stretched_content_box_ratio_item_keeps_cross_margin_with_overrides_errata) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexAspectRatioOverridesCrossSize);
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 200);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, YGBoxSizingContentBox);
  YGNodeStyleSetAspectRatio(item, 2.0f);
  YGNodeStyleSetWidth(item, 100);
  YGNodeStyleSetMargin(item, YGEdgeTop, 5);
  YGNodeStyleSetMargin(item, YGEdgeBottom, 7);
  YGNodeStyleSetPadding(item, YGEdgeTop, 3);
  YGNodeStyleSetPadding(item, YGEdgeBottom, 3);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0, YGNodeLayoutGetLeft(item));
  EXPECT_FLOAT_EQ(5, YGNodeLayoutGetTop(item));
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(56, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    column_stretched_content_box_ratio_item_keeps_cross_margin_with_overrides_errata) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexAspectRatioOverridesCrossSize);
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 200);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, YGBoxSizingContentBox);
  YGNodeStyleSetAspectRatio(item, 0.5f);
  YGNodeStyleSetHeight(item, 100);
  YGNodeStyleSetMargin(item, YGEdgeLeft, 5);
  YGNodeStyleSetMargin(item, YGEdgeRight, 7);
  YGNodeStyleSetPadding(item, YGEdgeLeft, 3);
  YGNodeStyleSetPadding(item, YGEdgeRight, 3);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(5, YGNodeLayoutGetLeft(item));
  EXPECT_FLOAT_EQ(0, YGNodeLayoutGetTop(item));
  EXPECT_FLOAT_EQ(56, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

namespace {

// Lays out a 750px wide, 300px tall root with one stretched border-box item of
// aspect ratio 2 and a 10px start margin, and expects the item size.
void expectStretchedRatioItemSize(
    YGFlexDirection direction,
    YGDirection writingDirection,
    float expectedWidth,
    float expectedHeight) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, direction);
  YGNodeStyleSetWidth(root, 750);
  YGNodeStyleSetHeight(root, 300);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, YGBoxSizingBorderBox);
  YGNodeStyleSetAspectRatio(item, 2.0f);
  YGNodeStyleSetMargin(item, YGEdgeLeft, 10);
  YGNodeStyleSetMargin(item, YGEdgeTop, 10);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, writingDirection);
  EXPECT_FLOAT_EQ(expectedWidth, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(expectedHeight, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

} // namespace

TEST(
    YogaTest,
    column_stretched_border_box_ratio_item_adds_cross_margin_by_default) {
  expectStretchedRatioItemSize(YGFlexDirectionColumn, YGDirectionLTR, 740, 370);
  expectStretchedRatioItemSize(YGFlexDirectionColumn, YGDirectionRTL, 740, 370);
}

TEST(
    YogaTest,
    row_stretched_border_box_ratio_item_adds_cross_margin_by_default) {
  expectStretchedRatioItemSize(YGFlexDirectionRow, YGDirectionLTR, 580, 290);
}

// A margin in percent of the width, in a wrapping row's measure and after the
// row is resized: live and new trees agree.
TEST(YogaTest, stretched_ratio_item_keeps_a_percentage_margin_after_resize) {
  const auto build = [](float width) {
    const auto root = YGNodeNew();
    YGNodeStyleSetWidth(root, width);
    const auto item = YGNodeNew();
    YGNodeStyleSetAspectRatio(item, 2.0f);
    YGNodeStyleSetMarginPercent(item, YGEdgeVertical, 10);
    YGNodeInsertChild(root, item, 0);
    return root;
  };
  const auto live = build(400);
  for (const float width : {400.0f, 200.0f, 1000.0f}) {
    YGNodeStyleSetWidth(live, width);
    YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);
    const auto item = YGNodeGetChild(live, 0);
    EXPECT_FLOAT_EQ(width, YGNodeLayoutGetWidth(item));
    EXPECT_FLOAT_EQ(width / 2, YGNodeLayoutGetHeight(item));
    const auto fresh = build(width);
    YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetHeight(YGNodeGetChild(fresh, 0)),
        YGNodeLayoutGetHeight(item));
    YGNodeFreeRecursive(fresh);
  }
  YGNodeFreeRecursive(live);
}

namespace {

// The same tree with the erratum on top of `errata`: the item's size.
void expectSizeWithDroppedTransfer(
    YGErrata errata,
    YGFlexDirection direction,
    YGBoxSizing boxSizing,
    float expectedWidth,
    float expectedHeight) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          errata | YGErrataFlexAspectRatioTransferDropsSizes));
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, direction);
  YGNodeStyleSetWidth(root, 750);
  YGNodeStyleSetHeight(root, 300);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, boxSizing);
  YGNodeStyleSetAspectRatio(item, 2.0f);
  YGNodeStyleSetMargin(item, YGEdgeLeft, 10);
  YGNodeStyleSetMargin(item, YGEdgeTop, 10);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(expectedWidth, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(expectedHeight, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

} // namespace

TEST(YogaTest, stretched_border_box_ratio_item_drops_its_margin_with_erratum) {
  const auto defaults = YGConfigNew();
  const auto defaultErrata = YGConfigGetErrata(defaults);
  YGConfigFree(defaults);
  for (const auto errata : {defaultErrata, YGErrataClassic}) {
    expectSizeWithDroppedTransfer(
        errata, YGFlexDirectionColumn, YGBoxSizingBorderBox, 720, 360);
    expectSizeWithDroppedTransfer(
        errata, YGFlexDirectionRow, YGBoxSizingBorderBox, 570, 285);
  }
}

// A content-box item whose ratio applies to its content box, with
// FlexAspectRatioUsesBorderBox clear, kept its margin before the erratum
// existed, so the erratum does not take it away.
TEST(YogaTest, stretched_content_box_ratio_item_keeps_margin_with_erratum) {
  expectSizeWithDroppedTransfer(
      YGErrataNone, YGFlexDirectionColumn, YGBoxSizingContentBox, 740, 370);
  expectSizeWithDroppedTransfer(
      YGErrataNone, YGFlexDirectionRow, YGBoxSizingContentBox, 580, 290);
}

TEST(
    YogaTest,
    absolute_aspect_ratio_transfer_past_float_range_respects_max_width) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 400);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
  YGNodeStyleSetHeight(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e37f);
  YGNodeStyleSetMaxWidth(child, 50);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(child));
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetHeight(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    content_box_column_transfer_past_float_range_respects_max_width) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 400);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(child, YGBoxSizingContentBox);
  YGNodeStyleSetHeight(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e37f);
  YGNodeStyleSetMaxWidth(child, 50);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(child));
  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetHeight(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, column_width_transfer_past_float_range_respects_max_height) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 400);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e-37f);
  YGNodeStyleSetMaxHeight(child, 40);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(40, YGNodeLayoutGetHeight(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    default_errata_row_transfer_past_float_range_respects_max_width) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 400);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e37f);
  YGNodeStyleSetMaxWidth(child, 50);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, grid_transfer_past_float_range_respects_max_width) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 400);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeStyleSetJustifyItems(root, YGJustifyFlexStart);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e37f);
  YGNodeStyleSetMaxWidth(child, 50);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, min_content_transfer_past_float_range_respects_max_width) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 400);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  const auto wrapper = YGNodeNewWithConfig(config);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e37f);
  YGNodeStyleSetMaxWidth(child, 50);
  YGNodeInsertChild(wrapper, child, 0);
  YGNodeInsertChild(root, wrapper, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, auto_min_size_transfer_past_float_range_respects_max_width) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 20);
  YGNodeStyleSetHeight(root, 400);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e37f);
  YGNodeStyleSetMaxWidth(child, 50);
  YGNodeStyleSetFlexShrink(child, 1);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(20, YGNodeLayoutGetWidth(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    stretched_content_box_row_transfer_past_float_range_respects_max_height) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexAspectRatioOverridesCrossSize);
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 200);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto child = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(child, YGBoxSizingContentBox);
  YGNodeStyleSetWidth(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e-37f);
  YGNodeStyleSetMaxHeight(child, 40);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(40, YGNodeLayoutGetHeight(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

namespace {
void expectOverflowingRatioItemSize(
    YGFlexDirection direction,
    YGBoxSizing boxSizing,
    float startMargin,
    float expectedWidth,
    float expectedHeight) {
  const auto config = YGConfigNew();
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 750);
  YGNodeStyleSetFlexDirection(root, direction);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, boxSizing);
  YGNodeStyleSetHeight(item, 100);
  YGNodeStyleSetAspectRatio(item, 1e37f);
  YGNodeStyleSetPadding(item, YGEdgeAll, 5);
  YGNodeStyleSetMaxWidth(item, 50);
  YGNodeStyleSetMargin(item, YGEdgeLeft, startMargin);
  YGNodeStyleSetMargin(item, YGEdgeTop, startMargin);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(expectedWidth, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(expectedHeight, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}
} // namespace

TEST(YogaTest, row_border_box_ratio_past_float_range_max_width_without_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionRow, YGBoxSizingBorderBox, 0, 50, 10);
}

TEST(YogaTest, row_border_box_ratio_past_float_range_max_width_with_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionRow, YGBoxSizingBorderBox, 10, 50, 10);
}

TEST(
    YogaTest,
    row_content_box_ratio_past_float_range_max_width_without_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionRow, YGBoxSizingContentBox, 0, 60, 10);
}

TEST(YogaTest, row_content_box_ratio_past_float_range_max_width_with_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionRow, YGBoxSizingContentBox, 10, 60, 10);
}

TEST(
    YogaTest,
    column_border_box_ratio_past_float_range_max_width_without_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionColumn, YGBoxSizingBorderBox, 0, 50, 100);
}

TEST(YogaTest, column_border_box_ratio_past_float_range_max_width_with_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionColumn, YGBoxSizingBorderBox, 10, 50, 100);
}

TEST(
    YogaTest,
    column_content_box_ratio_past_float_range_max_width_without_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionColumn, YGBoxSizingContentBox, 0, 60, 110);
}

TEST(
    YogaTest,
    column_content_box_ratio_past_float_range_max_width_with_margin) {
  expectOverflowingRatioItemSize(
      YGFlexDirectionColumn, YGBoxSizingContentBox, 10, 60, 110);
}

TEST(
    YogaTest,
    row_stretched_ratio_item_past_float_range_keeps_margin_with_erratum) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          YGConfigGetErrata(config) |
          YGErrataFlexAspectRatioTransferDropsSizes));
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 750);
  YGNodeStyleSetHeight(root, 300);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, YGBoxSizingBorderBox);
  YGNodeStyleSetAspectRatio(item, 1e37f);
  YGNodeStyleSetMaxWidth(item, 50);
  YGNodeStyleSetMargin(item, YGEdgeLeft, 10);
  YGNodeStyleSetMargin(item, YGEdgeTop, 10);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

namespace {

// A row item with an aspect ratio past the float range and a definite height,
// in a stretched 300px root. The ratio cannot give the item a width, so the
// definite height stays by default. Classic keeps the old zero size.
void expectOverflowingRatioRowItemSize(
    bool classic,
    float expectedWidth,
    float expectedHeight) {
  const auto config = YGConfigNew();
  if (classic) {
    YGConfigSetErrata(config, YGErrataClassic);
  }
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 300);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  const auto item = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(item, YGBoxSizingBorderBox);
  YGNodeStyleSetAspectRatio(item, 1e37f);
  YGNodeStyleSetHeight(item, 290);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(expectedWidth, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(expectedHeight, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

} // namespace

TEST(YogaTest, row_overflowing_ratio_item_keeps_definite_height_by_default) {
  expectOverflowingRatioRowItemSize(false, 0, 290);
}

TEST(YogaTest, row_overflowing_ratio_item_drops_definite_height_under_classic) {
  expectOverflowingRatioRowItemSize(true, 0, 0);
}

// In a column the same overflow is the item's width. The base layout reported
// it as NaN, which Classic keeps bit for bit.
TEST(
    YogaTest,
    column_overflowing_ratio_item_keeps_undefined_width_under_classic) {
  for (const auto align : {YGAlignStretch, YGAlignFlexStart}) {
    const auto config = YGConfigNew();
    YGConfigSetErrata(config, YGErrataClassic);
    const auto root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 300);
    YGNodeStyleSetHeight(root, 300);
    YGNodeStyleSetAlignItems(root, align);
    const auto item = YGNodeNewWithConfig(config);
    YGNodeStyleSetAspectRatio(item, 1e37f);
    YGNodeStyleSetHeight(item, 290);
    YGNodeInsertChild(root, item, 0);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_TRUE(std::isnan(YGNodeLayoutGetWidth(item)));
    EXPECT_FLOAT_EQ(290, YGNodeLayoutGetHeight(item));

    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// A content-box item kept its margin out of the ratio size before the erratum
