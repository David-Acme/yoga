/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <initializer_list>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

namespace {

YGNodeRef add(YGNodeRef parent, YGPositionType position) {
  const YGNodeRef node =
      YGNodeNewWithConfig(const_cast<YGConfigRef>(YGNodeGetConfig(parent)));
  YGNodeStyleSetPositionType(node, position);
  YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
  return node;
}

// The left edge of an absolute child of 20 in the middle of a static box, which
// takes 50% of a column as wide as its content of 30, after layouts of the root
// at these widths
float leftAfterLayoutsAt(YGErrata errata, std::initializer_list<float> widths) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, errata);
  YGConfigSetPointScaleFactor(config, 0);
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);

  const YGNodeRef box =
      add(add(root, YGPositionTypeStatic), YGPositionTypeStatic);
  YGNodeStyleSetWidthPercent(box, 50);
  YGNodeStyleSetAlignItems(box, YGAlignCenter);
  const YGNodeRef content = add(box, YGPositionTypeStatic);
  YGNodeStyleSetWidth(content, 30);
  YGNodeStyleSetHeight(content, 5);
  const YGNodeRef badge = add(box, YGPositionTypeAbsolute);
  YGNodeStyleSetWidth(badge, 20);
  YGNodeStyleSetHeight(badge, 16);

  for (const float width : widths) {
    YGNodeCalculateLayout(root, width, YGUndefined, YGDirectionLTR);
  }
  const float left = YGNodeLayoutGetLeft(badge);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return left;
}

} // namespace

// A resize measures the column again, and with it the box, at 30. The layout of
// the column then comes from the cache, with the box at 15
TEST(YogaTest, resize_keeps_the_static_position_of_an_absolute_child) {
  for (const YGErrata errata :
       {YGErrataNone, YGErrata(8184), YGErrataClassic}) {
    EXPECT_FLOAT_EQ(-2.5f, leftAfterLayoutsAt(errata, {160})) << errata;
    EXPECT_FLOAT_EQ(-2.5f, leftAfterLayoutsAt(errata, {120, 160})) << errata;
  }
}

// The first child has a baseline function and a padding that its measurement
// changes, which takes the layouts of its owners out of their caches
TEST(YogaTest, static_position_after_a_sibling_that_drops_cached_layouts) {
  for (const YGErrata errata :
       {YGErrataNone, YGErrata(8184), YGErrataClassic}) {
    const YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    const YGNodeRef root = YGNodeNewWithConfig(config);
    const YGNodeRef box = add(root, YGPositionTypeStatic);
    YGNodeStyleSetWidth(box, 100);
    YGNodeStyleSetHeight(box, 50);
    YGNodeStyleSetAlignItems(box, YGAlignCenter);
    const YGNodeRef first = add(box, YGPositionTypeAbsolute);
    YGNodeStyleSetPaddingPercent(first, YGEdgeLeft, 10);
    YGNodeSetBaselineFunc(
        first, [](YGNodeConstRef, float, float) { return 0.0f; });
    const YGNodeRef second = add(box, YGPositionTypeAbsolute);
    YGNodeStyleSetWidth(second, 20);

    YGNodeCalculateLayout(root, 200, 200, YGDirectionLTR);
    EXPECT_FLOAT_EQ(40, YGNodeLayoutGetLeft(second)) << errata;
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}
