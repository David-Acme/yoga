/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <vector>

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

TEST(
    YogaTest,
    rounding_errata_restores_previous_rounding_of_cached_grandchild) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0f);
  YGConfigSetErrata(
      config, YGConfigGetErrata(config) | YGErrataPixelGridRoundingFeedsLayout);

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

  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(root), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(root), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(root), 61.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(root), 301.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(moved), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(moved), 115.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(moved), 61.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(moved), 71.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(sibling), 301.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(last), 301.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(padded), 71.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(padded), 71.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(inner), 35.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(inner), 35.0f);

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, rounding_errata_restores_previous_rounding_of_cached_root) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 2.625f);
  YGConfigSetErrata(
      config, YGConfigGetErrata(config) | YGErrataPixelGridRoundingFeedsLayout);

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

  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(root), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(root), 1.90476191f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(root), 9.90476227f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(root), 10.2857141f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(child), 4.95238113f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(child), 4.95238113f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(child), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(child), 0.0f);

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

namespace {

std::vector<YGNodeConstRef> clonedNodes;

YGNodeRef recordClone(YGNodeConstRef node, YGNodeConstRef, size_t) {
  clonedNodes.push_back(node);
  return YGNodeClone(node);
}

void expectPublicZero(YGNodeConstRef node) {
  EXPECT_EQ(YGNodeLayoutGetLeft(node), 0.0f);
  EXPECT_EQ(YGNodeLayoutGetTop(node), 0.0f);
  EXPECT_EQ(YGNodeLayoutGetWidth(node), 0.0f);
  EXPECT_EQ(YGNodeLayoutGetHeight(node), 0.0f);
}

// A display: none child of an unscaled node at a fractional position, holding a
// scaled child of its own, is laid out, then laid out again in a cloned tree.
void expectHiddenSubtreeKeptAcrossClone(float hiddenScale) {
  YGConfigRef scaled = YGConfigNew();
  YGConfigRef unscaled = YGConfigNew();
  YGConfigSetPointScaleFactor(unscaled, 0.0f);
  YGConfigSetCloneNodeFunc(scaled, recordClone);
  YGConfigSetCloneNodeFunc(unscaled, recordClone);
  YGConfigRef hiddenConfig = hiddenScale == 0.0f ? unscaled : scaled;

  YGNodeRef root = YGNodeNewWithConfig(unscaled);
  YGNodeRef parent = YGNodeNewWithConfig(unscaled);
  YGNodeStyleSetPositionType(parent, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(parent, YGEdgeLeft, 10.3f);
  YGNodeStyleSetPosition(parent, YGEdgeTop, 20.7f);
  YGNodeStyleSetWidth(parent, 50.0f);
  YGNodeStyleSetHeight(parent, 50.0f);
  YGNodeRef hidden = YGNodeNewWithConfig(hiddenConfig);
  YGNodeStyleSetDisplay(hidden, YGDisplayNone);
  YGNodeRef inner = YGNodeNewWithConfig(scaled);
  YGNodeInsertChild(root, parent, 0);
  YGNodeInsertChild(parent, hidden, 0);
  YGNodeInsertChild(hidden, inner, 0);
  YGNodeCalculateLayout(root, 200.0f, 200.0f, YGDirectionLTR);
  expectPublicZero(hidden);
  expectPublicZero(inner);

  YGNodeRef nextRoot = YGNodeClone(root);
  YGNodeRef nextParent = YGNodeClone(parent);
  YGNodeSwapChild(nextRoot, nextParent, 0);
  YGNodeStyleSetWidth(nextParent, 51.0f);
  clonedNodes.clear();
  YGNodeCalculateLayout(nextRoot, 200.0f, 200.0f, YGDirectionLTR);

  // The hidden child itself is cloned with the other children of its parent,
  // which was laid out again. Its subtree is already zeroed out.
  EXPECT_EQ(clonedNodes, std::vector<YGNodeConstRef>{hidden});
  YGNodeRef nextHidden = YGNodeGetChild(nextParent, 0);
  EXPECT_EQ(YGNodeGetChild(nextHidden, 0), inner);
  expectPublicZero(nextHidden);
  expectPublicZero(inner);

  YGNodeFree(nextHidden);
  YGNodeFree(nextParent);
  YGNodeFree(nextRoot);
  YGNodeFree(inner);
  YGNodeFree(hidden);
  YGNodeFree(parent);
  YGNodeFree(root);
  YGConfigFree(scaled);
  YGConfigFree(unscaled);
}

} // namespace

TEST(YogaTest, rounding_keeps_a_hidden_subtree_of_an_unscaled_node_zeroed) {
  expectHiddenSubtreeKeptAcrossClone(0.0f);
}

TEST(YogaTest, rounding_keeps_a_scaled_hidden_child_of_an_unscaled_node_zeroed) {
  expectHiddenSubtreeKeptAcrossClone(1.0f);
}

TEST(YogaTest, rounding_gives_a_contents_node_of_an_unscaled_node_no_position) {
  YGConfigRef scaled = YGConfigNew();
  YGConfigRef unscaled = YGConfigNew();
  YGConfigSetPointScaleFactor(unscaled, 0.0f);

  YGNodeRef root = YGNodeNewWithConfig(unscaled);
  YGNodeRef parent = YGNodeNewWithConfig(unscaled);
  YGNodeStyleSetPositionType(parent, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(parent, YGEdgeLeft, 10.3f);
  YGNodeStyleSetPosition(parent, YGEdgeTop, 20.7f);
  YGNodeStyleSetWidth(parent, 50.0f);
  YGNodeStyleSetHeight(parent, 50.0f);
  YGNodeRef contents = YGNodeNewWithConfig(scaled);
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeRef child = YGNodeNewWithConfig(scaled);
  YGNodeStyleSetWidth(child, 10.0f);
  YGNodeStyleSetHeight(child, 10.0f);
  YGNodeInsertChild(root, parent, 0);
  YGNodeInsertChild(parent, contents, 0);
  YGNodeInsertChild(contents, child, 0);
  YGNodeCalculateLayout(root, 200.0f, 200.0f, YGDirectionLTR);

  expectPublicZero(contents);
  // The child's box is the parent's: its absolute edge is on its own grid.
  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetLeft(parent) + YGNodeLayoutGetLeft(child), 10.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(parent) + YGNodeLayoutGetTop(child), 21.0f);

  YGNodeFreeRecursive(root);
  YGConfigFree(scaled);
  YGConfigFree(unscaled);
}

TEST(YogaTest, rounding_still_rounds_a_contents_root) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, YGDisplayContents);
  YGNodeStyleSetWidth(root, 10.3f);
  YGNodeStyleSetHeight(root, 10.3f);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(root), 10.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(root), 10.0f);

  YGNodeFree(root);
  YGConfigFree(config);
}
