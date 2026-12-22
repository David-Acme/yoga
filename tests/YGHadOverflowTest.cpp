/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <vector>

using namespace ::testing;

class YogaTest_HadOverflowTests : public Test {
 protected:
  YogaTest_HadOverflowTests() : config(YGConfigNew()) {
    root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 200);
    YGNodeStyleSetHeight(root, 100);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
    YGNodeStyleSetFlexWrap(root, YGWrapNoWrap);
  }

  ~YogaTest_HadOverflowTests() override {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  YGNodeRef root;
  YGConfigRef config;
};

TEST_F(
    YogaTest_HadOverflowTests,
    children_overflow_no_wrap_and_no_flex_children) {
  YGNodeRef child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child0, 80);
  YGNodeStyleSetHeight(child0, 40);
  YGNodeStyleSetMargin(child0, YGEdgeTop, 10);
  YGNodeStyleSetMargin(child0, YGEdgeBottom, 15);
  YGNodeInsertChild(root, child0, 0);
  YGNodeRef child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child1, 80);
  YGNodeStyleSetHeight(child1, 40);
  YGNodeStyleSetMargin(child1, YGEdgeBottom, 5);
  YGNodeInsertChild(root, child1, 1);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(
    YogaTest_HadOverflowTests,
    spacing_overflow_no_wrap_and_no_flex_children) {
  YGNodeRef child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child0, 80);
  YGNodeStyleSetHeight(child0, 40);
  YGNodeStyleSetMargin(child0, YGEdgeTop, 10);
  YGNodeStyleSetMargin(child0, YGEdgeBottom, 10);
  YGNodeInsertChild(root, child0, 0);
  YGNodeRef child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child1, 80);
  YGNodeStyleSetHeight(child1, 40);
  YGNodeStyleSetMargin(child1, YGEdgeBottom, 5);
  YGNodeInsertChild(root, child1, 1);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, flex_line_overflow_tolerates_rounding) {
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 2999.7f);

  for (size_t i = 0; i < 9; i++) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(child, 333.3f);
    YGNodeInsertChild(root, child, i);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));

  YGConfigSetErrata(config, YGErrataNone);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));

  YGNodeStyleSetGap(root, YGGutterColumn, 0.0001f);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(root));

  YGNodeStyleSetGap(root, YGGutterColumn, 0.0f);
  YGNodeStyleSetMargin(YGNodeGetChild(root, 0), YGEdgeLeft, 0.0008f);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, flex_line_tolerates_rounding_in_long_lines) {
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 1665.0f);

  for (size_t i = 0; i < 50; ++i) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(child, 33.3f);
    YGNodeInsertChild(root, child, i);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, flex_line_tolerates_rounded_inputs) {
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 0.45f);

  for (size_t i = 0; i < 3; ++i) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(child, 0.15f);
    YGNodeInsertChild(root, child, i);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, flex_line_overflow_beyond_rounding) {
  YGNodeRef column = YGNodeNewWithConfig(config);
  YGNodeStyleSetJustifyContent(column, YGJustifyCenter);
  YGNodeInsertChild(root, column, 0);

  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(item, YGFlexDirectionRow);
  YGNodeStyleSetHeightPercent(item, 150);
  YGNodeStyleSetMaxHeightPercent(item, 60);
  YGNodeInsertChild(column, item, 0);

  YGNodeRef content = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(content, 20);
  YGNodeInsertChild(item, content, 0);

  YGNodeStyleSetHeightAuto(root);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_EQ(20, YGNodeLayoutGetHeight(column));
  ASSERT_EQ(-5, YGNodeLayoutGetTop(item));
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(column));
}

TEST_F(YogaTest_HadOverflowTests, flex_line_overflow_past_float_range) {
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);

  for (size_t i = 0; i < 2; ++i) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(child, 3e38f);
    YGNodeInsertChild(root, child, i);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, flex_line_tolerates_rounding_when_shrinking) {
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 25);

  for (const float basis : {10.0f, 100.0f}) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexBasis(child, basis);
    YGNodeStyleSetFlexShrink(child, 1);
    YGNodeInsertChild(root, child, YGNodeGetChildCount(root));
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, no_overflow_no_wrap_and_flex_children) {
  YGNodeRef child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child0, 80);
  YGNodeStyleSetHeight(child0, 40);
  YGNodeStyleSetMargin(child0, YGEdgeTop, 10);
  YGNodeStyleSetMargin(child0, YGEdgeBottom, 10);
  YGNodeInsertChild(root, child0, 0);
  YGNodeRef child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child1, 80);
  YGNodeStyleSetHeight(child1, 40);
  YGNodeStyleSetMargin(child1, YGEdgeBottom, 5);
  YGNodeStyleSetFlexShrink(child1, 1);
  YGNodeInsertChild(root, child1, 1);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, hadOverflow_gets_reset_if_not_logger_valid) {
  YGNodeRef child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child0, 80);
  YGNodeStyleSetHeight(child0, 40);
  YGNodeStyleSetMargin(child0, YGEdgeTop, 10);
  YGNodeStyleSetMargin(child0, YGEdgeBottom, 10);
  YGNodeInsertChild(root, child0, 0);
  YGNodeRef child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child1, 80);
  YGNodeStyleSetHeight(child1, 40);
  YGNodeStyleSetMargin(child1, YGEdgeBottom, 5);
  YGNodeInsertChild(root, child1, 1);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));

  YGNodeStyleSetFlexShrink(child1, 1);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, spacing_overflow_in_nested_nodes) {
  YGNodeRef child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child0, 80);
  YGNodeStyleSetHeight(child0, 40);
  YGNodeStyleSetMargin(child0, YGEdgeTop, 10);
  YGNodeStyleSetMargin(child0, YGEdgeBottom, 10);
  YGNodeInsertChild(root, child0, 0);
  YGNodeRef child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child1, 80);
  YGNodeStyleSetHeight(child1, 40);
  YGNodeInsertChild(root, child1, 1);
  YGNodeRef child1_1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child1_1, 80);
  YGNodeStyleSetHeight(child1_1, 40);
  YGNodeStyleSetMargin(child1_1, YGEdgeBottom, 5);
  YGNodeInsertChild(child1, child1_1, 0);

  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);

  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, grid_tracks_larger_than_container) {
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(root, 1);
  YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 150);
  YGNodeStyleSetGridTemplateRowsCount(root, 1);
  YGNodeStyleSetGridTemplateRow(root, 0, YGGridTrackTypePoints, 150);
  YGNodeInsertChild(root, YGNodeNewWithConfig(config), 0);

  // The row is taller than the container
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));

  YGNodeStyleSetGridTemplateRow(root, 0, YGGridTrackTypePoints, 100);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_FALSE(YGNodeLayoutGetHadOverflow(root));

  // The column is wider than the container
  YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 250);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

// A grid container reports the overflow of an item, as a flex container does
TEST_F(YogaTest_HadOverflowTests, grid_item_overflow_reaches_container) {
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(item, 100);
  YGNodeStyleSetHeight(item, 50);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef content = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(content, 100);
  YGNodeStyleSetHeight(content, 80);
  YGNodeInsertChild(item, content, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(item));
  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(root));
}

TEST(YogaTest, grid_sized_by_its_tracks_with_padding_has_no_overflow) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetPadding(root, YGEdgeAll, 40);
  YGNodeStyleSetGridTemplateColumnsCount(root, 3);
  for (size_t i = 0; i < 3; i++) {
    YGNodeStyleSetGridTemplateColumn(root, i, YGGridTrackTypePoints, 11.1111f);
  }
  YGNodeStyleSetGridTemplateRowsCount(root, 1);
  YGNodeStyleSetGridTemplateRow(root, 0, YGGridTrackTypePoints, 33.3333f);
  for (size_t i = 0; i < 3; i++) {
    YGNodeInsertChild(root, YGNodeNew(), i);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_FALSE(YGNodeLayoutGetHadOverflow(root));

  YGNodeFreeRecursive(root);
}

// A grid of `columnCount` `minmax(1px, <width>)` columns, which share its
// width.
static bool gridOfSharedColumnsHadOverflow(float width, size_t columnCount) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, width);
  YGNodeStyleSetGridTemplateColumnsCount(root, columnCount);
  for (size_t i = 0; i < columnCount; i++) {
    YGNodeStyleSetGridTemplateColumnMinMax(
        root, i, YGGridTrackTypePoints, 1, YGGridTrackTypePoints, width);
    YGNodeInsertChild(root, YGNodeNew(), i);
  }
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const bool hadOverflow = YGNodeLayoutGetHadOverflow(root);
  YGNodeFreeRecursive(root);
  return hadOverflow;
}

TEST(YogaTest, grid_filled_by_its_tracks_has_no_overflow) {
  for (float width :
       {33.3f, 100.0f, 101.0f, 1000.0f, 1234.5f, 4096.0f, 10000.0f, 30000.0f}) {
    for (size_t columnCount = 2; columnCount <= 12; columnCount++) {
      ASSERT_FALSE(gridOfSharedColumnsHadOverflow(width, columnCount))
          << columnCount << " columns in " << width;
    }
  }

  // Six columns of at least 1px do not fit
  ASSERT_TRUE(gridOfSharedColumnsHadOverflow(5.0f, 6));
}

TEST_F(YogaTest_HadOverflowTests, grid_stretched_auto_tracks_have_no_overflow) {
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 110.0f);
  YGNodeStyleSetGridTemplateColumnsCount(root, 6);
  for (size_t i = 0; i < 6; ++i) {
    YGNodeStyleSetGridTemplateColumn(root, i, YGGridTrackTypeAuto, 0);
    YGNodeInsertChild(root, YGNodeNewWithConfig(config), i);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

TEST_F(YogaTest_HadOverflowTests, grid_bounded_aspect_ratio_has_no_overflow) {
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 100.0f);

  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(child, 20.0f);
  YGNodeStyleSetAspectRatio(child, 2.0f);
  YGNodeInsertChild(root, child, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

// A live tree reports the flags of a new tree with the same styles, whatever
// layouts it had before. The parameter is FixFlexBasisFitContent
class YogaTest_HadOverflowHistory : public TestWithParam<bool> {
 protected:
  YogaTest_HadOverflowHistory() : config(YGConfigNew()) {
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureFixFlexBasisFitContent, GetParam());
  }

  ~YogaTest_HadOverflowHistory() override {
    for (auto root : roots) {
      YGNodeFreeRecursive(root);
    }
    YGConfigFree(config);
  }

  YGNodeRef node(YGNodeRef owner = nullptr) {
    const YGNodeRef child = YGNodeNewWithConfig(config);
    if (owner == nullptr) {
      roots.push_back(child);
    } else {
      YGNodeInsertChild(owner, child, YGNodeGetChildCount(owner));
    }
    return child;
  }

  // A 100x100 column holding a 50 tall box with an 80 tall one inside
  struct Boxes {
    YGNodeRef root;
    YGNodeRef box;
    YGNodeRef content;
  };

  Boxes boxes(float contentHeight) {
    const auto root = node();
    YGNodeStyleSetWidth(root, 100);
    YGNodeStyleSetHeight(root, 100);
    const auto box = node(root);
    YGNodeStyleSetHeight(box, 50);
    const auto content = node(box);
    YGNodeStyleSetHeight(content, contentHeight);
    return {root, box, content};
  }

  static void layout(YGNodeRef root) {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  }

  // Every node's flag, in tree order
  static std::vector<bool> flags(YGNodeRef root) {
    std::vector<bool> all{YGNodeLayoutGetHadOverflow(root)};
    for (size_t i = 0; i < YGNodeGetChildCount(root); i++) {
      const auto below = flags(YGNodeGetChild(root, i));
      all.insert(all.end(), below.begin(), below.end());
    }
    return all;
  }

  YGConfigRef config;
  std::vector<YGNodeRef> roots;
};

INSTANTIATE_TEST_SUITE_P(FitContent, YogaTest_HadOverflowHistory, Bool());

static YGSize measure100x300(
    YGNodeConstRef,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  return {
      widthMode == YGMeasureModeExactly ? width : 100,
      heightMode == YGMeasureModeExactly ? height : 300};
}

TEST_P(YogaTest_HadOverflowHistory, container_that_loses_its_children) {
  const auto live = boxes(80);
  layout(live.root);
  ASSERT_TRUE(YGNodeLayoutGetHadOverflow(live.box));
  YGNodeRemoveChild(live.box, live.content);
  YGNodeFree(live.content);
  layout(live.root);

  const auto fresh = node();
  YGNodeStyleSetWidth(fresh, 100);
  YGNodeStyleSetHeight(fresh, 100);
  YGNodeStyleSetHeight(node(fresh), 50);
  layout(fresh);
  EXPECT_EQ(flags(live.root), flags(fresh));
}

TEST_P(YogaTest_HadOverflowHistory, container_that_becomes_a_measured_leaf) {
  const auto live = boxes(80);
  layout(live.root);
  YGNodeRemoveChild(live.box, live.content);
  YGNodeFree(live.content);
  YGNodeSetMeasureFunc(live.box, measure100x300);
  layout(live.root);

  const auto fresh = node();
  YGNodeStyleSetWidth(fresh, 100);
  YGNodeStyleSetHeight(fresh, 100);
  const auto leaf = node(fresh);
  YGNodeStyleSetHeight(leaf, 50);
  YGNodeSetMeasureFunc(leaf, measure100x300);
  layout(fresh);
  EXPECT_EQ(flags(live.root), flags(fresh));
}

// The parent reads the flag of a stretched item after measuring it at a size it
// knows, which lays nothing out
TEST_P(
    YogaTest_HadOverflowHistory,
    parent_of_an_item_measured_at_a_known_size) {
  const auto live = boxes(80);
  layout(live.root);
  YGNodeStyleSetHeight(live.content, 10);
  layout(live.root);

  const auto fresh = boxes(10);
  layout(fresh.root);
  EXPECT_EQ(flags(live.root), flags(fresh.root));
}

TEST_P(YogaTest_HadOverflowHistory, parent_of_display_contents) {
  auto build = [&](float contentHeight) {
    const auto made = boxes(contentHeight);
    const auto contents = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(contents, YGDisplayContents);
    YGNodeRemoveChild(made.box, made.content);
    YGNodeInsertChild(made.box, contents, 0);
    YGNodeInsertChild(contents, made.content, 0);
    return made;
  };
  const auto live = build(80);
  layout(live.root);
  YGNodeStyleSetHeight(live.content, 10);
  layout(live.root);

  const auto fresh = build(10);
  layout(fresh.root);
  EXPECT_EQ(flags(live.root), flags(fresh.root));
}

TEST_P(YogaTest_HadOverflowHistory, clone) {
  const auto original = boxes(80);
  layout(original.root);

  const auto clone = YGNodeClone(original.root);
  roots.push_back(clone);
  const auto box = YGNodeClone(original.box);
  YGNodeSwapChild(clone, box, 0);
  const auto content = YGNodeClone(original.content);
  YGNodeSwapChild(box, content, 0);
  YGNodeStyleSetHeight(content, 10);
  layout(clone);

  const auto fresh = boxes(10);
  layout(fresh.root);
  EXPECT_EQ(flags(clone), flags(fresh.root));
}

// A layout answered from the cache of a box restores its size, and has to
// restore its flag: a flex box is left saying yes, a grid box saying no
TEST_P(YogaTest_HadOverflowHistory, layout_answered_from_the_cache) {
  for (const auto display : {YGDisplayFlex, YGDisplayGrid}) {
    auto build = [&]() {
      const auto root = node();
      YGNodeStyleSetWidthMaxContent(root);
      const auto outer = node(root);
      YGNodeStyleSetDisplay(outer, display);
      const auto middle = node(outer);
      const auto inner = node(middle);
      YGNodeStyleSetHeight(inner, 150);
      YGNodeSetMeasureFunc(node(inner), measure100x300);
      return root;
    };
    const auto live = build();
    YGNodeCalculateLayout(live, 0, YGUndefined, YGDirectionLTR);
    YGNodeCalculateLayout(live, 300, 500, YGDirectionLTR);

    const auto fresh = build();
    YGNodeCalculateLayout(fresh, 300, 500, YGDirectionLTR);
    EXPECT_EQ(flags(live), flags(fresh)) << "display " << display;
  }
}

// A container overflows if one of its items does, also when the item gets its
// size from the container
TEST_P(YogaTest_HadOverflowHistory, container_reports_an_item_of_a_known_size) {
  const auto made = boxes(80);
  layout(made.root);
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.box));
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.root));
}

// The children of a display: contents child are items of the container above it
TEST_P(YogaTest_HadOverflowHistory, container_reports_an_item_under_contents) {
  for (const auto display : {YGDisplayFlex, YGDisplayGrid}) {
    const auto made = boxes(80);
    YGNodeStyleSetDisplay(made.root, display);
    YGNodeRemoveChild(made.root, made.box);
    const auto contents = node(made.root);
    YGNodeStyleSetDisplay(contents, YGDisplayContents);
    YGNodeInsertChild(contents, made.box, 0);
    layout(made.root);
    EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.box)) << display;
    EXPECT_FALSE(YGNodeLayoutGetHadOverflow(contents)) << display;
    EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.root)) << display;
  }
}

// Wrapped and baseline aligned containers lay their items out again when they
// align their lines
TEST_P(YogaTest_HadOverflowHistory, container_that_aligns_lines_reports_items) {
  for (const bool wraps : {true, false}) {
    const auto made = boxes(80);
    YGNodeStyleSetHeightAuto(made.box);
    YGNodeStyleSetMaxHeight(made.box, 50);
    if (wraps) {
      YGNodeStyleSetFlexWrap(made.root, YGWrapWrap);
    } else {
      YGNodeStyleSetFlexDirection(made.root, YGFlexDirectionRow);
      YGNodeStyleSetAlignItems(made.root, YGAlignBaseline);
    }
    layout(made.root);
    EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.box)) << wraps;
    EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.root)) << wraps;
  }
}

TEST_P(YogaTest_HadOverflowHistory, grid_lanes_reports_items) {
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  const auto made = boxes(80);
  YGNodeStyleSetDisplay(made.root, YGDisplayGridLanes);
  layout(made.root);
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.box));
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.root));
}

// A clean item answered from the cache is not visited, and keeps the flag of
// the layout it holds for its dirty parent to read
TEST_P(YogaTest_HadOverflowHistory, clean_item_answered_from_the_cache) {
  const auto made = boxes(80);
  const auto sibling = node(made.root);
  YGNodeStyleSetHeight(sibling, 10);
  layout(made.root);
  YGNodeSetHasNewLayout(made.content, false);
  YGNodeStyleSetHeight(sibling, 20);
  layout(made.root);

  ASSERT_FALSE(YGNodeGetHasNewLayout(made.content));
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.box));
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.root));
}

// An absolute child is not an item: its container does not overflow with it
TEST_P(YogaTest_HadOverflowHistory, absolute_child_does_not_climb) {
  const auto made = boxes(80);
  YGNodeStyleSetPositionType(made.box, YGPositionTypeAbsolute);
  layout(made.root);
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(made.box));
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(made.root));
}

// Text 20 wide in one line of the given height, and two lines when narrower
static YGSize measureTwoLineText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float line = *static_cast<const float*>(YGNodeGetContext(node));
  const bool clamps = widthMode == YGMeasureModeExactly ||
      (widthMode == YGMeasureModeAtMost && width < 20);
  const float used = clamps ? width : 20;
  return {
      used,
      heightMode == YGMeasureModeExactly ? height
          : used < 20 && used > 0        ? 2 * line
                                         : line};
}

// A pass that only measures a node says nothing about the layout it holds
TEST_P(YogaTest_HadOverflowHistory, measure_pass_does_not_set_the_flag) {
  auto build = [&]() {
    const auto root = node();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(root, YGWrapWrapReverse);
    const auto leaf = node(node(root));
    YGNodeSetMeasureFunc(leaf, [](auto...) { return YGSize{0, 300}; });
    return root;
  };
  const auto live = build();
  YGNodeCalculateLayout(live, 50, 50, YGDirectionLTR);
  YGNodeCalculateLayout(live, 500, 50, YGDirectionLTR);

  const auto fresh = build();
  YGNodeCalculateLayout(fresh, 500, 50, YGDirectionLTR);
  EXPECT_EQ(flags(live), flags(fresh));
}

// The first stretch of the item overflows it, the stretch to its line does not
TEST_P(YogaTest_HadOverflowHistory, line_alignment_gives_the_last_flag) {
  YGConfigSetErrata(config, YGErrataNone);
  const auto web = YGConfigNew();
  YGConfigSetUseWebDefaults(web, true);
  float line = 20;
  const auto root = YGNodeNewWithConfig(web);
  YGNodeStyleSetFlexWrap(root, YGWrapWrapReverse);
  const auto box = node(root);
  YGNodeStyleSetAspectRatio(box, 1);
  const auto text = node(box);
  YGNodeSetContext(text, &line);
  YGNodeSetMeasureFunc(text, measureTwoLineText);
  YGNodeCalculateLayout(root, 0, 500, YGDirectionLTR);

  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(box));
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
  YGNodeFreeRecursive(root);
  YGConfigFree(web);
}

// The same in a baseline container, whose line is as tall as the sibling
TEST_P(YogaTest_HadOverflowHistory, baseline_alignment_gives_the_last_flag) {
  const auto root = node();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  const auto box = node(root);
  YGNodeSetMeasureFunc(node(box), measure100x300);
  const auto sibling = node(root);
  YGNodeStyleSetAlignSelf(sibling, YGAlignBaseline);
  YGNodeSetMeasureFunc(sibling, measure100x300);
  YGNodeCalculateLayout(root, YGUndefined, 0, YGDirectionLTR);

  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(box));
  EXPECT_FALSE(YGNodeLayoutGetHadOverflow(root));
}

// Line alignment places an item with an aspect ratio and an auto margin apart
// from the others
TEST_P(YogaTest_HadOverflowHistory, line_alignment_reports_auto_margin_items) {
  YGConfigSetErrata(config, YGErrataNone);
  float line = 10;
  const auto root = node();
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  const auto box = node(root);
  YGNodeStyleSetMarginAuto(box, YGEdgeLeft);
  YGNodeStyleSetAspectRatio(box, 1);
  const auto text = node(box);
  YGNodeSetContext(text, &line);
  YGNodeSetMeasureFunc(text, measureTwoLineText);
  YGNodeCalculateLayout(root, 300, 50, YGDirectionLTR);

  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(box));
  EXPECT_TRUE(YGNodeLayoutGetHadOverflow(root));
}
