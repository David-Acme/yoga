/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

// gentest does not emit `min-height: 0`, which like `overflow: hidden` leaves
// an item with no automatic minimum size.
TEST(YogaTest, grid_zero_fr_row_of_item_with_zero_min_height) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetGridTemplateRowsCount(root, 1);
  YGNodeStyleSetGridTemplateRow(root, 0, YGGridTrackTypeFr, 0);

  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetMinHeight(item, 0);
  YGNodeInsertChild(root, item, 0);

  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetHeight(content, 50);
  YGNodeInsertChild(item, content, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetHeight(root));
  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetHeight(item));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetHeight(content));

  YGNodeFreeRecursive(root);
}

static YGNodeRef insertBox(YGNodeRef owner, float width, float height) {
  YGNodeRef box = YGNodeNewWithConfig(YGNodeGetConfig(owner));
  YGNodeStyleSetWidth(box, width);
  YGNodeStyleSetHeight(box, height);
  YGNodeInsertChild(owner, box, YGNodeGetChildCount(owner));
  return box;
}

// flex-direction and flex-wrap do not apply to a grid container, so its
// min-content width is that of its columns: the widest item of one column, the
// sum of the items of one row. Chrome 159 gives 30 and 60.
TEST(YogaTest, grid_min_content_width_ignores_flex_direction_and_wrap) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);

  for (const YGGridAutoFlow flow : {YGGridAutoFlowRow, YGGridAutoFlowColumn}) {
    for (const YGFlexDirection direction :
         {YGFlexDirectionColumn,
          YGFlexDirectionColumnReverse,
          YGFlexDirectionRow,
          YGFlexDirectionRowReverse}) {
      for (const YGWrap wrap : {YGWrapNoWrap, YGWrapWrap}) {
        YGNodeRef root = YGNodeNewWithConfig(config);
        YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
        YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
        YGNodeStyleSetWidth(root, 10);

        YGNodeRef grid = YGNodeNewWithConfig(config);
        YGNodeStyleSetDisplay(grid, YGDisplayGrid);
        YGNodeStyleSetGridAutoFlow(grid, flow);
        YGNodeStyleSetFlexDirection(grid, direction);
        YGNodeStyleSetFlexWrap(grid, wrap);
        YGNodeStyleSetFlexShrink(grid, 1);
        YGNodeInsertChild(root, grid, 0);
        insertBox(grid, 30, 10);
        insertBox(grid, 30, 10);

        YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

        EXPECT_EQ(
            flow == YGGridAutoFlowRow ? 30.0f : 60.0f,
            YGNodeLayoutGetWidth(grid))
            << flow << ' ' << direction << ' ' << wrap;

        YGNodeFreeRecursive(root);
      }
    }
  }

  YGConfigFree(config);
}

static YGSize sixtyWide(
    YGNodeConstRef,
    float width,
    YGMeasureMode mode,
    float,
    YGMeasureMode) {
  const float wrapped =
      mode == YGMeasureModeUndefined || width >= 60 ? 60 : width;
  return {wrapped, wrapped < 60 ? 20.0f : 10.0f};
}

// The flex base size of a row's item is its max-content width (css-flexbox-1
// §9.2, step 3E), and a grid item has no flex-direction to change that. Chrome
// 159 gives 60 by 10, the item not shrinking.
TEST(YogaTest, grid_in_a_row_is_max_content_wide_whatever_its_flex_direction) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);

  for (const YGFlexDirection direction :
       {YGFlexDirectionColumn,
        YGFlexDirectionColumnReverse,
        YGFlexDirectionRow,
        YGFlexDirectionRowReverse}) {
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 40);

    YGNodeRef row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeInsertChild(root, row, 0);

    YGNodeRef grid = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(grid, YGDisplayGrid);
    YGNodeStyleSetFlexDirection(grid, direction);
    YGNodeInsertChild(row, grid, 0);

    YGNodeRef text = YGNodeNewWithConfig(config);
    YGNodeSetMeasureFunc(text, sixtyWide);
    YGNodeStyleSetOverflow(text, YGOverflowScroll);
    YGNodeInsertChild(grid, text, 0);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(60.0f, YGNodeLayoutGetWidth(grid)) << direction;
    EXPECT_EQ(10.0f, YGNodeLayoutGetHeight(grid)) << direction;

    YGNodeFreeRecursive(root);
  }

  YGConfigFree(config);
}

// A wrapping row sized to fit its content is no narrower than its widest item,
// which it finds by the min-content walk under every errata setting, Classic
// included, once ExperimentalFeature::WebFlexBasis gives it row contributions.
// A grid's items make one column there; a flex row's still add up.
TEST(YogaTest, wrapping_row_is_as_wide_as_its_grid_item_under_classic) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataClassic);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);

  for (const YGDisplay display : {YGDisplayGrid, YGDisplayFlex}) {
    for (const YGFlexDirection direction :
         {YGFlexDirectionColumn, YGFlexDirectionRow}) {
      YGNodeRef root = YGNodeNewWithConfig(config);
      YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
      YGNodeStyleSetWidth(root, 50);

      YGNodeRef row = YGNodeNewWithConfig(config);
      YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
      YGNodeStyleSetFlexWrap(row, YGWrapWrap);
      YGNodeInsertChild(root, row, 0);

      YGNodeRef flexible = YGNodeNewWithConfig(config);
      YGNodeStyleSetHeight(flexible, 10);
      YGNodeStyleSetFlexBasis(flexible, 10);
      YGNodeStyleSetFlexGrow(flexible, 1);
      YGNodeStyleSetFlexShrink(flexible, 1);
      YGNodeInsertChild(row, flexible, 0);
      insertBox(flexible, 20, 10);

      YGNodeRef container = YGNodeNewWithConfig(config);
      YGNodeStyleSetDisplay(container, display);
      YGNodeStyleSetFlexDirection(container, direction);
      YGNodeInsertChild(row, container, 1);
      insertBox(container, 60, 10);
      insertBox(container, 60, 10);

      YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

      const bool addsUp =
          display == YGDisplayFlex && direction == YGFlexDirectionRow;
      EXPECT_EQ(addsUp ? 120.0f : 60.0f, YGNodeLayoutGetWidth(row))
          << display << ' ' << direction;

      YGNodeFreeRecursive(root);
    }
  }

  YGConfigFree(config);
}

// Items of a grid fill one row only where it states no second one: rows, a
// repeat or areas. Grid lanes with one row and no columns stack their items
// along it. The widths are those of Chrome 159.
TEST(YogaTest, grid_min_content_width_of_one_row_and_of_more) {
  enum class Rows {
    One,
    Dense,
    Two,
    Repeated,
    Areas,
    Lanes,
    LanesWithColumn,
    LanesWithoutRow,
  };
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);

  for (const Rows rows :
       {Rows::One,
        Rows::Dense,
        Rows::Two,
        Rows::Repeated,
        Rows::Areas,
        Rows::Lanes,
        Rows::LanesWithColumn,
        Rows::LanesWithoutRow}) {
    const bool lanes = rows >= Rows::Lanes;
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
    YGNodeStyleSetWidth(root, 10);

    YGNodeRef grid = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(grid, lanes ? YGDisplayGridLanes : YGDisplayGrid);
    YGNodeStyleSetFlexShrink(grid, 1);
    YGNodeInsertChild(root, grid, 0);
    insertBox(grid, 30, 10);
    insertBox(grid, 30, 10);

    if (!lanes) {
      YGNodeStyleSetGridAutoFlow(
          grid,
          rows == Rows::Dense ? YGGridAutoFlowColumnDense
                              : YGGridAutoFlowColumn);
    }
    if (rows == Rows::Areas) {
      YGNodeStyleSetGridTemplateAreasCount(grid, 2, 1, 0);
    } else if (rows != Rows::LanesWithoutRow) {
      const size_t count = rows == Rows::Two ? 2 : 1;
      YGNodeStyleSetGridTemplateRowsCount(grid, count);
      for (size_t i = 0; i < count; i++) {
        YGNodeStyleSetGridTemplateRow(grid, i, YGGridTrackTypePoints, 10);
      }
    }
    if (rows == Rows::Repeated) {
      YGNodeStyleSetGridTemplateRowsAutoRepeat(
          grid, YGGridAutoRepeatAutoFill, 0, 1);
      YGNodeStyleSetHeight(grid, 20);
    }
    if (rows == Rows::LanesWithColumn) {
      YGNodeStyleSetGridTemplateColumnsCount(grid, 1);
      YGNodeStyleSetGridTemplateColumn(grid, 0, YGGridTrackTypeAuto, 0);
    }

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    const bool isOneRow =
        rows == Rows::One || rows == Rows::Dense || rows == Rows::Lanes;
    EXPECT_EQ(isOneRow ? 60.0f : 30.0f, YGNodeLayoutGetWidth(grid))
        << static_cast<int>(rows);

    YGNodeFreeRecursive(root);
  }

  YGConfigFree(config);
}

// Grid lanes share baselines as a grid does: flex-direction, column by default,
// does not turn align-self: baseline into flex-start
TEST(YogaTest, baseline_alignment_in_grid_lanes_ignores_flex_direction) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  for (const YGDisplay display : {YGDisplayGrid, YGDisplayGridLanes}) {
    YGNodeRef row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignBaseline);
    YGNodeStyleSetWidth(row, 100);
    YGNodeRef box = insertBox(row, 10, 20);
    YGNodeRef grid = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(grid, display);
    YGNodeStyleSetGridTemplateColumnsCount(grid, 2);
    for (size_t i = 0; i < 2; i++) {
      YGNodeStyleSetGridTemplateColumn(grid, i, YGGridTrackTypePoints, 20);
    }
    YGNodeInsertChild(row, grid, 1);
    insertBox(grid, 10, 10);
    YGNodeStyleSetAlignSelf(insertBox(grid, 10, 30), YGAlignBaseline);

    YGNodeCalculateLayout(row, YGUndefined, YGUndefined, YGDirectionLTR);

    // The second item's baseline, 30, is the container's
    EXPECT_EQ(10.0f, YGNodeLayoutGetTop(box)) << display;
    EXPECT_EQ(0.0f, YGNodeLayoutGetTop(grid)) << display;

    YGNodeFreeRecursive(row);
  }
  YGConfigFree(config);
}
