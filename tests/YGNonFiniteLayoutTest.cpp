/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cmath>
#include <initializer_list>
#include <utility>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

TEST(YGNonFiniteLayoutTest, ChildInsertedUnderHiddenSubtreeIsLaidOut) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef hidden = YGNodeNew();
  YGNodeRef inner = YGNodeNew();
  YGNodeStyleSetDisplay(hidden, YGDisplayNone);
  YGNodeInsertChild(root, hidden, 0);
  YGNodeInsertChild(hidden, inner, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef added = YGNodeNew();
  YGNodeInsertChild(inner, added, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetWidth(added), 0.0f);
  EXPECT_EQ(YGNodeLayoutGetHeight(added), 0.0f);
  YGNodeFreeRecursive(root);
}

namespace {

YGErrata defaultErrata() {
  const YGConfigRef config = YGConfigNew();
  const YGErrata errata = YGConfigGetErrata(config);
  YGConfigFree(config);
  return errata;
}

float rtlItemLeft(YGErrata errata) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, errata);
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(root, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);
  const YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(child, YGDirectionRTL);
  YGNodeStyleSetWidth(child, 10);
  YGNodeStyleSetHeight(child, 10);
  YGNodeStyleSetMarginAuto(child, YGEdgeStart);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const float left = YGNodeLayoutGetLeft(child);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return left;
}

float opposedOwnerItemLeft(YGErrata errata) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, errata);
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(root, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);
  const YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child, 10);
  YGNodeStyleSetHeight(child, 10);
  YGNodeStyleSetMarginAuto(child, YGEdgeLeft);
  YGNodeStyleSetMargin(child, YGEdgeEnd, 5);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionRTL);
  const float left = YGNodeLayoutGetLeft(child);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return left;
}

std::pair<float, float> mixedMarginItemLeftAndWidth(
    YGErrata errata,
    YGDisplay display) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, errata);
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, display);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);
  const YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(item, YGDirectionRTL);
  YGNodeStyleSetMarginAuto(item, YGEdgeLeft);
  YGNodeStyleSetMargin(item, YGEdgeStart, 5);
  const YGNodeRef content = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(content, 20);
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(item, content, 0);
  YGNodeInsertChild(root, item, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const std::pair<float, float> result{
      YGNodeLayoutGetLeft(item), YGNodeLayoutGetWidth(item)};
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return result;
}

} // namespace

TEST(YGFlexAutoMarginErrataTest, MixedMarginsAreReadInTheItemDirection) {
  const std::pair<float, float> fitted{75.0f, 20.0f};
  EXPECT_EQ(mixedMarginItemLeftAndWidth(YGErrataNone, YGDisplayFlex), fitted);
  EXPECT_EQ(mixedMarginItemLeftAndWidth(YGErrataNone, YGDisplayGrid), fitted);
}

TEST(YGFlexAutoMarginErrataTest, ClassicKeepsLegacyMixedMarginDirection) {
  EXPECT_EQ(
      mixedMarginItemLeftAndWidth(YGErrataClassic, YGDisplayFlex),
      (std::pair<float, float>{0.0f, 95.0f}));
  EXPECT_EQ(
      mixedMarginItemLeftAndWidth(YGErrataClassic, YGDisplayGrid),
      (std::pair<float, float>{5.0f, 95.0f}));
}

TEST(
    YGFlexAutoMarginErrataTest,
    ItemDirectionResolvesAutoMarginByDefaultAndNone) {
  EXPECT_EQ(rtlItemLeft(defaultErrata()), 0);
  EXPECT_EQ(rtlItemLeft(YGErrataNone), 0);
}

TEST(YGFlexAutoMarginErrataTest, ClassicKeepsLegacyAutoMarginDirection) {
  EXPECT_EQ(rtlItemLeft(YGErrataClassic), 90);
}

TEST(YGFlexAutoMarginErrataTest, OpposedOwnerAutoMarginFollowsItemByDefault) {
  EXPECT_EQ(opposedOwnerItemLeft(defaultErrata()), 85);
  EXPECT_EQ(opposedOwnerItemLeft(YGErrataNone), 85);
}

TEST(
    YGFlexAutoMarginErrataTest,
    OpposedOwnerAutoMarginStaysFiniteUnderClassic) {
  EXPECT_TRUE(std::isfinite(opposedOwnerItemLeft(YGErrataClassic)));
}

// The auto margin was counted in the owner's direction and filled in the
// container's, so free space was divided by zero and the infinite size reached
// an assertion. The legacy count keeps the two apart, so it needs the guard
TEST(YGFlexAutoMarginErrataTest, OpposedOwnerAutoMarginDoesNotStopTheLayout) {
  for (const YGErrata errata :
       {YGErrataNone, YGErrataFlexAutoMarginUsesContainerDirection}) {
    const YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    const YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetDirection(root, YGDirectionRTL);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRowReverse);
    YGNodeStyleSetAlignItems(root, YGAlignFlexEnd);
    YGNodeStyleSetMinWidth(root, 100);
    const YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetAspectRatio(child, 1);
    YGNodeStyleSetMarginAuto(child, YGEdgeRight);
    YGNodeStyleSetMarginPercent(child, YGEdgeEnd, 10);
    YGNodeInsertChild(root, child, 0);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(root), 100.0f);
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(child), 10.0f);
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// Right to left, `margin-start` takes the right side and the left margin stays
// auto. Legacy counted auto margins in the owner's direction, where `Start`
// hides the left one, so `justify-content` still places the item. Counting it
// in the item's direction while legacy fills it in the container's would leave
// the free space unused
TEST(YGFlexAutoMarginErrataTest, LegacyCountReadsTheOwnerDirection) {
  for (const YGErrata errata :
       {YGErrataNone, YGErrataFlexAutoMarginUsesContainerDirection}) {
    const YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    const YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetJustifyContent(root, YGJustifyFlexEnd);
    YGNodeStyleSetWidth(root, 100);
    const YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetDirection(child, YGDirectionRTL);
    YGNodeStyleSetWidth(child, 20);
    YGNodeStyleSetHeight(child, 10);
    YGNodeStyleSetMarginAuto(child, YGEdgeLeft);
    YGNodeStyleSetMargin(child, YGEdgeStart, 5);
    YGNodeInsertChild(root, child, 0);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(child), 75.0f);
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// The container is right to left and its owner left to right, where `margin-end`
// does not hide the left margin. Legacy counts the auto margin there and does
// not find it when it places the item, so `justify-content` is ignored too
TEST(YGFlexAutoMarginErrataTest, LegacyCountIgnoresTheContainerDirection) {
  for (const auto& [errata, left] :
       {std::pair{YGErrataNone, 5.0f},
        std::pair{YGErrataFlexAutoMarginUsesContainerDirection, 80.0f},
        std::pair{YGErrataClassic, 80.0f}}) {
    const YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    const YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetDirection(root, YGDirectionRTL);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetJustifyContent(root, YGJustifyFlexEnd);
    YGNodeStyleSetWidth(root, 100);
    const YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(child, 20);
    YGNodeStyleSetHeight(child, 10);
    YGNodeStyleSetMarginAuto(child, YGEdgeLeft);
    YGNodeStyleSetMargin(child, YGEdgeEnd, 5);
    YGNodeInsertChild(root, child, 0);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(child), left) << "errata " << errata;
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// The free space goes to the right of a right-to-left item with an auto
// `margin-start`, so it moves the item after it. Chrome 159 gives 0 and 80
TEST(YGFlexAutoMarginErrataTest, AutoMarginAfterAnItemMovesTheNextOne) {
  const YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 100);
  for (size_t i = 0; i < 2; ++i) {
    const YGNodeRef item = YGNodeNew();
    YGNodeStyleSetWidth(item, 20);
    YGNodeStyleSetHeight(item, 10);
    YGNodeInsertChild(root, item, i);
  }
  YGNodeStyleSetDirection(YGNodeGetChild(root, 0), YGDirectionRTL);
  YGNodeStyleSetMarginAuto(YGNodeGetChild(root, 0), YGEdgeStart);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(YGNodeGetChild(root, 0)), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetLeft(YGNodeGetChild(root, 1)), 80.0f);
  YGNodeFreeRecursive(root);
}

// An item reads its margins in its own direction only while one is auto
TEST(YGFlexAutoMarginErrataTest, AutoMarginSetBackLeavesNoTrace) {
  const auto leftAfter = [](bool wasAuto) {
    const YGNodeRef root = YGNodeNew();
    YGNodeStyleSetDisplay(root, YGDisplayGrid);
    YGNodeStyleSetWidth(root, 100);
    const YGNodeRef item = YGNodeNew();
    YGNodeStyleSetDirection(item, YGDirectionRTL);
    YGNodeStyleSetWidth(item, 20);
    YGNodeStyleSetHeight(item, 10);
    if (wasAuto) {
      YGNodeStyleSetMarginAuto(item, YGEdgeStart);
    }
    YGNodeStyleSetMargin(item, YGEdgeStart, 5);
    YGNodeInsertChild(root, item, 0);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    const float left = YGNodeLayoutGetLeft(item);
    YGNodeFreeRecursive(root);
    return left;
  };
  EXPECT_EQ(leftAfter(true), leftAfter(false));
}
