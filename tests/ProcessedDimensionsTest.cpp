/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

namespace facebook::yoga::test {

namespace {

// The rule for the processed width and height, computed from the style alone.
Style::SizeLength freshDimension(YGNodeRef node, Dimension dimension) {
  const Style& style = resolveRef(node)->style();
  const auto max = style.maxDimension(dimension);
  if (max.isDefined() && max == style.minDimension(dimension)) {
    return max;
  }
  return style.dimension(dimension);
}

// Checked without a layout pass: the processed values must already be current.
void expectProcessedMatchesFresh(YGNodeRef node) {
  for (auto dimension : {Dimension::Width, Dimension::Height}) {
    EXPECT_TRUE(
        resolveRef(node)->getProcessedDimension(dimension) ==
        freshDimension(node, dimension));
  }
}

} // namespace

TEST(ProcessedDimensionsTest, NewNodeMatchesDefaultStyle) {
  YGNodeRef node = YGNodeNew();
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, DimensionSettersUpdateProcessed) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 100);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthPercent(node, 50);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthAuto(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthMaxContent(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthFitContent(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthStretch(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetHeight(node, 80);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetHeightPercent(node, 25);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetHeightAuto(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, MinMaxSettersUpdateProcessed) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 100);
  YGNodeStyleSetMinWidth(node, 40);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMaxWidth(node, 40);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMaxWidth(node, 60);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMinWidth(node, 60);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMinHeightPercent(node, 30);
  YGNodeStyleSetMaxHeightPercent(node, 30);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMaxHeightStretch(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMinHeightFitContent(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, CopyStyleUpdatesProcessed) {
  YGNodeRef source = YGNodeNew();
  YGNodeStyleSetWidth(source, 90);
  YGNodeStyleSetMinHeight(source, 25);
  YGNodeStyleSetMaxHeight(source, 25);
  YGNodeRef target = YGNodeNew();
  YGNodeCopyStyle(target, source);
  expectProcessedMatchesFresh(target);
  YGNodeFree(target);
  YGNodeFree(source);
}

TEST(ProcessedDimensionsTest, CloneKeepsProcessed) {
  YGNodeRef source = YGNodeNew();
  YGNodeStyleSetWidth(source, 70);
  YGNodeStyleSetMinWidth(source, 20);
  YGNodeStyleSetMaxWidth(source, 20);
  YGNodeRef clone = YGNodeClone(source);
  expectProcessedMatchesFresh(clone);
  YGNodeFree(clone);
  YGNodeFree(source);
}

TEST(ProcessedDimensionsTest, ResetRestoresDefaultProcessed) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 10);
  YGNodeStyleSetMinHeight(node, 5);
  YGNodeStyleSetMaxHeight(node, 5);
  YGNodeReset(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

} // namespace facebook::yoga::test
