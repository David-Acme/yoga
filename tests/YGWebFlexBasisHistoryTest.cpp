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

struct Leaf {
  float width;
  float height;
};

YGSize measureLeaf(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const auto* leaf = static_cast<const Leaf*>(YGNodeGetContext(node));
  float resolvedWidth = leaf->width;
  float lines = 1.0F;
  if (widthMode != YGMeasureModeUndefined) {
    const float available = std::max(width, 1.0F);
    resolvedWidth = std::min(leaf->width, available);
    lines = std::min(8.0F, std::max(1.0F, std::ceil(leaf->width / available)));
    if (widthMode == YGMeasureModeExactly) {
      resolvedWidth = width;
    }
  }
  float resolvedHeight = leaf->height * lines;
  if (heightMode == YGMeasureModeExactly) {
    resolvedHeight = height;
  } else if (heightMode == YGMeasureModeAtMost) {
    resolvedHeight = std::min(resolvedHeight, height);
  }
  return YGSize{.width = resolvedWidth, .height = resolvedHeight};
}

YGConfigRef webFlexBasisConfig() {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  return config;
}

void styleRoot(YGNodeRef root) {
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRowReverse);
  YGNodeStyleSetOverflow(root, YGOverflowScroll);
  YGNodeStyleSetMaxWidth(root, 42.0F);
  YGNodeStyleSetMargin(root, YGEdgeLeft, 8.0F);
}

void styleChild(YGNodeRef child, Leaf* leaf) {
  YGNodeSetMeasureFunc(child, measureLeaf);
  YGNodeSetContext(child, leaf);
  YGNodeStyleSetFlexGrow(child, 2.0F);
  YGNodeStyleSetFlexBasis(child, 78.0F);
  YGNodeStyleSetAspectRatio(child, 1.0F);
  YGNodeStyleSetMarginPercent(child, YGEdgeRight, 87.0F);
}

} // namespace

TEST(
    YogaTest,
    web_flex_basis_relayout_keeps_percent_margin_of_cached_child_as_fresh) {
  Leaf leaf{.width = 83.0F, .height = 13.0F};
  YGConfigRef config = webFlexBasisConfig();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef child = YGNodeNewWithConfig(config);
  styleRoot(root);
  styleChild(child, &leaf);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef empty = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, empty, 0);
  YGNodeCalculateLayout(root, YGUndefined, 467.0F, YGDirectionLTR);

  YGConfigRef freshConfig = webFlexBasisConfig();
  YGNodeRef freshRoot = YGNodeNewWithConfig(freshConfig);
  YGNodeRef freshChild = YGNodeNewWithConfig(freshConfig);
  YGNodeRef freshEmpty = YGNodeNewWithConfig(freshConfig);
  styleRoot(freshRoot);
  styleChild(freshChild, &leaf);
  YGNodeInsertChild(freshRoot, freshEmpty, 0);
  YGNodeInsertChild(freshRoot, freshChild, 1);
  YGNodeCalculateLayout(freshRoot, YGUndefined, 467.0F, YGDirectionLTR);

  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetMargin(child, YGEdgeRight),
      YGNodeLayoutGetMargin(freshChild, YGEdgeRight));
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(child), YGNodeLayoutGetLeft(freshChild));
  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetWidth(child), YGNodeLayoutGetWidth(freshChild));

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
  YGConfigFree(config);
  YGConfigFree(freshConfig);
}

TEST(
    YogaTest,
    web_flex_basis_measure_with_indefinite_owner_keeps_percent_padding_of_laid_out_child) {
  Leaf leaf{.width = 9.0F, .height = 9.0F};
  YGConfigRef config = webFlexBasisConfig();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeSetMeasureFunc(child, measureLeaf);
  YGNodeSetContext(child, &leaf);
  YGNodeStyleSetPaddingPercent(child, YGEdgeVertical, 48.0F);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef container = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, container, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRemoveChild(root, child);
  YGNodeInsertChild(container, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef empty = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, empty, 0);
  YGNodeCalculateLayout(root, YGUndefined, 267.0F, YGDirectionLTR);

  YGConfigRef freshConfig = webFlexBasisConfig();
  YGNodeRef freshRoot = YGNodeNewWithConfig(freshConfig);
  YGNodeRef freshEmpty = YGNodeNewWithConfig(freshConfig);
  YGNodeRef freshContainer = YGNodeNewWithConfig(freshConfig);
  YGNodeRef freshChild = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(freshChild, measureLeaf);
  YGNodeSetContext(freshChild, &leaf);
  YGNodeStyleSetPaddingPercent(freshChild, YGEdgeVertical, 48.0F);
  YGNodeInsertChild(freshRoot, freshEmpty, 0);
  YGNodeInsertChild(freshRoot, freshContainer, 1);
  YGNodeInsertChild(freshContainer, freshChild, 0);
  YGNodeCalculateLayout(freshRoot, YGUndefined, 267.0F, YGDirectionLTR);

  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetPadding(child, YGEdgeTop),
      YGNodeLayoutGetPadding(freshChild, YGEdgeTop));

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
  YGConfigFree(config);
  YGConfigFree(freshConfig);
}

void buildGrid8200(YGConfigRef config, bool layoutEachStep, YGNodeRef (&n)[6]) {
  auto settle = [&]() {
    if (layoutEachStep) {
      YGNodeCalculateLayout(n[0], YGUndefined, YGUndefined, YGDirectionLTR);
    }
  };

  n[0] = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n[0], YGWrapWrap);
  YGNodeStyleSetGridTemplateColumnsCount(n[0], 0);
  YGNodeStyleSetGridTemplateRowsCount(n[0], 1);
  YGNodeStyleSetGridTemplateRowMinMax(
      n[0], 0, YGGridTrackTypePoints, 18.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[0], 2);
  YGNodeStyleSetGridAutoColumn(n[0], 0, YGGridTrackTypePercent, 4.0F);
  YGNodeStyleSetGridAutoColumn(n[0], 1, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRowsCount(n[0], 0);

  n[1] = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n[1], YGDirectionLTR);
  YGNodeStyleSetPositionType(n[1], YGPositionTypeAbsolute);
  YGNodeStyleSetGridTemplateColumnsCount(n[1], 0);
  YGNodeStyleSetGridTemplateRowsCount(n[1], 1);
  YGNodeStyleSetGridTemplateRow(n[1], 0, YGGridTrackTypePercent, 1.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[1], 2);
  YGNodeStyleSetGridAutoColumnMinMax(
      n[1], 0, YGGridTrackTypePoints, 9.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(n[1], 1, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRowsCount(n[1], 0);
  YGNodeInsertChild(n[0], n[1], 0);
  settle();

  n[2] = YGNodeNewWithConfig(config);
  YGNodeStyleSetPadding(n[2], YGEdgeAll, 6.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n[2], 0);
  YGNodeStyleSetGridTemplateRowsCount(n[2], 1);
  YGNodeStyleSetGridTemplateRow(n[2], 0, YGGridTrackTypePoints, 40.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[2], 0);
  YGNodeStyleSetGridAutoRowsCount(n[2], 1);
  YGNodeStyleSetGridAutoRow(n[2], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n[0], n[2], 0);
  settle();
  YGNodeRemoveChild(n[0], n[2]);
  YGNodeInsertChild(n[1], n[2], 0);
  settle();

  n[3] = YGNodeNewWithConfig(config);
  YGNodeStyleSetMargin(n[3], YGEdgeHorizontal, 6.0F);
  YGNodeStyleSetPadding(n[3], YGEdgeAll, 2.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n[3], 2);
  YGNodeStyleSetGridTemplateColumn(n[3], 0, YGGridTrackTypePercent, 27.0F);
  YGNodeStyleSetGridTemplateColumn(n[3], 1, YGGridTrackTypePoints, 16.0F);
  YGNodeStyleSetGridTemplateRowsCount(n[3], 1);
  YGNodeStyleSetGridTemplateRow(n[3], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[3], 2);
  YGNodeStyleSetGridAutoColumn(n[3], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnMinMax(
      n[3], 1, YGGridTrackTypePoints, 40.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRowsCount(n[3], 1);
  YGNodeStyleSetGridAutoRow(n[3], 0, YGGridTrackTypePoints, 7.0F);
  YGNodeInsertChild(n[0], n[3], 0);
  settle();

  n[4] = YGNodeNewWithConfig(config);
  YGNodeStyleSetPadding(n[4], YGEdgeVertical, 6.0F);
  YGNodeStyleSetPaddingPercent(n[4], YGEdgeAll, 99.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n[4], 0);
  YGNodeStyleSetGridTemplateRowsCount(n[4], 0);
  YGNodeStyleSetGridAutoColumnsCount(n[4], 2);
  YGNodeStyleSetGridAutoColumn(n[4], 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n[4], 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n[4], 1);
  YGNodeStyleSetGridAutoRowMinMax(
      n[4], 0, YGGridTrackTypePoints, 9.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(n[1], n[4], 0);
  settle();

  YGNodeRemoveChild(n[0], n[1]);
  YGNodeInsertChild(n[3], n[1], 0);
  settle();

  n[5] = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n[5], 0);
  YGNodeStyleSetGridTemplateRowsCount(n[5], 0);
  YGNodeStyleSetGridAutoColumnsCount(n[5], 2);
  YGNodeStyleSetGridAutoColumn(n[5], 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n[5], 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n[5], 1);
  YGNodeStyleSetGridAutoRowMinMax(
      n[5], 0, YGGridTrackTypePoints, 9.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(n[0], n[5], 0);
  YGNodeCalculateLayout(n[0], YGUndefined, YGUndefined, YGDirectionRTL);
}

void expectGrid8200HistoryMatchesFresh(YGConfigRef config) {
  YGNodeRef live[6];
  buildGrid8200(config, true, live);
  YGNodeRef fresh[6];
  buildGrid8200(config, false, fresh);

  for (int i = 0; i < 6; i++) {
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetLeft(live[i]), YGNodeLayoutGetLeft(fresh[i]));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(live[i]), YGNodeLayoutGetTop(fresh[i]));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetWidth(live[i]), YGNodeLayoutGetWidth(fresh[i]));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetHeight(live[i]), YGNodeLayoutGetHeight(fresh[i]));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetPadding(live[i], YGEdgeLeft),
        YGNodeLayoutGetPadding(fresh[i], YGEdgeLeft));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetPadding(live[i], YGEdgeRight),
        YGNodeLayoutGetPadding(fresh[i], YGEdgeRight));
  }

  YGNodeFreeRecursive(live[0]);
  YGNodeFreeRecursive(fresh[0]);
}

TEST(YogaTest, measure_only_cache_hit_keeps_owner_dependent_padding_legacy) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  expectGrid8200HistoryMatchesFresh(config);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    measure_only_cache_hit_keeps_owner_dependent_padding_web_flex_basis) {
  YGConfigRef config = webFlexBasisConfig();
  expectGrid8200HistoryMatchesFresh(config);
  YGConfigFree(config);
}

TEST(YogaTest, measure_leaf_dirty_relayout_keeps_padding_as_fresh_seed22) {
  Leaf leaf{.width = 33.0F, .height = 24.0F};
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeSetMeasureFunc(child, measureLeaf);
  YGNodeSetContext(child, &leaf);
  YGNodeStyleSetMarginAuto(child, YGEdgeAll);
  YGNodeStyleSetPadding(child, YGEdgeTop, 4.0F);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, 343.0F, YGUndefined, YGDirectionLTR);

  leaf = Leaf{.width = 74.0F, .height = 3.0F};
  YGNodeMarkDirty(child);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef freshRoot = YGNodeNewWithConfig(config);
  YGNodeRef freshChild = YGNodeNewWithConfig(config);
  YGNodeSetMeasureFunc(freshChild, measureLeaf);
  YGNodeSetContext(freshChild, &leaf);
  YGNodeStyleSetMarginAuto(freshChild, YGEdgeAll);
  YGNodeStyleSetPadding(freshChild, YGEdgeTop, 4.0F);
  YGNodeInsertChild(freshRoot, freshChild, 0);
  YGNodeCalculateLayout(freshRoot, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetPadding(child, YGEdgeTop),
      YGNodeLayoutGetPadding(freshChild, YGEdgeTop));
  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetHeight(child), YGNodeLayoutGetHeight(freshChild));

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
  YGConfigFree(config);
}

void buildGrid577(YGConfigRef config, bool layoutEachStep, YGNodeRef (&n)[3]) {
  n[0] = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(n[0], 68.0F);
  YGNodeStyleSetMinHeight(n[0], 9.0F);
  YGNodeStyleSetMaxHeight(n[0], 12.0F);
  YGNodeStyleSetPaddingPercent(n[0], YGEdgeBottom, 93.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n[0], 2);
  YGNodeStyleSetGridTemplateColumn(n[0], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n[0], 1, YGGridTrackTypePercent, 72.0F);
  YGNodeStyleSetGridTemplateRowsCount(n[0], 1);
  YGNodeStyleSetGridTemplateRow(n[0], 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[0], 1);
  YGNodeStyleSetGridAutoColumn(n[0], 0, YGGridTrackTypePoints, 3.0F);
  YGNodeStyleSetGridAutoRowsCount(n[0], 2);
  YGNodeStyleSetGridAutoRowMinMax(
      n[0], 0, YGGridTrackTypePoints, 14.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(n[0], 1, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetFlexDirection(n[0], YGFlexDirectionRowReverse);
  if (layoutEachStep) {
    YGNodeCalculateLayout(n[0], YGUndefined, YGUndefined, YGDirectionLTR);
  }

  n[1] = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n[1], 2);
  YGNodeStyleSetGridTemplateColumn(n[1], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n[1], 1, YGGridTrackTypePercent, 55.0F);
  YGNodeStyleSetGridTemplateRowsCount(n[1], 1);
  YGNodeStyleSetGridTemplateRow(n[1], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[1], 0);
  YGNodeStyleSetGridAutoRowsCount(n[1], 2);
  YGNodeStyleSetGridAutoRow(n[1], 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(n[1], 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n[0], n[1], 0);
  if (layoutEachStep) {
    YGNodeCalculateLayout(n[0], YGUndefined, YGUndefined, YGDirectionLTR);
  }

  n[2] = YGNodeNewWithConfig(config);
  YGNodeStyleSetMarginPercent(n[2], YGEdgeBottom, 93.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n[2], 1);
  YGNodeStyleSetGridTemplateColumnMinMax(
      n[2], 0, YGGridTrackTypePoints, 14.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n[2], 2);
  YGNodeStyleSetGridTemplateRow(n[2], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRow(n[2], 1, YGGridTrackTypePoints, 5.0F);
  YGNodeStyleSetGridAutoColumnsCount(n[2], 2);
  YGNodeStyleSetGridAutoColumn(n[2], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumn(n[2], 1, YGGridTrackTypePercent, 31.0F);
  YGNodeStyleSetGridAutoRowsCount(n[2], 1);
  YGNodeStyleSetGridAutoRow(n[2], 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n[1], n[2], 0);
}

void expectGrid577MatchesFresh(YGNodeRef (&live)[3], YGNodeRef (&fresh)[3]) {
  for (int i = 0; i < 3; i++) {
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetLeft(live[i]), YGNodeLayoutGetLeft(fresh[i]));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(live[i]), YGNodeLayoutGetTop(fresh[i]));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetWidth(live[i]), YGNodeLayoutGetWidth(fresh[i]));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetHeight(live[i]), YGNodeLayoutGetHeight(fresh[i]));
    for (const auto edge : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) {
      EXPECT_FLOAT_EQ(
          YGNodeLayoutGetMargin(live[i], edge),
          YGNodeLayoutGetMargin(fresh[i], edge));
      EXPECT_FLOAT_EQ(
          YGNodeLayoutGetPadding(live[i], edge),
          YGNodeLayoutGetPadding(fresh[i], edge));
    }
  }
}

TEST(YogaTest, grid_relayout_keeps_percent_margin_as_fresh_seed577) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);

  YGNodeRef live[3];
  buildGrid577(config, true, live);
  YGNodeCalculateLayout(live[0], 105.0F, YGUndefined, YGDirectionLTR);

  YGNodeRef fresh[3];
  buildGrid577(config, false, fresh);
  YGNodeCalculateLayout(fresh[0], 105.0F, YGUndefined, YGDirectionLTR);
  expectGrid577MatchesFresh(live, fresh);
  YGNodeFreeRecursive(fresh[0]);

  YGNodeCalculateLayout(live[0], 145.0F, YGUndefined, YGDirectionLTR);

  buildGrid577(config, false, fresh);
  YGNodeCalculateLayout(fresh[0], 145.0F, YGUndefined, YGDirectionLTR);
  expectGrid577MatchesFresh(live, fresh);

  YGNodeFreeRecursive(live[0]);
  YGNodeFreeRecursive(fresh[0]);
  YGConfigFree(config);
}

TEST(
    YogaTest,
    measure_leaf_percent_edges_follow_owner_after_sibling_insert_seed864) {
  Leaf leaf{.width = 43.0F, .height = 17.0F};
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(root, YGWrapWrapReverse);
  YGNodeRef mid = YGNodeNewWithConfig(config);
  YGNodeStyleSetMargin(mid, YGEdgeAll, 2.0F);
  YGNodeInsertChild(root, mid, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeSetMeasureFunc(child, measureLeaf);
  YGNodeSetContext(child, &leaf);
  YGNodeStyleSetMarginAuto(child, YGEdgeLeft);
  YGNodeStyleSetMargin(child, YGEdgeStart, 0.0F);
  YGNodeStyleSetMarginPercent(child, YGEdgeHorizontal, 43.0F);
  YGNodeStyleSetPaddingPercent(child, YGEdgeEnd, 30.0F);
  YGNodeInsertChild(mid, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionRTL);

  YGNodeRef sibling = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, sibling, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionRTL);

  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef freshRoot = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(freshRoot, YGWrapWrapReverse);
  YGNodeRef freshMid = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMargin(freshMid, YGEdgeAll, 2.0F);
  YGNodeRef freshChild = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(freshChild, measureLeaf);
  YGNodeSetContext(freshChild, &leaf);
  YGNodeStyleSetMarginAuto(freshChild, YGEdgeLeft);
  YGNodeStyleSetMargin(freshChild, YGEdgeStart, 0.0F);
  YGNodeStyleSetMarginPercent(freshChild, YGEdgeHorizontal, 43.0F);
  YGNodeStyleSetPaddingPercent(freshChild, YGEdgeEnd, 30.0F);
  YGNodeRef freshSibling = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(freshRoot, freshSibling, 0);
  YGNodeInsertChild(freshRoot, freshMid, 1);
  YGNodeInsertChild(freshMid, freshChild, 0);
  YGNodeCalculateLayout(freshRoot, YGUndefined, YGUndefined, YGDirectionRTL);

  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetPadding(child, YGEdgeLeft),
      YGNodeLayoutGetPadding(freshChild, YGEdgeLeft));
  EXPECT_FLOAT_EQ(
      YGNodeLayoutGetMargin(child, YGEdgeLeft),
      YGNodeLayoutGetMargin(freshChild, YGEdgeLeft));

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(freshRoot);
  YGConfigFree(config);
  YGConfigFree(freshConfig);
}
