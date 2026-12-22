/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

namespace {

struct Leaf {
  float width;
  float height;
};

YGSize
measureLeaf(YGNodeConstRef node, float, YGMeasureMode, float, YGMeasureMode) {
  const auto* leaf = static_cast<const Leaf*>(YGNodeGetContext(node));
  return YGSize{leaf->width, leaf->height};
}

YGNodeRef newLeaf(
    YGConfigRef config,
    std::deque<Leaf>& leaves,
    float width,
    float height) {
  const auto node = YGNodeNewWithConfig(config);
  YGNodeSetMeasureFunc(node, measureLeaf);
  YGNodeSetContext(node, &leaves.emplace_back(Leaf{width, height}));
  return node;
}

YGNodeRef newRoot(YGConfigRef config, float width) {
  const auto root = YGNodeNewWithConfig(config);
  if (width >= 0.0F) {
    YGNodeStyleSetWidth(root, width);
  }
  return root;
}

struct Row {
  YGNodeRef root;
  YGNodeRef child;
  YGNodeRef sibling;
};

Row buildRow(
    YGConfigRef config,
    std::deque<Leaf>& leaves,
    float marginLeftPercent,
    float paddingLeftPercent,
    float rootWidth) {
  const auto root = newRoot(config, rootWidth);
  const auto child = newLeaf(config, leaves, 30.0F, 20.0F);
  YGNodeStyleSetMarginPercent(child, YGEdgeLeft, marginLeftPercent);
  YGNodeStyleSetPaddingPercent(child, YGEdgeLeft, paddingLeftPercent);
  const auto sibling = newLeaf(config, leaves, 40.0F, 20.0F);
  YGNodeInsertChild(root, child, 0);
  YGNodeInsertChild(root, sibling, 1);
  return Row{root, child, sibling};
}

std::array<float, 16> layoutOf(YGNodeRef node) {
  return {
      YGNodeLayoutGetMargin(node, YGEdgeLeft),
      YGNodeLayoutGetMargin(node, YGEdgeTop),
      YGNodeLayoutGetMargin(node, YGEdgeRight),
      YGNodeLayoutGetMargin(node, YGEdgeBottom),
      YGNodeLayoutGetPadding(node, YGEdgeLeft),
      YGNodeLayoutGetPadding(node, YGEdgeTop),
      YGNodeLayoutGetPadding(node, YGEdgeRight),
      YGNodeLayoutGetPadding(node, YGEdgeBottom),
      YGNodeLayoutGetBorder(node, YGEdgeLeft),
      YGNodeLayoutGetBorder(node, YGEdgeTop),
      YGNodeLayoutGetBorder(node, YGEdgeRight),
      YGNodeLayoutGetBorder(node, YGEdgeBottom),
      YGNodeLayoutGetWidth(node),
      YGNodeLayoutGetHeight(node),
      YGNodeLayoutGetLeft(node),
      YGNodeLayoutGetTop(node),
  };
}

void expectSameLayout(YGNodeRef live, YGNodeRef fresh) {
  const auto actual = layoutOf(live);
  const auto expected = layoutOf(fresh);
  for (std::size_t i = 0; i < actual.size(); ++i) {
    EXPECT_EQ(
        std::bit_cast<uint32_t>(actual[i]),
        std::bit_cast<uint32_t>(expected[i]))
        << "layout index " << i;
  }
}

YGConfigRef newConfig() {
  const auto config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  return config;
}

// Its min-content width is 40 plus the start padding and border that the
// callback reads, and its max-content width is 100.
YGSize measureByStartEdges(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float,
    YGMeasureMode) {
  const bool minContent = widthMode == YGMeasureModeAtMost && width == 0.0F;
  const float edges = YGNodeLayoutGetPadding(node, YGEdgeStart) +
      YGNodeLayoutGetBorder(node, YGEdgeStart);
  return YGSize{minContent ? 40.0F + edges : 100.0F, 10.0F};
}

// A row of 120 whose two leaves shrink down to their min-content widths.
YGNodeRef
newProbedRow(YGConfigRef config, YGEdge edge, float padding, float border) {
  const auto root = newRoot(config, 120.0F);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  for (std::size_t i = 0; i < 2; ++i) {
    const auto text = YGNodeNewWithConfig(config);
    YGNodeStyleSetPadding(text, edge, padding);
    YGNodeStyleSetBorder(text, edge, border);
    YGNodeStyleSetFlexBasis(text, i == 0 ? 100.0F : 300.0F);
    YGNodeStyleSetFlexShrink(text, 1.0F);
    YGNodeSetMeasureFunc(text, measureByStartEdges);
    YGNodeInsertChild(root, text, i);
  }
  return root;
}

// Lays out a row with one set of edges, gives it another, and compares it with
// a row built with the second set.
void expectProbeFollowsStyle(
    float padding,
    float border,
    float nextPadding,
    float nextBorder) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  const auto live = newProbedRow(config, YGEdgeLeft, padding, border);
  YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);
  for (std::size_t i = 0; i < 2; ++i) {
    const auto text = YGNodeGetChild(live, i);
    YGNodeStyleSetPadding(text, YGEdgeLeft, nextPadding);
    YGNodeStyleSetBorder(text, YGEdgeLeft, nextBorder);
  }
  YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);

  const auto fresh = newProbedRow(config, YGEdgeLeft, nextPadding, nextBorder);
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  for (std::size_t i = 0; i < 2; ++i) {
    expectSameLayout(YGNodeGetChild(live, i), YGNodeGetChild(fresh, i));
  }
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
  YGConfigFree(config);
}

float paddingTopBaseline(YGNodeConstRef node, float, float) {
  return YGNodeLayoutGetPadding(node, YGEdgeTop);
}

} // namespace

TEST(YogaTest, edge_stamp_first_layout_writes_percent_edges) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto row = buildRow(config, leaves, 10.0F, 20.0F, 300.0F);
  YGNodeCalculateLayout(row.root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetMargin(row.child, YGEdgeLeft), 30.0F);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetPadding(row.child, YGEdgeLeft), 60.0F);
  YGNodeFreeRecursive(row.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_margin_style_change_after_layout_matches_fresh) {
  for (const auto direction : {YGDirectionLTR, YGDirectionRTL}) {
    const auto config = newConfig();
    std::deque<Leaf> leaves;
    const auto live = buildRow(config, leaves, 10.0F, 0.0F, 300.0F);
    YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, direction);
    YGNodeStyleSetMarginPercent(live.child, YGEdgeLeft, 20.0F);
    YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, direction);

    std::deque<Leaf> freshLeaves;
    const auto fresh = buildRow(config, freshLeaves, 20.0F, 0.0F, 300.0F);
    YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, direction);

    expectSameLayout(live.child, fresh.child);
    expectSameLayout(live.sibling, fresh.sibling);
    YGNodeFreeRecursive(live.root);
    YGNodeFreeRecursive(fresh.root);
    YGConfigFree(config);
  }
}

TEST(YogaTest, edge_stamp_padding_style_change_after_layout_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 0.0F, 10.0F, 300.0F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetPaddingPercent(live.child, YGEdgeLeft, 25.0F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 0.0F, 25.0F, 300.0F);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_copy_style_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 10.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);

  const auto source = buildRow(config, leaves, 20.0F, 0.0F, 300.0F);
  YGNodeCopyStyle(live.child, source.child);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 20.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  YGNodeFreeRecursive(source.root);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_clone_after_style_change_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 10.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetMarginPercent(live.child, YGEdgeLeft, 20.0F);
  const auto clone = YGNodeClone(live.child);

  const auto target = newRoot(config, 300.0F);
  YGNodeInsertChild(target, clone, 0);
  YGNodeCalculateLayout(target, YGUndefined, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 20.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(clone, fresh.child);
  YGNodeFreeRecursive(target);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_reset_and_reattach_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 10.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(live.root, live.child);
  YGNodeReset(live.child);
  YGNodeSetMeasureFunc(live.child, measureLeaf);
  YGNodeSetContext(live.child, &leaves.emplace_back(Leaf{30.0F, 20.0F}));
  YGNodeStyleSetMarginPercent(live.child, YGEdgeLeft, 20.0F);

  const auto target = newRoot(config, 300.0F);
  YGNodeInsertChild(target, live.child, 0);
  YGNodeCalculateLayout(target, YGUndefined, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 20.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  YGNodeFreeRecursive(target);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_display_none_round_trip_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 10.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(live.child, YGDisplayNone);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(live.child, YGDisplayFlex);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 10.0F, 0.0F, 300.0F);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_owner_within_tolerance_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 85.0F, 0.0F, -1.0F);
  YGNodeCalculateLayout(live.root, 56.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetJustifyContent(live.root, YGJustifyCenter);
  YGNodeCalculateLayout(live.root, 56.0000076F, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 85.0F, 0.0F, -1.0F);
  YGNodeStyleSetJustifyContent(fresh.root, YGJustifyCenter);
  YGNodeCalculateLayout(fresh.root, 56.0000076F, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_errata_change_after_layout_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 10.0F, 20.0F, 300.0F);
  YGNodeStyleSetPadding(live.root, YGEdgeLeft, 40.0F);
  YGNodeStyleSetPositionType(live.child, YGPositionTypeAbsolute);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  const auto leftBefore = YGNodeLayoutGetLeft(live.child);
  YGConfigSetErrata(
      config, YGErrataAbsolutePositionWithoutInsetsExcludesPadding);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_NE(leftBefore, YGNodeLayoutGetLeft(live.child));

  const auto freshConfig = newConfig();
  YGConfigSetErrata(
      freshConfig, YGErrataAbsolutePositionWithoutInsetsExcludesPadding);
  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(freshConfig, freshLeaves, 10.0F, 20.0F, 300.0F);
  YGNodeStyleSetPadding(fresh.root, YGEdgeLeft, 40.0F);
  YGNodeStyleSetPositionType(fresh.child, YGPositionTypeAbsolute);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  expectSameLayout(live.sibling, fresh.sibling);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
  YGConfigFree(freshConfig);
}

TEST(YogaTest, edge_stamp_point_scale_change_after_layout_matches_fresh) {
  const auto makeRow = [](YGConfigRef cfg, std::deque<Leaf>& ls) {
    const auto root = newRoot(cfg, 50.0F);
    YGNodeStyleSetHeight(root, 50.0F);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    const auto child = newLeaf(cfg, ls, 30.0F, 20.0F);
    YGNodeStyleSetFlexGrow(child, 1.0F);
    YGNodeStyleSetMarginPercent(child, YGEdgeLeft, 10.0F);
    const auto sibling = newLeaf(cfg, ls, 40.0F, 20.0F);
    YGNodeStyleSetFlexGrow(sibling, 1.0F);
    YGNodeInsertChild(root, child, 0);
    YGNodeInsertChild(root, sibling, 1);
    return Row{root, child, sibling};
  };

  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = makeRow(config, leaves);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  const auto siblingLeftBefore = YGNodeLayoutGetLeft(live.sibling);
  YGConfigSetPointScaleFactor(config, 1.5F);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_NE(siblingLeftBefore, YGNodeLayoutGetLeft(live.sibling));

  const auto freshConfig = newConfig();
  YGConfigSetPointScaleFactor(freshConfig, 1.5F);
  std::deque<Leaf> freshLeaves;
  const auto fresh = makeRow(freshConfig, freshLeaves);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  expectSameLayout(live.sibling, fresh.sibling);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
  YGConfigFree(freshConfig);
}

TEST(YogaTest, edge_stamp_owner_direction_change_matches_fresh) {
  const auto makeRow = [](YGConfigRef cfg, std::deque<Leaf>& ls) {
    const auto root = newRoot(cfg, 300.0F);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    const auto child = newLeaf(cfg, ls, 30.0F, 20.0F);
    YGNodeStyleSetFlexGrow(child, 1.0F);
    YGNodeStyleSetMarginPercent(child, YGEdgeStart, 10.0F);
    YGNodeStyleSetPaddingPercent(child, YGEdgeStart, 20.0F);
    const auto sibling = newLeaf(cfg, ls, 40.0F, 20.0F);
    YGNodeStyleSetFlexGrow(sibling, 1.0F);
    YGNodeInsertChild(root, child, 0);
    YGNodeInsertChild(root, sibling, 1);
    return Row{root, child, sibling};
  };

  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = makeRow(config, leaves);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionRTL);

  std::deque<Leaf> freshLeaves;
  const auto fresh = makeRow(config, freshLeaves);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionRTL);

  expectSameLayout(live.child, fresh.child);
  expectSameLayout(live.sibling, fresh.sibling);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    edge_stamp_percent_margin_added_then_owner_within_tolerance_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 0.0F, 0.0F, -1.0F);
  YGNodeCalculateLayout(live.root, 56.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetMarginPercent(live.child, YGEdgeLeft, 85.0F);
  YGNodeCalculateLayout(live.root, 56.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetJustifyContent(live.root, YGJustifyCenter);
  YGNodeCalculateLayout(live.root, 56.0000076F, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 85.0F, 0.0F, -1.0F);
  YGNodeStyleSetJustifyContent(fresh.root, YGJustifyCenter);
  YGNodeCalculateLayout(fresh.root, 56.0000076F, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  expectSameLayout(live.sibling, fresh.sibling);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    edge_stamp_percent_margin_removed_then_owner_within_tolerance_matches_fresh) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = buildRow(config, leaves, 85.0F, 0.0F, -1.0F);
  YGNodeCalculateLayout(live.root, 56.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetMargin(live.child, YGEdgeLeft, 10.0F);
  YGNodeCalculateLayout(live.root, 56.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetJustifyContent(live.root, YGJustifyCenter);
  YGNodeCalculateLayout(live.root, 56.0000076F, YGUndefined, YGDirectionLTR);

  std::deque<Leaf> freshLeaves;
  const auto fresh = buildRow(config, freshLeaves, 0.0F, 0.0F, -1.0F);
  YGNodeStyleSetMargin(fresh.child, YGEdgeLeft, 10.0F);
  YGNodeStyleSetJustifyContent(fresh.root, YGJustifyCenter);
  YGNodeCalculateLayout(fresh.root, 56.0000076F, YGUndefined, YGDirectionLTR);

  expectSameLayout(live.child, fresh.child);
  expectSameLayout(live.sibling, fresh.sibling);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_logical_edge_direction_flip_matches_fresh) {
  const auto makeRow = [](YGConfigRef cfg, std::deque<Leaf>& ls) {
    const auto root = newRoot(cfg, 300.0F);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    const auto child = newLeaf(cfg, ls, 30.0F, 20.0F);
    YGNodeStyleSetFlexGrow(child, 1.0F);
    YGNodeStyleSetMargin(child, YGEdgeStart, 10.0F);
    YGNodeStyleSetPadding(child, YGEdgeStart, 20.0F);
    const auto sibling = newLeaf(cfg, ls, 40.0F, 20.0F);
    YGNodeStyleSetFlexGrow(sibling, 1.0F);
    YGNodeInsertChild(root, child, 0);
    YGNodeInsertChild(root, sibling, 1);
    return Row{root, child, sibling};
  };

  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto live = makeRow(config, leaves);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(live.root, YGUndefined, YGUndefined, YGDirectionRTL);

  std::deque<Leaf> freshLeaves;
  const auto fresh = makeRow(config, freshLeaves);
  YGNodeCalculateLayout(fresh.root, YGUndefined, YGUndefined, YGDirectionRTL);

  expectSameLayout(live.child, fresh.child);
  expectSameLayout(live.sibling, fresh.sibling);
  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
  YGConfigFree(config);
}

// The row measures the container at the row's own width, and then answers its
// layout from the cache, at the 60 that the sibling leaves it both times.
TEST(YogaTest, edge_stamp_measure_pass_keeps_the_laid_out_margin) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto build = [&](float rootWidth, float siblingWidth) {
    const auto root = newRoot(config, rootWidth);
    YGNodeStyleSetHeight(root, 50.0F);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    const auto container = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexShrink(container, 1.0F);
    const auto child = newLeaf(config, leaves, 80.0F, 20.0F);
    YGNodeStyleSetMarginPercent(child, YGEdgeAll, 10.0F);
    YGNodeInsertChild(container, child, 0);
    YGNodeInsertChild(root, container, 0);
    const auto sibling = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(sibling, siblingWidth);
    YGNodeInsertChild(root, sibling, 1);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    return root;
  };

  const auto live = build(100.0F, 40.0F);
  const auto child = YGNodeGetChild(YGNodeGetChild(live, 0), 0);
  EXPECT_EQ(YGNodeLayoutGetMargin(child, YGEdgeLeft), 6.0F);
  YGNodeStyleSetWidth(live, 120.0F);
  YGNodeStyleSetWidth(YGNodeGetChild(live, 1), 60.0F);
  YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);

  const auto fresh = build(120.0F, 60.0F);
  EXPECT_EQ(YGNodeLayoutGetMargin(child, YGEdgeLeft), 6.0F);
  expectSameLayout(child, YGNodeGetChild(YGNodeGetChild(fresh, 0), 0));

  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
  YGConfigFree(config);
}

// A hit writes the edges again when the entry says that the style had owner
// dependent ones when it was stored. A style that gains them later has to drop
// the entries stored without them
TEST(YogaTest, edge_stamp_gained_margin_is_written_again_on_a_hit) {
  for (const bool copiesStyle : {false, true}) {
    const auto config = newConfig();
    std::deque<Leaf> leaves;
    const auto donor = newLeaf(config, leaves, 80.0F, 20.0F);
    YGNodeStyleSetMarginPercent(donor, YGEdgeAll, 10.0F);

    const auto root = newRoot(config, 100.0F);
    YGNodeStyleSetHeight(root, 50.0F);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    const auto container = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexShrink(container, 1.0F);
    const auto child = newLeaf(config, leaves, 80.0F, 20.0F);
    YGNodeInsertChild(container, child, 0);
    YGNodeInsertChild(root, container, 0);
    const auto sibling = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(sibling, 40.0F);
    YGNodeInsertChild(root, sibling, 1);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    if (copiesStyle) {
      YGNodeCopyStyle(child, donor);
    } else {
      YGNodeStyleSetMarginPercent(child, YGEdgeAll, 10.0F);
    }
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_EQ(YGNodeLayoutGetMargin(child, YGEdgeLeft), 6.0F);

    // A measure pass of the container at another width writes other edges
    YGNodeStyleSetWidth(root, 120.0F);
    YGNodeStyleSetWidth(sibling, 60.0F);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_EQ(YGNodeLayoutGetMargin(child, YGEdgeLeft), 6.0F);

    YGNodeFree(donor);
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

TEST(YogaTest, edge_stamp_baseline_callback_reads_padding_in_measure_pass) {
  const auto root = YGNodeNew();
  YGNodeStyleSetWidth(root, 200.0F);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  const auto row = YGNodeNew();
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(row, YGAlignBaseline);
  YGNodeStyleSetWidth(row, 200.0F);
  const auto text = YGNodeNew();
  YGNodeStyleSetPaddingPercent(text, YGEdgeTop, 10.0F);
  YGNodeStyleSetHeight(text, 30.0F);
  YGNodeStyleSetWidth(text, 10.0F);
  YGNodeSetBaselineFunc(text, [](YGNodeConstRef node, float, float) {
    return YGNodeLayoutGetPadding(node, YGEdgeTop) + 5.0F;
  });
  const auto box = YGNodeNew();
  YGNodeStyleSetHeight(box, 30.0F);
  YGNodeStyleSetWidth(box, 10.0F);
  YGNodeInsertChild(row, text, 0);
  YGNodeInsertChild(row, box, 1);
  YGNodeInsertChild(root, row, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(row), 35.0F);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, edge_stamp_measure_callback_reads_padding_in_every_call) {
  static std::vector<float> seen;
  static bool probedMinContent = false;
  seen.clear();
  probedMinContent = false;
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 120.0F);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  for (std::size_t i = 0; i < 2; ++i) {
    const auto text = YGNodeNewWithConfig(config);
    YGNodeStyleSetPaddingPercent(text, YGEdgeTop, 10.0F);
    YGNodeStyleSetFlexShrink(text, 1.0F);
    YGNodeSetMeasureFunc(
        text,
        [](YGNodeConstRef node,
           float width,
           YGMeasureMode widthMode,
           float,
           YGMeasureMode) {
          seen.push_back(YGNodeLayoutGetPadding(node, YGEdgeTop));
          const bool minContent =
              widthMode == YGMeasureModeAtMost && width == 0.0F;
          probedMinContent = probedMinContent || minContent;
          return YGSize{minContent ? 40.0F : 100.0F, 10.0F};
        });
    YGNodeInsertChild(root, text, i);
  }
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(probedMinContent);
  for (const float padding : seen) {
    EXPECT_FLOAT_EQ(padding, 12.0F);
  }
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// The automatic minimum size of the row probes the leaf under another owner
// width after the leaf's last layout, which the row keeps from its cache.
TEST(YogaTest, edge_stamp_min_content_probe_keeps_the_laid_out_padding) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  const auto root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 40.0F);
  YGNodeStyleSetPaddingPercent(root, YGEdgeAll, 40.0F);
  const auto row = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetWidth(row, 200.0F);
  YGNodeStyleSetHeight(row, 10.0F);
  YGNodeStyleSetFlexShrink(row, 1.0F);
  const auto text = YGNodeNewWithConfig(config);
  YGNodeStyleSetPaddingPercent(text, YGEdgeAll, 10.0F);
  YGNodeSetMeasureFunc(
      text,
      [](YGNodeConstRef,
         float width,
         YGMeasureMode widthMode,
         float,
         YGMeasureMode) {
        const float taken = widthMode == YGMeasureModeUndefined ? 90.0F
            : widthMode == YGMeasureModeExactly
            ? width
            : std::fmin(90.0F, std::fmax(30.0F, width));
        return YGSize{taken, taken < 60.0F ? 30.0F : 10.0F};
      });
  YGNodeInsertChild(row, text, 0);
  YGNodeInsertChild(root, row, 0);

  YGNodeCalculateLayout(root, 25.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetHeight(root, 10.0F);
  YGNodeCalculateLayout(root, 100.0F, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(YGNodeLayoutGetPadding(text, YGEdgeLeft), 20.0F);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_min_content_probe_reads_fixed_edges_first_layout) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  for (const auto& [direction, edge] :
       {std::pair{YGDirectionLTR, YGEdgeLeft},
        std::pair{YGDirectionRTL, YGEdgeStart}}) {
    const auto root = newProbedRow(config, edge, 20.0F, YGUndefined);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, direction);
    EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(YGNodeGetChild(root, 0)), 80.0F);
    EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(YGNodeGetChild(root, 1)), 80.0F);
    YGNodeFreeRecursive(root);
  }
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_min_content_probe_follows_a_padding_change) {
  expectProbeFollowsStyle(10.0F, YGUndefined, 20.0F, YGUndefined);
}

TEST(YogaTest, edge_stamp_min_content_probe_follows_a_border_change) {
  expectProbeFollowsStyle(YGUndefined, 10.0F, YGUndefined, 20.0F);
}

TEST(YogaTest, edge_stamp_min_content_probe_follows_a_removed_padding) {
  expectProbeFollowsStyle(20.0F, YGUndefined, YGUndefined, YGUndefined);
}

// The row is measured again after its sibling changed, and the baseline leaf is
// answered from the measurement it kept from the first width.
TEST(
    YogaTest,
    edge_stamp_baseline_callback_reads_padding_after_cached_measure) {
  const auto build = [](float siblingHeight) {
    const auto root = YGNodeNew();
    const auto row = YGNodeNew();
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignBaseline);
    const auto text = YGNodeNew();
    YGNodeStyleSetWidth(text, 40.0F);
    YGNodeStyleSetHeight(text, 100.0F);
    YGNodeStyleSetPaddingPercent(text, YGEdgeTop, 10.0F);
    YGNodeSetBaselineFunc(text, [](YGNodeConstRef node, float, float) {
      return YGNodeLayoutGetPadding(node, YGEdgeTop);
    });
    const auto box = YGNodeNew();
    YGNodeStyleSetWidth(box, 10.0F);
    YGNodeStyleSetHeight(box, siblingHeight);
    YGNodeInsertChild(row, text, 0);
    YGNodeInsertChild(row, box, 1);
    YGNodeInsertChild(root, row, 0);
    return root;
  };
  const auto live = build(50.0F);
  YGNodeCalculateLayout(live, 100.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(live, 200.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetHeight(YGNodeGetChild(YGNodeGetChild(live, 0), 1), 60.0F);
  YGNodeCalculateLayout(live, 100.0F, YGUndefined, YGDirectionLTR);

  const auto fresh = build(60.0F);
  YGNodeCalculateLayout(fresh, 100.0F, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(YGNodeGetChild(fresh, 0)), 150.0F);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(YGNodeGetChild(live, 0)), 150.0F);
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

// The child lays out right to left under a left to right owner, and is answered
// from its cache when its sibling changes.
TEST(YogaTest, edge_stamp_cached_child_keeps_its_own_direction) {
  const auto config = newConfig();
  std::deque<Leaf> leaves;
  const auto root = newRoot(config, 200.0F);
  const auto child = newLeaf(config, leaves, 30.0F, 20.0F);
  YGNodeStyleSetDirection(child, YGDirectionRTL);
  YGNodeStyleSetMarginPercent(child, YGEdgeStart, 10.0F);
  const auto sibling = newLeaf(config, leaves, 40.0F, 20.0F);
  YGNodeStyleSetHeight(sibling, 20.0F);
  YGNodeInsertChild(root, child, 0);
  YGNodeInsertChild(root, sibling, 1);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetHeight(sibling, 30.0F);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(YGNodeLayoutGetMargin(child, YGEdgeRight), 20.0F);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetMargin(child, YGEdgeLeft), 0.0F);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// The second call measures the baseline leaf at another width and then answers
// the box two levels above it from its layout cache.
TEST(YogaTest, edge_stamp_baseline_node_empties_the_cache_of_every_owner) {
  const auto build = [] {
    const auto root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetMarginPercent(root, YGEdgeAll, 30.0F);
    YGNodeStyleSetFlexGrow(root, 1.0F);
    const auto outer = YGNodeNew();
    const auto box = YGNodeNew();
    YGNodeStyleSetWidth(box, 40.0F);
    YGNodeStyleSetPaddingPercent(box, YGEdgeAll, 30.0F);
    const auto text = YGNodeNew();
    YGNodeStyleSetFlexDirection(text, YGFlexDirectionRow);
    YGNodeStyleSetPaddingPercent(text, YGEdgeAll, 40.0F);
    YGNodeSetBaselineFunc(text, paddingTopBaseline);
    YGNodeInsertChild(box, text, 0);
    YGNodeInsertChild(outer, box, 0);
    YGNodeInsertChild(root, outer, 0);
    return root;
  };
  const auto live = build();
  YGNodeCalculateLayout(live, 69.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(live, 25.0F, YGUndefined, YGDirectionLTR);
  const auto fresh = build();
  YGNodeCalculateLayout(fresh, 25.0F, YGUndefined, YGDirectionLTR);

  const auto liveBox = YGNodeGetChild(YGNodeGetChild(live, 0), 0);
  const auto freshBox = YGNodeGetChild(YGNodeGetChild(fresh, 0), 0);
  expectSameLayout(liveBox, freshBox);
  expectSameLayout(YGNodeGetChild(liveBox, 0), YGNodeGetChild(freshBox, 0));
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

// A measurement answered from the cache changes the leaf's padding, and the
// boxes above it are then answered from their layout cache.
TEST(YogaTest, edge_stamp_cached_measure_of_baseline_node_empties_owner_cache) {
  const auto build = [](float height) {
    const auto root = YGNodeNew();
    YGNodeStyleSetAlignItems(root, YGAlignBaseline);
    YGNodeStyleSetMarginPercent(root, YGEdgeAll, 20.0F);
    YGNodeStyleSetWidth(root, 40.0F);
    YGNodeStyleSetHeight(root, height);
    const auto box = YGNodeNew();
    YGNodeStyleSetPaddingPercent(box, YGEdgeAll, 10.0F);
    const auto row = YGNodeNew();
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignBaseline);
    const auto text = YGNodeNew();
    YGNodeStyleSetWidth(text, 69.0F);
    YGNodeStyleSetHeight(text, 10.0F);
    YGNodeStyleSetPaddingPercent(text, YGEdgeAll, 20.0F);
    YGNodeSetBaselineFunc(text, paddingTopBaseline);
    YGNodeInsertChild(row, text, 0);
    YGNodeInsertChild(box, row, 0);
    YGNodeInsertChild(root, box, 0);
    return root;
  };
  const auto live = build(25.0F);
  YGNodeCalculateLayout(live, 69.0F, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetHeight(live, 40.0F);
  YGNodeCalculateLayout(live, 10.0F, YGUndefined, YGDirectionLTR);
  const auto fresh = build(40.0F);
  YGNodeCalculateLayout(fresh, 10.0F, YGUndefined, YGDirectionLTR);

  const auto text = [](YGNodeRef root) {
    return YGNodeGetChild(YGNodeGetChild(YGNodeGetChild(root, 0), 0), 0);
  };
  expectSameLayout(text(live), text(fresh));
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

// The min-content walk also reaches a display: contents node. The second call
// probes it again and answers its parent from the layout cache, so no visit
// would write its layout again.
TEST(YogaTest, edge_stamp_min_content_probe_leaves_a_contents_node_zeroed) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  std::deque<Leaf> leaves;
  const auto root = newRoot(config, 20.0F);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  const auto box = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(box, 300.0F);
  YGNodeStyleSetFlexShrink(box, 1.0F);
  const auto text = newLeaf(config, leaves, 30.0F, 20.0F);
  YGNodeStyleSetDisplay(text, YGDisplayContents);
  YGNodeStyleSetBorder(text, YGEdgeLeft, 1.0F);
  YGNodeInsertChild(box, text, 0);
  // A percentage padding below the box makes a new owner width walk it again.
  const auto sibling = newLeaf(config, leaves, 30.0F, 20.0F);
  YGNodeStyleSetPaddingPercent(sibling, YGEdgeTop, 10.0F);
  YGNodeInsertChild(box, sibling, 1);
  YGNodeInsertChild(root, box, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(root, 25.0F);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(YGNodeLayoutGetBorder(text, YGEdgeLeft), 0.0F);
  EXPECT_EQ(YGNodeLayoutGetDirection(text), YGDirectionInherit);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, edge_stamp_baseline_node_under_cached_owner_matches_fresh) {
  const auto build = [] {
    const auto root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, 69.0F);
    YGNodeStyleSetPaddingPercent(root, YGEdgeAll, 30.0F);
    YGNodeStyleSetMarginPercent(root, YGEdgeAll, 30.0F);
    const auto row = YGNodeNew();
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignBaseline);
    YGNodeStyleSetFlexGrow(row, 1.0F);
    const auto text = YGNodeNew();
    YGNodeStyleSetWidth(text, 200.0F);
    YGNodeStyleSetHeight(text, 25.0F);
    YGNodeStyleSetPaddingPercent(text, YGEdgeAll, 40.0F);
    YGNodeSetBaselineFunc(
        text, [](YGNodeConstRef, float, float height) { return height; });
    YGNodeInsertChild(row, text, 0);
    YGNodeInsertChild(root, row, 0);
    return root;
  };
  const auto live = build();
  YGNodeCalculateLayout(live, 10.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);
  const auto fresh = build();
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetPadding(
          YGNodeGetChild(YGNodeGetChild(live, 0), 0), YGEdgeLeft),
      YGNodeLayoutGetPadding(
          YGNodeGetChild(YGNodeGetChild(fresh, 0), 0), YGEdgeLeft));
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

// Grid sizes a measured item's tracks after writing its edges for another
// owner width, then answers its layout from the cache.
TEST(YogaTest, edge_stamp_grid_measured_item_reports_its_percent_edges) {
  const auto root = YGNodeNew();
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 200.0F);
  const auto item = YGNodeNew();
  YGNodeStyleSetMarginPercent(item, YGEdgeTop, 10.0F);
  YGNodeStyleSetPaddingPercent(item, YGEdgeLeft, 10.0F);
  YGNodeSetMeasureFunc(
      item, [](YGNodeConstRef, float, YGMeasureMode, float, YGMeasureMode) {
        return YGSize{20.0F, 10.0F};
      });
  YGNodeInsertChild(root, item, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(item), 20.0F);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetMargin(item, YGEdgeTop), 20.0F);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetPadding(item, YGEdgeLeft), 20.0F);
  YGNodeFreeRecursive(root);
}
