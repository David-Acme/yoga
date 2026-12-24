/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>

namespace {

struct LeafParams {
  float width = 0.0F;
  float height = 0.0F;
};

YGSize measureLeaf(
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

void expectSameBox(YGNodeConstRef live, YGNodeConstRef fresh) {
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(live), YGNodeLayoutGetLeft(fresh));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(live), YGNodeLayoutGetTop(fresh));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(live), YGNodeLayoutGetWidth(fresh));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(live), YGNodeLayoutGetHeight(fresh));
}

} // namespace

// A cached child's rounded top must not feed back into the layout pass (flex,
// seed 653).
TEST(YogaTest, rounding_result_does_not_feed_back_into_layout_flex_seed_653) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeStyleSetMaxWidth(n0, 48.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  {
    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        freshConfig, YGExperimentalFeatureWebFlexBasis, true);
    YGConfigSetPointScaleFactor(freshConfig, 1.0F);
    YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
    YGNodeStyleSetMaxWidth(f0, 48.0F);
    YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
    YGNodeInsertChild(f0, f1, 0);
    YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

    expectSameBox(n0, f0);
    expectSameBox(n1, f1);
    YGNodeFreeRecursive(f0);
    YGConfigFree(freshConfig);
  }
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(n2, 10.0F);
  YGNodeStyleSetAspectRatio(n2, 1.5F);
  YGNodeStyleSetHeight(n2, 20.0F);
  YGNodeStyleSetPadding(n2, YGEdgeAll, 8.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  {
    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        freshConfig, YGExperimentalFeatureWebFlexBasis, true);
    YGConfigSetPointScaleFactor(freshConfig, 1.0F);
    YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
    YGNodeStyleSetMaxWidth(f0, 48.0F);
    YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
    YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexBasisPercent(f2, 10.0F);
    YGNodeStyleSetAspectRatio(f2, 1.5F);
    YGNodeStyleSetHeight(f2, 20.0F);
    YGNodeStyleSetPadding(f2, YGEdgeAll, 8.0F);
    YGNodeInsertChild(f0, f2, 0);
    YGNodeInsertChild(f0, f1, 1);
    YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

    expectSameBox(n0, f0);
    expectSameBox(n1, f1);
    expectSameBox(n2, f2);
    YGNodeFreeRecursive(f0);
    YGConfigFree(freshConfig);
  }
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  LeafParams leaf3{};
  YGNodeSetMeasureFunc(n3, measureLeaf);
  YGNodeSetContext(n3, &leaf3);
  leaf3 = LeafParams{.width = 4.0F, .height = 2.0F};
  YGNodeStyleSetPositionPercent(n3, YGEdgeTop, 46.0F);
  YGNodeInsertChild(n2, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  {
    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        freshConfig, YGExperimentalFeatureWebFlexBasis, true);
    YGConfigSetPointScaleFactor(freshConfig, 1.0F);
    YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
    YGNodeStyleSetMaxWidth(f0, 48.0F);
    YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
    YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexBasisPercent(f2, 10.0F);
    YGNodeStyleSetAspectRatio(f2, 1.5F);
    YGNodeStyleSetHeight(f2, 20.0F);
    YGNodeStyleSetPadding(f2, YGEdgeAll, 8.0F);
    YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
    YGNodeSetMeasureFunc(f3, measureLeaf);
    YGNodeSetContext(f3, &leaf3);
    YGNodeStyleSetPositionPercent(f3, YGEdgeTop, 46.0F);
    YGNodeInsertChild(f0, f2, 0);
    YGNodeInsertChild(f0, f1, 1);
    YGNodeInsertChild(f2, f3, 0);
    YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

    expectSameBox(n0, f0);
    expectSameBox(n1, f1);
    expectSameBox(n2, f2);
    expectSameBox(n3, f3);
    YGNodeFreeRecursive(f0);
    YGConfigFree(freshConfig);
  }
  YGNodeStyleSetAlignItems(n0, YGAlignBaseline);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  {
    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        freshConfig, YGExperimentalFeatureWebFlexBasis, true);
    YGConfigSetPointScaleFactor(freshConfig, 1.0F);
    YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(f0, YGAlignBaseline);
    YGNodeStyleSetMaxWidth(f0, 48.0F);
    YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
    YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexBasisPercent(f2, 10.0F);
    YGNodeStyleSetAspectRatio(f2, 1.5F);
    YGNodeStyleSetHeight(f2, 20.0F);
    YGNodeStyleSetPadding(f2, YGEdgeAll, 8.0F);
    YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
    YGNodeSetMeasureFunc(f3, measureLeaf);
    YGNodeSetContext(f3, &leaf3);
    YGNodeStyleSetPositionPercent(f3, YGEdgeTop, 46.0F);
    YGNodeInsertChild(f0, f2, 0);
    YGNodeInsertChild(f0, f1, 1);
    YGNodeInsertChild(f2, f3, 0);
    YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

    expectSameBox(n0, f0);
    expectSameBox(n1, f1);
    expectSameBox(n2, f2);
    expectSameBox(n3, f3);
    YGNodeFreeRecursive(f0);
    YGConfigFree(freshConfig);
  }
  YGNodeFreeRecursive(n0);
  YGConfigFree(config);
}

// A cached child's rounded top must not feed back into the layout pass (grid,
// seed 9447).
TEST(YogaTest, rounding_result_does_not_feed_back_into_layout_grid_seed_9447) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionColumnReverse);
  YGNodeStyleSetMaxWidth(n0, 28.0F);
  YGNodeStyleSetMarginPercent(n0, YGEdgeTop, 11.0F);
  YGNodeStyleSetPadding(n0, YGEdgeStart, 5.0F);
  YGNodeStyleSetPadding(n0, YGEdgeEnd, 6.0F);
  YGNodeStyleSetGapPercent(n0, YGGutterAll, 72.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 1);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypePoints, 69.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 0);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRow(n0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = LeafParams{.width = 91.0F, .height = 17.0F};
  YGNodeStyleSetFlexShrink(n1, 1.0F);
  YGNodeStyleSetFlexBasis(n1, 90.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 0);
  YGNodeStyleSetGridTemplateRowsCount(n1, 2);
  YGNodeStyleSetGridTemplateRow(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRowMinMax(
      n1, 1, YGGridTrackTypePoints, 29.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumnMinMax(
      n1, 0, YGGridTrackTypePoints, 42.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumnMinMax(
      n1, 1, YGGridTrackTypePoints, 36.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 0);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  {
    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        freshConfig, YGExperimentalFeatureWebFlexBasis, true);
    YGConfigSetPointScaleFactor(freshConfig, 1.0F);
    YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexDirection(f0, YGFlexDirectionColumnReverse);
    YGNodeStyleSetMaxWidth(f0, 28.0F);
    YGNodeStyleSetMarginPercent(f0, YGEdgeTop, 11.0F);
    YGNodeStyleSetPadding(f0, YGEdgeStart, 5.0F);
    YGNodeStyleSetPadding(f0, YGEdgeEnd, 6.0F);
    YGNodeStyleSetGapPercent(f0, YGGutterAll, 72.0F);
    YGNodeStyleSetGridTemplateColumnsCount(f0, 1);
    YGNodeStyleSetGridTemplateRowsCount(f0, 0);
    YGNodeStyleSetGridAutoColumnsCount(f0, 0);
    YGNodeStyleSetGridAutoRowsCount(f0, 1);
    YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypePoints, 69.0F);
    YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypeAuto, 0.0F);
    YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
    YGNodeSetMeasureFunc(f1, measureLeaf);
    YGNodeSetContext(f1, &leaf1);
    YGNodeStyleSetFlexShrink(f1, 1.0F);
    YGNodeStyleSetFlexBasis(f1, 90.0F);
    YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
    YGNodeStyleSetGridTemplateRowsCount(f1, 2);
    YGNodeStyleSetGridAutoColumnsCount(f1, 2);
    YGNodeStyleSetGridAutoRowsCount(f1, 0);
    YGNodeStyleSetGridTemplateRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
    YGNodeStyleSetGridTemplateRowMinMax(
        f1, 1, YGGridTrackTypePoints, 29.0F, YGGridTrackTypeFr, 2.0F);
    YGNodeStyleSetGridAutoColumnMinMax(
        f1, 0, YGGridTrackTypePoints, 42.0F, YGGridTrackTypeFr, 3.0F);
    YGNodeStyleSetGridAutoColumnMinMax(
        f1, 1, YGGridTrackTypePoints, 36.0F, YGGridTrackTypeFr, 3.0F);
    YGNodeInsertChild(f0, f1, 0);
    YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

    expectSameBox(n0, f0);
    expectSameBox(n1, f1);
    YGNodeFreeRecursive(f0);
    YGConfigFree(freshConfig);
  }
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMargin(n2, YGEdgeVertical, 5.0F);
  YGNodeStyleSetPadding(n2, YGEdgeTop, 7.0F);
  YGNodeStyleSetBorder(n2, YGEdgeBottom, 2.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 2);
  YGNodeStyleSetGridTemplateColumn(n2, 0, YGGridTrackTypePoints, 10.0F);
  YGNodeStyleSetGridTemplateColumn(n2, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 0);
  YGNodeStyleSetGridAutoRowsCount(n2, 0);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 210.0F, 412.0F, YGDirectionLTR);
  {
    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        freshConfig, YGExperimentalFeatureWebFlexBasis, true);
    YGConfigSetPointScaleFactor(freshConfig, 1.0F);
    YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetFlexDirection(f0, YGFlexDirectionColumnReverse);
    YGNodeStyleSetMaxWidth(f0, 28.0F);
    YGNodeStyleSetMarginPercent(f0, YGEdgeTop, 11.0F);
    YGNodeStyleSetPadding(f0, YGEdgeStart, 5.0F);
    YGNodeStyleSetPadding(f0, YGEdgeEnd, 6.0F);
    YGNodeStyleSetGapPercent(f0, YGGutterAll, 72.0F);
    YGNodeStyleSetGridTemplateColumnsCount(f0, 1);
    YGNodeStyleSetGridTemplateRowsCount(f0, 0);
    YGNodeStyleSetGridAutoColumnsCount(f0, 0);
    YGNodeStyleSetGridAutoRowsCount(f0, 1);
    YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypePoints, 69.0F);
    YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypeAuto, 0.0F);
    YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
    YGNodeSetMeasureFunc(f1, measureLeaf);
    YGNodeSetContext(f1, &leaf1);
    YGNodeStyleSetFlexShrink(f1, 1.0F);
    YGNodeStyleSetFlexBasis(f1, 90.0F);
    YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
    YGNodeStyleSetGridTemplateRowsCount(f1, 2);
    YGNodeStyleSetGridAutoColumnsCount(f1, 2);
    YGNodeStyleSetGridAutoRowsCount(f1, 0);
    YGNodeStyleSetGridTemplateRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
    YGNodeStyleSetGridTemplateRowMinMax(
        f1, 1, YGGridTrackTypePoints, 29.0F, YGGridTrackTypeFr, 2.0F);
    YGNodeStyleSetGridAutoColumnMinMax(
        f1, 0, YGGridTrackTypePoints, 42.0F, YGGridTrackTypeFr, 3.0F);
    YGNodeStyleSetGridAutoColumnMinMax(
        f1, 1, YGGridTrackTypePoints, 36.0F, YGGridTrackTypeFr, 3.0F);
    YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
    YGNodeStyleSetMargin(f2, YGEdgeVertical, 5.0F);
    YGNodeStyleSetPadding(f2, YGEdgeTop, 7.0F);
    YGNodeStyleSetBorder(f2, YGEdgeBottom, 2.0F);
    YGNodeStyleSetGridTemplateColumnsCount(f2, 2);
    YGNodeStyleSetGridTemplateRowsCount(f2, 0);
    YGNodeStyleSetGridAutoColumnsCount(f2, 0);
    YGNodeStyleSetGridAutoRowsCount(f2, 0);
    YGNodeStyleSetGridTemplateColumn(f2, 0, YGGridTrackTypePoints, 10.0F);
    YGNodeStyleSetGridTemplateColumn(f2, 1, YGGridTrackTypeAuto, 0.0F);
    YGNodeInsertChild(f0, f2, 0);
    YGNodeInsertChild(f0, f1, 1);
    YGNodeCalculateLayout(f0, 210.0F, 412.0F, YGDirectionLTR);

    expectSameBox(n0, f0);
    expectSameBox(n1, f1);
    expectSameBox(n2, f2);
    YGNodeFreeRecursive(f0);
    YGConfigFree(freshConfig);
  }
  YGNodeFreeRecursive(n0);
  YGConfigFree(config);
}

namespace {

YGConfigRef webFlexBasisConfigAtScaleTwo() {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  YGConfigSetPointScaleFactor(config, 2.0F);
  return config;
}

// A root that fills its owner by percent edges, a child with a flex basis and a
// leaf with a border; the leaf is created but not inserted.
struct Chain {
  YGNodeRef root;
  YGNodeRef child;
  YGNodeRef leaf;
};

Chain buildChain(YGConfigRef config) {
  Chain chain{
      .root = YGNodeNewWithConfig(config),
      .child = YGNodeNewWithConfig(config),
      .leaf = YGNodeNewWithConfig(config),
  };
  YGNodeStyleSetPositionPercent(chain.root, YGEdgeAll, 86.0F);
  YGNodeStyleSetFlexBasis(chain.child, 18.0F);
  YGNodeInsertChild(chain.root, chain.child, 0);
  YGNodeStyleSetFlexShrink(chain.leaf, 1.0F);
  YGNodeStyleSetHeight(chain.leaf, 69.0F);
  YGNodeStyleSetMaxHeight(chain.leaf, 40.0F);
  YGNodeStyleSetBorder(chain.leaf, YGEdgeTop, 2.0F);
  YGNodeStyleSetBorder(chain.leaf, YGEdgeAll, 1.0F);
  return chain;
}

} // namespace

// A leaf's rounded height from one layout must not stand in for its unrounded
// height in the next. Seed 6745 of the shrink oracle has this shape: the leaf
// rounds to 24.5 at height 285, and a later layout without a height must still
// round its unrounded 24.21 to 24.
TEST(YogaTest, rounding_result_does_not_feed_back_into_layout_height) {
  struct Step {
    bool insertLeaf;
    YGDirection direction;
    float height;
  };
  const Step steps[] = {
      {false, YGDirectionLTR, YGUndefined},
      {true, YGDirectionLTR, YGUndefined},
      {true, YGDirectionRTL, YGUndefined},
      {true, YGDirectionLTR, 285.0F},
      {true, YGDirectionLTR, YGUndefined},
  };

  YGConfigRef config = webFlexBasisConfigAtScaleTwo();
  Chain live = buildChain(config);
  for (const Step& step : steps) {
    if (step.insertLeaf && YGNodeGetParent(live.leaf) == nullptr) {
      YGNodeInsertChild(live.child, live.leaf, 0);
    }
    YGNodeCalculateLayout(live.root, YGUndefined, step.height, step.direction);

    // Fresh tree built from this step's state, with no edit history.
    YGConfigRef freshConfig = webFlexBasisConfigAtScaleTwo();
    Chain fresh = buildChain(freshConfig);
    if (step.insertLeaf) {
      YGNodeInsertChild(fresh.child, fresh.leaf, 0);
    }
    YGNodeCalculateLayout(fresh.root, YGUndefined, step.height, step.direction);

    expectSameBox(live.root, fresh.root);
    expectSameBox(live.child, fresh.child);
    if (step.insertLeaf) {
      expectSameBox(live.leaf, fresh.leaf);
    }
    YGNodeFreeRecursive(fresh.root);
    if (!step.insertLeaf) {
      YGNodeFree(fresh.leaf);
    }
    YGConfigFree(freshConfig);
  }
  YGNodeFreeRecursive(live.root);
  YGConfigFree(config);
}
