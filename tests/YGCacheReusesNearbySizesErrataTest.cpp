/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <cmath>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

namespace {

struct Leaf {
  float width;
  float height;
  int measureCalls = 0;
};

struct Box {
  float left;
  float top;
  float width;
  float height;
};

YGSize measureLeaf(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  auto* leaf = static_cast<Leaf*>(YGNodeGetContext(node));
  ++leaf->measureCalls;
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
  }
  return YGSize{resolvedWidth, resolvedHeight};
}

YGNodeRef buildTree(YGConfigRef config, Leaf* leaf) {
  const YGNodeRef root = YGNodeNewWithConfig(config);
  const YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeSetContext(child, leaf);
  YGNodeSetMeasureFunc(child, measureLeaf);
  YGNodeInsertChild(root, child, 0);
  return root;
}

Box boxOf(YGNodeConstRef node) {
  return Box{
      YGNodeLayoutGetLeft(node),
      YGNodeLayoutGetTop(node),
      YGNodeLayoutGetWidth(node),
      YGNodeLayoutGetHeight(node)};
}

Box freshLeafBox(YGConfigRef config, float width, float height, Leaf leaf) {
  const YGNodeRef root = buildTree(config, &leaf);
  YGNodeCalculateLayout(root, width, height, YGDirectionLTR);
  const Box box = boxOf(YGNodeGetChild(root, 0));
  YGNodeFreeRecursive(root);
  return box;
}

void expectSameBox(const Box& live, const Box& fresh) {
  EXPECT_EQ(live.left, fresh.left);
  EXPECT_EQ(live.top, fresh.top);
  EXPECT_EQ(live.width, fresh.width);
  EXPECT_EQ(live.height, fresh.height);
}

// The minimum width keeps the computed width away from the available width, so
// only the comparison of the two available widths can reuse the measurement
int measureCallsAtPointScaleZero(YGErrata errata) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 0.0F);
  YGConfigSetErrata(config, errata);
  Leaf leaf{100.0F, 10.0F};
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeSetContext(root, &leaf);
  YGNodeSetMeasureFunc(root, measureLeaf);
  YGNodeStyleSetMinWidth(root, 5.0F);
  YGNodeCalculateLayout(root, 2.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(root, 2.00005F, YGUndefined, YGDirectionLTR);

  YGNodeFree(root);
  YGConfigFree(config);
  return leaf.measureCalls;
}

struct Size {
  float width;
  float height;
};

using Style = void (*)(YGNodeRef);

// The layout of a measure leaf at `second`, after a layout at `first` or, with
// no `first`, in a new tree
Size leafSizeAt(
    YGErrata errata,
    Style style,
    const Size* first,
    const Size& second) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 0.0F);
  YGConfigSetErrata(config, errata);
  Leaf leaf{20.0F, 10.0F};
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeSetContext(root, &leaf);
  YGNodeSetMeasureFunc(root, measureLeaf);
  style(root);
  if (first != nullptr) {
    YGNodeCalculateLayout(root, first->width, first->height, YGDirectionLTR);
  }
  YGNodeCalculateLayout(root, second.width, second.height, YGDirectionLTR);
  const Size size{YGNodeLayoutGetWidth(root), YGNodeLayoutGetHeight(root)};
  YGNodeFree(root);
  YGConfigFree(config);
  return size;
}

void percentPadding(YGNodeRef node) {
  YGNodeStyleSetWidth(node, 40.0F);
  YGNodeStyleSetPaddingPercent(node, YGEdgeAll, 10.0F);
}

void percentMinHeight(YGNodeRef node) {
  YGNodeStyleSetHeight(node, 10.0F);
  YGNodeStyleSetMinHeightPercent(node, 50.0F);
}

// The width of a child that fills a container with no measure function, after
// the container was asked for 89 and then for the float below it
float childWidthOfContainerAskedForTheFloatBelow89(YGErrata errata) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 0.0F);
  YGConfigSetErrata(config, errata);
  const YGNodeRef root = YGNodeNewWithConfig(config);
  const YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, 89.0F, 100.0F, YGDirectionLTR);
  YGNodeCalculateLayout(
      root, std::nextafter(89.0F, 0.0F), 100.0F, YGDirectionLTR);
  const float width = YGNodeLayoutGetWidth(child);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return width;
}

// Text that takes a second line under 100 wide
YGSize measureWrappingAt100(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  const bool bounded = widthMode != YGMeasureModeUndefined;
  return YGSize{
      bounded ? width : 100.0F, bounded && width < 100.0F ? 20.0F : 10.0F};
}

// The height of an item whose automatic minimum is its text, wrapped at the
// width of a root that moves from just over 100 to just under it
float minContentHeightAfterNearbyOwnerWidth(YGErrata errata) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 0.0F);
  YGConfigSetErrata(config, errata);
  const YGNodeRef root = YGNodeNewWithConfig(config);
  const YGNodeRef item = YGNodeNewWithConfig(config);
  const YGNodeRef text = YGNodeNewWithConfig(config);
  YGNodeInsertChild(root, item, 0);
  YGNodeInsertChild(item, text, 0);
  YGNodeSetMeasureFunc(text, measureWrappingAt100);
  YGNodeStyleSetHeight(root, 5);
  YGNodeStyleSetFlexShrink(item, 1);
  YGNodeStyleSetFlexBasis(item, 100);

  YGNodeStyleSetWidth(root, std::nextafter(100.0F, 101.0F));
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(root, std::nextafter(100.0F, 99.0F));
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  const float height = YGNodeLayoutGetHeight(item);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return height;
}

} // namespace

TEST(YGCacheReusesNearbySizesErrataTest, NearbyContainerSizeIsLaidOutAgain) {
  EXPECT_EQ(
      childWidthOfContainerAskedForTheFloatBelow89(YGErrataNone),
      std::nextafter(89.0F, 0.0F));
}

TEST(YGCacheReusesNearbySizesErrataTest, TheErratumReusesNearbyContainerSize) {
  EXPECT_EQ(
      childWidthOfContainerAskedForTheFloatBelow89(
          YGErrataCacheReusesNearbySizes),
      89.0F);
}

TEST(YGCacheReusesNearbySizesErrataTest, SubPixelAvailableSizeIsMeasuredAgain) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  Leaf leaf{0.5F, 10.0F};
  const YGNodeRef root = buildTree(config, &leaf);
  YGNodeCalculateLayout(root, 2.0F, 9.0F, YGDirectionLTR);
  YGNodeCalculateLayout(root, 2.0273F, 9.4316F, YGDirectionLTR);

  expectSameBox(
      boxOf(YGNodeGetChild(root, 0)),
      freshLeafBox(config, 2.0273F, 9.4316F, leaf));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(
    YGCacheReusesNearbySizesErrataTest,
    ClassicReusesMeasurementAtSubPixelAvailableSize) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGConfigSetErrata(config, YGErrataClassic);
  Leaf leaf{0.5F, 10.0F};
  const YGNodeRef root = buildTree(config, &leaf);
  YGNodeCalculateLayout(root, 2.0F, 9.0F, YGDirectionLTR);
  YGNodeCalculateLayout(root, 2.0273F, 9.4316F, YGDirectionLTR);

  expectSameBox(
      boxOf(YGNodeGetChild(root, 0)), freshLeafBox(config, 2.0F, 9.0F, leaf));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(
    YGCacheReusesNearbySizesErrataTest,
    NearbyAvailableSizeIsMeasuredAgainAtPointScaleZero) {
  EXPECT_EQ(measureCallsAtPointScaleZero(YGErrataNone), 2);
}

TEST(
    YGCacheReusesNearbySizesErrataTest,
    ClassicReusesNearbyMeasurementAtPointScaleZero) {
  EXPECT_EQ(measureCallsAtPointScaleZero(YGErrataClassic), 1);
}

TEST(YGCacheReusesNearbySizesErrataTest, TheErratumAloneRestoresTheReuse) {
  EXPECT_EQ(measureCallsAtPointScaleZero(YGErrataCacheReusesNearbySizes), 1);
}

TEST(YGCacheReusesNearbySizesErrataTest, NearbyOwnerWidthIsLaidOutAgain) {
  const Size first{56.0F, YGUndefined};
  const Size second{56.00005F, YGUndefined};
  EXPECT_EQ(
      leafSizeAt(YGErrataNone, percentPadding, &first, second).height,
      leafSizeAt(YGErrataNone, percentPadding, nullptr, second).height);
  EXPECT_EQ(
      leafSizeAt(YGErrataClassic, percentPadding, &first, second).height,
      leafSizeAt(YGErrataClassic, percentPadding, nullptr, first).height);
}

TEST(YGCacheReusesNearbySizesErrataTest, NearbyOwnerHeightIsLaidOutAgain) {
  const Size first{YGUndefined, 56.0F};
  const Size second{YGUndefined, 56.00005F};
  EXPECT_EQ(
      leafSizeAt(YGErrataNone, percentMinHeight, &first, second).height,
      leafSizeAt(YGErrataNone, percentMinHeight, nullptr, second).height);
  EXPECT_EQ(
      leafSizeAt(YGErrataClassic, percentMinHeight, &first, second).height,
      leafSizeAt(YGErrataClassic, percentMinHeight, nullptr, first).height);
}

TEST(
    YGCacheReusesNearbySizesErrataTest,
    NearbyMinContentOwnerWidthIsWalkedAgain) {
  EXPECT_EQ(20.0F, minContentHeightAfterNearbyOwnerWidth(YGErrataNone));
}

TEST(YGCacheReusesNearbySizesErrataTest, TheErratumReusesNearbyMinContent) {
  EXPECT_EQ(
      10.0F,
      minContentHeightAfterNearbyOwnerWidth(YGErrataCacheReusesNearbySizes));
}
