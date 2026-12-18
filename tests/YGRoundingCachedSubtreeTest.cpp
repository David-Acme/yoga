/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

TEST(
    YogaTest,
    rounding_cached_grandchild_matches_fresh_layout_after_ancestor_moves) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0f);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef moved = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(moved, 61.0f);
  YGNodeStyleSetMarginAuto(moved, YGEdgeAll);
  YGNodeInsertChild(root, moved, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef sibling = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, sibling, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef padded = YGNodeNewWithConfig(config);
  YGNodeStyleSetPaddingPercent(padded, YGEdgeAll, 58.0f);
  YGNodeInsertChild(moved, padded, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef last = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, last, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef inner = YGNodeNewWithConfig(config);
  YGNodeInsertChild(padded, inner, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRemoveChild(root, moved);
  YGNodeInsertChild(root, moved, 0);
  YGNodeCalculateLayout(root, YGUndefined, 301.0f, YGDirectionLTR);

  YGNodeRef freshRoot = YGNodeNewWithConfig(config);
  YGNodeRef freshMoved = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(freshMoved, 61.0f);
  YGNodeStyleSetMarginAuto(freshMoved, YGEdgeAll);
  YGNodeRef freshLast = YGNodeNewWithConfig(config);
  YGNodeRef freshSibling = YGNodeNewWithConfig(config);
  YGNodeRef freshPadded = YGNodeNewWithConfig(config);
  YGNodeStyleSetPaddingPercent(freshPadded, YGEdgeAll, 58.0f);
  YGNodeRef freshInner = YGNodeNewWithConfig(config);
  YGNodeInsertChild(freshRoot, freshMoved, 0);
  YGNodeInsertChild(freshRoot, freshLast, 1);
  YGNodeInsertChild(freshRoot, freshSibling, 2);
  YGNodeInsertChild(freshMoved, freshPadded, 0);
  YGNodeInsertChild(freshPadded, freshInner, 0);
  YGNodeCalculateLayout(freshRoot, YGUndefined, 301.0f, YGDirectionLTR);

  const std::pair<YGNodeRef, YGNodeRef> pairs[] = {
      {root, freshRoot},
      {moved, freshMoved},
      {sibling, freshSibling},
      {padded, freshPadded},
      {last, freshLast},
      {inner, freshInner},
  };
  for (const auto& [live, fresh] : pairs) {
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(live), YGNodeLayoutGetLeft(fresh));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(live), YGNodeLayoutGetTop(fresh));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(live), YGNodeLayoutGetWidth(fresh));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(live), YGNodeLayoutGetHeight(fresh));
  }

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
  YGConfigFree(config);
}

TEST(YogaTest, rounding_cached_root_rounds_its_child_when_the_root_moves) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 2.625f);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetPositionPercent(root, YGEdgeVertical, 15.0f);
  YGNodeStyleSetMargin(root, YGEdgeTop, 2.0f);
  YGNodeStyleSetPadding(root, YGEdgeAll, 5.0f);
  YGNodeStyleSetMaxHeight(root, 44.0f);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionRTL);

  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRemoveChild(root, child);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, 328.0f, YGDirectionRTL);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionRTL);

  YGNodeRef freshRoot = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(freshRoot, 44.0f);
  YGNodeStyleSetPositionPercent(freshRoot, YGEdgeVertical, 15.0f);
  YGNodeStyleSetMargin(freshRoot, YGEdgeTop, 2.0f);
  YGNodeStyleSetPadding(freshRoot, YGEdgeAll, 5.0f);
  YGNodeRef freshChild = YGNodeNewWithConfig(config);
  YGNodeInsertChild(freshRoot, freshChild, 0);
  YGNodeCalculateLayout(freshRoot, YGUndefined, YGUndefined, YGDirectionRTL);

  const std::pair<YGNodeRef, YGNodeRef> pairs[] = {
      {root, freshRoot},
      {child, freshChild},
  };
  for (const auto& [live, fresh] : pairs) {
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(live), YGNodeLayoutGetLeft(fresh));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(live), YGNodeLayoutGetTop(fresh));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(live), YGNodeLayoutGetWidth(fresh));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(live), YGNodeLayoutGetHeight(fresh));
  }

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
  YGConfigFree(config);
}
