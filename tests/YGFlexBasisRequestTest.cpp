/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

// A flex basis comes from the request its container is laid out for, never from
// one an earlier pass stored. The browser values are in
// gentest/fixtures/YGFlexBasisDefiniteTest.html.

// react/yoga#2019
TEST(YogaTest, percent_flex_basis_is_resolved_again_after_resize) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef percentBasis = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(percentBasis, 50);
  YGNodeStyleSetFlexShrink(percentBasis, 1);
  YGNodeStyleSetHeight(percentBasis, 10);
  YGNodeInsertChild(root, percentBasis, 0);

  YGNodeRef pointBasis = YGNodeNew();
  YGNodeStyleSetFlexBasis(pointBasis, 100);
  YGNodeStyleSetFlexShrink(pointBasis, 1);
  YGNodeStyleSetHeight(pointBasis, 10);
  YGNodeInsertChild(root, pointBasis, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(root, 200);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetWidth(percentBasis));
  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetLeft(pointBasis));
  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetWidth(pointBasis));

  YGNodeFreeRecursive(root);
}

static YGSize measureWrappingText(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float maxWidth = widthMode == YGMeasureModeUndefined
      ? std::numeric_limits<float>::infinity()
      : width;
  const float lines = std::isfinite(maxWidth) && maxWidth > 0
      ? std::ceil(2000.0f / maxWidth)
      : 1.0f;
  const float naturalHeight = lines * 20.0f;

  YGSize size{std::isfinite(maxWidth) ? maxWidth : 2000.0f, naturalHeight};
  if (heightMode == YGMeasureModeExactly) {
    size.height = height;
  } else if (heightMode == YGMeasureModeAtMost && naturalHeight > height) {
    size.height = height;
  }
  if (widthMode == YGMeasureModeExactly) {
    size.width = width;
  }
  return size;
}

static void layoutAtSize(YGNodeRef root, float width, float height) {
  YGNodeStyleSetMinWidth(root, width);
  YGNodeStyleSetMaxWidth(root, width);
  YGNodeStyleSetMinHeight(root, height);
  YGNodeStyleSetMaxHeight(root, height);
  YGNodeCalculateLayout(root, width, height, YGDirectionLTR);
}

// react/yoga#2020. The wrappers let an ancestor's measurement cache answer for
// the whole subtree during the max-content pass, which skips the measurement
// that would refresh a stored basis
TEST(YogaTest, measured_flex_basis_is_not_reused_after_relayout_at_new_size) {
  YGNodeRef root = YGNodeNew();

  YGNodeRef scrollView = YGNodeNew();
  YGNodeStyleSetOverflow(scrollView, YGOverflowScroll);
  YGNodeStyleSetFlexGrow(scrollView, 1);
  YGNodeStyleSetFlexShrink(scrollView, 1);
  YGNodeInsertChild(root, scrollView, 0);

  YGNodeRef contentContainer = YGNodeNew();
  YGNodeInsertChild(scrollView, contentContainer, 0);

  YGNodeRef autoHeightColumn = YGNodeNew();
  YGNodeInsertChild(contentContainer, autoHeightColumn, 0);

  YGNodeRef flexColumn = YGNodeNew();
  YGNodeStyleSetFlex(flexColumn, 1);
  YGNodeInsertChild(autoHeightColumn, flexColumn, 0);

  YGNodeRef fixedSibling = YGNodeNew();
  YGNodeStyleSetHeight(fixedSibling, 24);
  YGNodeInsertChild(flexColumn, fixedSibling, 0);

  YGNodeRef wrapper0 = YGNodeNew();
  YGNodeInsertChild(flexColumn, wrapper0, 1);

  YGNodeRef wrapper1 = YGNodeNew();
  YGNodeInsertChild(wrapper0, wrapper1, 0);

  YGNodeRef text = YGNodeNew();
  YGNodeStyleSetFlex(text, 1);
  YGNodeSetMeasureFunc(text, measureWrappingText);
  YGNodeInsertChild(wrapper1, text, 0);

  layoutAtSize(root, 400, 800);
  const float portraitHeight = YGNodeLayoutGetHeight(text);

  layoutAtSize(root, 800, 400);
  layoutAtSize(root, 400, 800);

  ASSERT_FLOAT_EQ(portraitHeight, YGNodeLayoutGetHeight(text));
  ASSERT_FLOAT_EQ(
      YGNodeLayoutGetHeight(wrapper0), YGNodeLayoutGetHeight(wrapper1));

  YGNodeFreeRecursive(root);
}

// A percentage basis two boxes down, the inner box in flow or out of it, gives
// after one layout what a fresh tree gives.
// `nacar/oracle/test/FlexBasisHistoryTest.cpp` tries every chain of boxes
TEST(YogaTest, flex_basis_does_not_depend_on_earlier_layouts) {
  constexpr std::array<float, 3> Sizes = {YGUndefined, 102.0f, 59.0f};
  constexpr int Requests = 9;
  for (const auto position : {YGPositionTypeRelative, YGPositionTypeAbsolute}) {
    // Returns the boxes of the chain after layouts at each of the requests
    const auto boxesAfter = [&](std::initializer_list<int> requests) {
      std::array<YGNodeRef, 4> nodes{};
      for (size_t i = 0; i < nodes.size(); ++i) {
        nodes[i] = YGNodeNew();
        if (i > 0) {
          YGNodeInsertChild(nodes[i - 1], nodes[i], 0);
        }
      }
      YGNodeStyleSetPositionType(nodes[2], position);
      YGNodeStyleSetFlexBasisPercent(nodes[3], 40);
      YGNodeRef leaf = YGNodeNew();
      YGNodeStyleSetWidth(leaf, 10);
      YGNodeStyleSetHeight(leaf, 10);
      YGNodeInsertChild(nodes[3], leaf, 0);

      for (const int request : requests) {
        YGNodeCalculateLayout(
            nodes[0], Sizes[request / 3], Sizes[request % 3], YGDirectionLTR);
      }
      std::array<float, 16> boxes{};
      for (size_t i = 0; i < nodes.size(); ++i) {
        boxes[i * 4] = YGNodeLayoutGetLeft(nodes[i]);
        boxes[i * 4 + 1] = YGNodeLayoutGetTop(nodes[i]);
        boxes[i * 4 + 2] = YGNodeLayoutGetWidth(nodes[i]);
        boxes[i * 4 + 3] = YGNodeLayoutGetHeight(nodes[i]);
      }
      YGNodeFreeRecursive(nodes[0]);
      return boxes;
    };

    for (int first = 0; first < Requests; ++first) {
      for (int second = 0; second < Requests; ++second) {
        EXPECT_EQ(boxesAfter({second}), boxesAfter({first, second}))
            << "position " << position << " requests " << first << " "
            << second;
      }
    }
  }
}

// The eight cases of the gentest fixture, with the errata that keep the flex
// basis Yoga computed before
TEST(YogaTest, classic_errata_keep_the_flex_basis_of_a_column) {
  struct Case {
    bool definiteOwner;
    float percentOrFlex;
    int style;
    float column;
    float first;
    float second;
  };
  // style: 0 points, 1 percent, 2 flex
  const std::array<Case, 8> cases = {{
      {false, 0, 0, 300, 175, 125},
      {false, 0, 1, 300, 175, 125},
      {false, 50, 1, 300, 175, 125},
      {false, 1, 2, 300, 175, 125},
      {true, 0, 0, 300, 150, 150},
      {true, 0, 1, 300, 150, 150},
      {true, 50, 1, 1000, 500, 500},
      {true, 1, 2, 300, 150, 150},
  }};
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataClassic);
  for (const Case& test : cases) {
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 100);
    if (test.definiteOwner) {
      YGNodeStyleSetHeight(root, 1000);
    }
    YGNodeRef column = YGNodeNewWithConfig(config);
    YGNodeStyleSetMinHeight(column, 300);
    YGNodeInsertChild(root, column, 0);
    std::array<YGNodeRef, 2> items{};
    for (size_t i = 0; i < items.size(); ++i) {
      items[i] = YGNodeNewWithConfig(config);
      if (test.style == 2) {
        YGNodeStyleSetFlex(items[i], test.percentOrFlex);
      } else {
        YGNodeStyleSetFlexGrow(items[i], 1);
        if (test.style == 0) {
          YGNodeStyleSetFlexBasis(items[i], test.percentOrFlex);
        } else {
          YGNodeStyleSetFlexBasisPercent(items[i], test.percentOrFlex);
        }
      }
      YGNodeRef content = YGNodeNewWithConfig(config);
      YGNodeStyleSetHeight(content, i == 0 ? 100.0f : 50.0f);
      YGNodeInsertChild(items[i], content, 0);
      YGNodeInsertChild(column, items[i], i);
    }

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_FLOAT_EQ(test.column, YGNodeLayoutGetHeight(column));
    EXPECT_FLOAT_EQ(test.first, YGNodeLayoutGetHeight(items[0]));
    EXPECT_FLOAT_EQ(test.second, YGNodeLayoutGetHeight(items[1]));
    YGNodeFreeRecursive(root);
  }
  YGConfigFree(config);
}

// The erratum keeps a stored basis, so a layout depends on the ones before it
TEST(YogaTest, errata_keep_a_flex_basis_between_layouts) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexBasisKeptBetweenPasses);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);

  YGNodeRef percentBasis = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(percentBasis, 50);
  YGNodeInsertChild(root, percentBasis, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetWidth(root, 200);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  // ContentSizedPercentWidthUnresolved, on by default, makes a percentage
  // basis keep the value of the first layout
  ASSERT_FLOAT_EQ(150, YGNodeLayoutGetWidth(percentBasis));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Two items with contents of 100 and 20 in a box measured with no main size. A
// row counts each item's contribution (css-flexbox-1 §9.9.1): its content,
// capped by a length basis if it cannot grow and floored by it if it cannot
// shrink. A column is sized from its flex bases. The values are Chrome's with
// `min-width: 0` and `min-height: 0`.
TEST(YogaTest, a_box_measured_with_no_main_size_counts_length_bases) {
  struct Case {
    bool column;
    float grow;
    float shrink;
    float basis; // none: `flex: 1` on both items
    float box;
    float first;
    float second;
  };
  const std::array<Case, 14> cases = {{
      {false, 0, 0, 30, 50, 30, 20},
      {false, 1, 0, 30, 120, 100, 20},
      {false, 0, 1, 30, 50, 30, 20},
      {false, 0, 0, 200, 220, 200, 20},
      {false, 0, 1, 200, 120, 100, 20},
      {false, 1, 0, 200, 220, 200, 20},
      {false, 0, 0, YGUndefined, 120, 60, 60},
      {true, 0, 0, 30, 50, 30, 20},
      {true, 1, 0, 30, 50, 30, 20},
      {true, 0, 1, 30, 50, 30, 20},
      {true, 0, 0, 200, 220, 200, 20},
      {true, 0, 1, 200, 220, 200, 20},
      {true, 1, 0, 200, 220, 200, 20},
      {true, 0, 0, YGUndefined, 120, 100, 20},
  }};
  for (const Case& test : cases) {
    SCOPED_TRACE(
        std::string(test.column ? "column" : "row") + " grow " +
        std::to_string(test.grow) + " shrink " + std::to_string(test.shrink) +
        " basis " + std::to_string(test.basis));
    const auto direction =
        test.column ? YGFlexDirectionColumn : YGFlexDirectionRow;
    YGNodeRef root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, direction);
    YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
    YGNodeRef box = YGNodeNew();
    YGNodeStyleSetFlexDirection(box, direction);
    YGNodeInsertChild(root, box, 0);
    std::array<YGNodeRef, 2> items{};
    for (size_t i = 0; i < items.size(); ++i) {
      items[i] = YGNodeNew();
      YGNodeRef content = YGNodeNew();
      const float size = i == 0 ? 100.0f : 20.0f;
      YGNodeStyleSetWidth(content, test.column ? 10 : size);
      YGNodeStyleSetHeight(content, test.column ? size : 10);
      YGNodeInsertChild(items[i], content, 0);
      YGNodeInsertChild(box, items[i], i);
      if (std::isnan(test.basis)) {
        YGNodeStyleSetFlex(items[i], 1);
      } else if (i == 0) {
        YGNodeStyleSetFlexBasis(items[i], test.basis);
        YGNodeStyleSetFlexGrow(items[i], test.grow);
        YGNodeStyleSetFlexShrink(items[i], test.shrink);
      }
    }

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    const auto size =
        test.column ? YGNodeLayoutGetHeight : YGNodeLayoutGetWidth;
    EXPECT_FLOAT_EQ(test.box, size(box));
    EXPECT_FLOAT_EQ(test.first, size(items[0]));
    EXPECT_FLOAT_EQ(test.second, size(items[1]));
    YGNodeFreeRecursive(root);
  }
}

// A scroll view's content has no height and `flex: 1` children. Its height is
// indefinite under a root with no height, so the children keep their contents,
// and definite as an item of a scroll container with a definite height
// (css-flexbox-1 §9.8), so they share it, as in Chrome with `min-height: 0`.
TEST(YogaTest, flex_one_children_of_a_scroll_content_column) {
  for (const bool sized : {false, true}) {
    SCOPED_TRACE(sized ? "root height 300" : "root height auto");
    YGNodeRef root = YGNodeNew();
    YGNodeStyleSetWidth(root, 100);
    if (sized) {
      YGNodeStyleSetHeight(root, 300);
    }
    YGNodeRef scroll = YGNodeNew();
    YGNodeStyleSetFlex(scroll, 1);
    YGNodeStyleSetOverflow(scroll, YGOverflowScroll);
    YGNodeInsertChild(root, scroll, 0);
    YGNodeRef content = YGNodeNew();
    YGNodeInsertChild(scroll, content, 0);
    std::array<YGNodeRef, 2> items{};
    for (size_t i = 0; i < items.size(); ++i) {
      items[i] = YGNodeNew();
      YGNodeStyleSetFlex(items[i], 1);
      YGNodeRef leaf = YGNodeNew();
      YGNodeStyleSetHeight(leaf, i == 0 ? 100.0f : 20.0f);
      YGNodeInsertChild(items[i], leaf, 0);
      YGNodeInsertChild(content, items[i], i);
    }

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_FLOAT_EQ(120, YGNodeLayoutGetHeight(content));
    EXPECT_FLOAT_EQ(sized ? 60.0f : 100.0f, YGNodeLayoutGetHeight(items[0]));
    EXPECT_FLOAT_EQ(sized ? 60.0f : 20.0f, YGNodeLayoutGetHeight(items[1]));
    YGNodeFreeRecursive(root);
  }
}

// The max-content pass stores the content of an item with a percentage basis;
// with the errata that keep a stored basis, the layout at the width it gives
// still resolves the percentage
TEST(YogaTest, classic_errata_resolve_a_percent_basis_at_a_max_content_width) {
  for (const YGErrata errata : {YGErrataNone, YGErrataClassic}) {
    YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 500);
    YGNodeRef row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetWidthMaxContent(row);
    YGNodeInsertChild(root, row, 0);
    std::array<YGNodeRef, 2> items{};
    for (size_t i = 0; i < items.size(); ++i) {
      items[i] = YGNodeNewWithConfig(config);
      YGNodeRef content = YGNodeNewWithConfig(config);
      YGNodeStyleSetWidth(content, i == 0 ? 100.0f : 20.0f);
      YGNodeStyleSetHeight(content, 10);
      YGNodeInsertChild(items[i], content, 0);
      YGNodeInsertChild(row, items[i], i);
    }
    YGNodeStyleSetFlexBasisPercent(items[0], 50);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_FLOAT_EQ(120.0f, YGNodeLayoutGetWidth(row)) << errata;
    EXPECT_FLOAT_EQ(60.0f, YGNodeLayoutGetWidth(items[0])) << errata;

    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// A row sized by its content measures the column with its item's content as the
// item's contribution. The pass that has a main size starts from the flex basis
// again, under WebFlexBasis too: Chrome with `min-height: 0` gives 10. The
// errata that keep a stored basis give the contribution
TEST(YogaTest, web_flex_basis_is_not_the_contribution_of_an_earlier_pass) {
  const std::array<std::pair<YGErrata, float>, 2> cases = {
      {{YGConfigGetErrata(YGConfigGetDefault()), 10.0f},
       {YGErrataClassic, 20.0f}}};
  for (const auto& [errata, height] : cases) {
    YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureWebFlexBasis, true);
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignFlexStart);
    YGNodeInsertChild(root, row, 0);
    YGNodeRef column = YGNodeNewWithConfig(config);
    YGNodeInsertChild(row, column, 0);
    YGNodeRef item = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexBasis(item, 10);
    YGNodeStyleSetFlexGrow(item, 1);
    YGNodeInsertChild(column, item, 0);
    YGNodeRef content = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(content, 20);
    YGNodeStyleSetHeight(content, 20);
    YGNodeInsertChild(item, content, 0);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_FLOAT_EQ(height, YGNodeLayoutGetHeight(item)) << errata;

    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// An unresolved percentage basis in a column is the item's content, not its
// height (css-flexbox-1 §7.2.3). The errata that keep a stored basis take the
// height, as `auto` would
TEST(YogaTest, unresolved_percent_basis_of_a_column_is_not_the_height) {
  const std::array<std::pair<YGErrata, float>, 3> cases = {
      {{YGConfigGetErrata(YGConfigGetDefault()), 0.0f},
       {YGErrataNone, 0.0f},
       {YGErrataFlexBasisKeptBetweenPasses, 116.0f}}};
  for (const auto& [errata, height] : cases) {
    YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, errata);
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef item = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexBasisPercent(item, 50);
    YGNodeStyleSetHeight(item, 116);
    YGNodeInsertChild(root, item, 0);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_FLOAT_EQ(height, YGNodeLayoutGetHeight(item)) << errata;
    EXPECT_FLOAT_EQ(height, YGNodeLayoutGetHeight(root)) << errata;

    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// A calculation started on a node with an owner has no pass of that owner: the
// height given to it is definite, whatever an earlier layout found for the
// owner
TEST(YogaTest, percent_flex_basis_of_a_calculation_started_on_a_subtree) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef column = YGNodeNew();
  YGNodeInsertChild(root, column, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(column, item, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(item, content, 0);

  YGNodeCalculateLayout(root, 100, YGUndefined, YGDirectionLTR);
  ASSERT_EQ(10.0f, YGNodeLayoutGetHeight(item));
  YGNodeCalculateLayout(column, 100, 200, YGDirectionLTR);
  EXPECT_EQ(100.0f, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
}

// An item marks its column as read without asking for its definiteness. The
// column's cached result still holds the value of its own request, so a later
// request that differs in it is not answered from that result
TEST(YogaTest, cached_result_of_a_column_holds_its_definiteness) {
  const auto build = [] {
    std::array<YGNodeRef, 7> node{};
    for (auto& n : node) {
      n = YGNodeNew();
    }
    const auto [root, grid, column, box, wrap, half, row] = node;
    YGNodeStyleSetFlexGrow(root, 1);
    YGNodeStyleSetMinHeight(root, 30);
    YGNodeStyleSetDisplay(grid, YGDisplayGrid);
    YGNodeStyleSetAlignItems(grid, YGAlignBaseline);
    YGNodeStyleSetWidth(grid, 40);
    YGNodeStyleSetFlexBasisPercent(column, 50);
    YGNodeStyleSetFlexDirection(wrap, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(wrap, YGWrapWrap);
    YGNodeStyleSetWidth(wrap, 40);
    YGNodeStyleSetHeight(wrap, 80);
    YGNodeStyleSetFlexWrap(half, YGWrapWrap);
    YGNodeStyleSetHeightPercent(half, 50);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetFlexBasisPercent(row, 50);
    YGNodeStyleSetHeight(row, 80);
    YGNodeInsertChild(root, grid, 0);
    YGNodeInsertChild(grid, column, 0);
    YGNodeInsertChild(column, box, 0);
    YGNodeInsertChild(box, wrap, 0);
    YGNodeInsertChild(box, half, 1);
    YGNodeInsertChild(column, row, 1);
    return node;
  };

  const auto live = build();
  YGNodeCalculateLayout(live[0], YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(live[0], 100, 200, YGDirectionLTR);
  const auto fresh = build();
  YGNodeCalculateLayout(fresh[0], 100, 200, YGDirectionLTR);

  for (size_t i = 0; i < live.size(); i++) {
    EXPECT_EQ(YGNodeLayoutGetHeight(fresh[i]), YGNodeLayoutGetHeight(live[i]))
        << "node " << i;
    EXPECT_EQ(YGNodeLayoutGetTop(fresh[i]), YGNodeLayoutGetTop(live[i]))
        << "node " << i;
  }

  YGNodeFreeRecursive(live[0]);
  YGNodeFreeRecursive(fresh[0]);
}

// A grid stretches its item to the row, which makes the item's height definite
// even though the grid's own is not (css-flexbox-1 §9.8)
TEST(YogaTest, a_stretched_grid_item_is_definite_to_its_flex_bases) {
  YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetWidth(grid, 100);
  YGNodeStyleSetMinHeight(grid, 40);
  YGNodeRef column = YGNodeNew();
  YGNodeInsertChild(grid, column, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(column, item, 0);

  YGNodeCalculateLayout(grid, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(40.0f, YGNodeLayoutGetHeight(column));
  EXPECT_FLOAT_EQ(20.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(grid);
}

// `flex: 2` stands for a basis of 0%, which cannot resolve in a column with no
// height, so the box is its content and its `height` does not count
TEST(YogaTest, a_height_beside_flex_number_is_not_definite_in_a_column) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 500);
  YGNodeRef box = YGNodeNew();
  YGNodeStyleSetHeight(box, 100);
  YGNodeStyleSetFlex(box, 2);
  YGNodeInsertChild(root, box, 0);
  YGNodeRef percentBasis = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(percentBasis, 50);
  YGNodeInsertChild(box, percentBasis, 0);
  YGNodeRef pointBasis = YGNodeNew();
  YGNodeStyleSetFlexBasis(pointBasis, 40);
  YGNodeInsertChild(box, pointBasis, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(40.0f, YGNodeLayoutGetHeight(box));
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(percentBasis));
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetTop(pointBasis));
  YGNodeFreeRecursive(root);
}

// A node laid out on its own takes the height it is given, whatever the last
// layout of its owner found
TEST(YogaTest, a_node_laid_out_on_its_own_does_not_read_its_owner) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef box = YGNodeNew();
  YGNodeInsertChild(root, box, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 100);
  YGNodeInsertChild(box, item, 0);

  YGNodeCalculateLayout(root, 100, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(item));
  YGNodeCalculateLayout(box, 100, 300, YGDirectionLTR);
  EXPECT_FLOAT_EQ(300.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
}

// The errata that keep a stored basis take every height as definite: an item of
// a column takes its `height` beside a percentage basis, and a cached layout is
// reused. These are the values Yoga gave before the basis came from the request
TEST(YogaTest, errata_keep_the_definiteness_of_a_column_item) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexBasisKeptBetweenPasses);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef box = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(box, 50);
  YGNodeStyleSetHeight(box, 40);
  YGNodeInsertChild(root, box, 0);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(box, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(20.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, errata_reuse_a_layout_whatever_its_definiteness) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          YGConfigGetErrata(YGConfigGetDefault()) |
          YGErrataFlexBasisKeptBetweenPasses));
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef box = YGNodeNewWithConfig(config);
  YGNodeStyleSetMinHeight(box, 200);
  YGNodeInsertChild(root, box, 0);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(item, 100);
  YGNodeInsertChild(box, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, 0, YGDirectionLTR);
  YGNodeCalculateLayout(root, 0, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(200.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// A length basis that does not apply leaves the content, however little height
// the column has: Chrome gives 300 for both
TEST(YogaTest, an_unresolved_column_basis_is_not_fitted_to_the_height) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetMaxHeight(root, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetHeight(content, 300);
  YGNodeInsertChild(item, content, 0);
  YGNodeCalculateLayout(root, YGUndefined, 500, YGDirectionLTR);
  EXPECT_FLOAT_EQ(300.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);

  // The same in a column that sets `max-content`, for a length basis
  root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeightMaxContent(root);
  YGNodeStyleSetMaxHeight(root, 0);
  item = YGNodeNew();
  YGNodeStyleSetFlexBasis(item, 0);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef box = YGNodeNew();
  YGNodeInsertChild(item, box, 0);
  content = YGNodeNew();
  YGNodeStyleSetMinHeight(content, 300);
  YGNodeInsertChild(box, content, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(300.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
}

// Only a column leaves its content unfitted: a row keeps the space it has
TEST(YogaTest, a_row_fits_an_unresolved_basis_to_its_height) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetMaxHeight(root, 20);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 100);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef box = YGNodeNew();
  YGNodeInsertChild(item, box, 0);
  YGNodeRef square = YGNodeNew();
  YGNodeStyleSetAspectRatio(square, 1);
  YGNodeStyleSetHeightPercent(square, 100);
  YGNodeInsertChild(box, square, 0);

  YGNodeCalculateLayout(root, YGUndefined, 50, YGDirectionLTR);

  EXPECT_FLOAT_EQ(20.0f, YGNodeLayoutGetWidth(root));
  YGNodeFreeRecursive(root);
}

// A percentage basis that does not resolve leaves a row item its `height`
TEST(YogaTest, a_row_item_keeps_its_height_beside_a_percentage_basis) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeStyleSetHeight(item, 200);
  YGNodeStyleSetAspectRatio(item, 2);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, 300, YGDirectionLTR);

  EXPECT_FLOAT_EQ(400.0f, YGNodeLayoutGetWidth(root));
  EXPECT_FLOAT_EQ(200.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
}

// `WebFlexBasis` reads `flex: <number>` as 0px, so a `height` beside it counts,
// and fits an item's content to the column's height, as before. Chrome gives 0
// for the second tree
TEST(YogaTest, web_flex_basis_keeps_its_column_measurement) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlex(item, 1);
  YGNodeStyleSetHeight(item, 300);
  YGNodeInsertChild(root, item, 0);
  YGNodeCalculateLayout(root, 100, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(300.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);

  root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef box = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(box, 80);
  YGNodeInsertChild(root, box, 0);
  item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(item, 100);
  YGNodeInsertChild(box, item, 0);
  YGNodeRef leaf = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlex(leaf, 1);
  YGNodeStyleSetHeight(leaf, 30);
  YGNodeInsertChild(item, leaf, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(root));
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(leaf));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// The errata that keep a stored basis read `flex: <number>` as 0px and fit a
// column item's content to the height, as before
TEST(YogaTest, errata_keep_the_column_measurement) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexBasisKeptBetweenPasses);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(root, 300);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlex(item, 1);
  YGNodeStyleSetHeight(item, 20);
  YGNodeInsertChild(root, item, 0);
  YGNodeCalculateLayout(root, 300, 50, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);

  root = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(root, 0);
  item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(item, 100);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef leaf = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(leaf, 40);
  YGNodeInsertChild(item, leaf, 0);
  YGNodeCalculateLayout(root, 0, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(40.0f, YGNodeLayoutGetHeight(leaf));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Under `WebFlexBasis` a row or column that sets `max-content` takes the flex
// basis at the size it was measured, which the item shrinks into, and there the
// basis still caps an item that cannot grow
TEST(YogaTest, web_flex_basis_takes_the_basis_at_a_max_content_width) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetMinWidth(root, 20);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(item, 40);
  YGNodeStyleSetFlexShrink(item, 1);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, 50, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(20.0f, YGNodeLayoutGetWidth(item));
  YGNodeFreeRecursive(root);

  root = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeightMaxContent(root);
  item = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(item, 200);
  YGNodeStyleSetFlexBasis(item, 0);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, 100, 500, YGDirectionLTR);

  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Only a `max-content` main size takes the content as the item's contribution:
// on the cross size the basis of a column still applies, as in Chrome
TEST(YogaTest, a_max_content_cross_size_keeps_the_column_basis) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasis(item, 100);
  YGNodeStyleSetHeight(item, 200);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, 300, 0, YGDirectionLTR);

  EXPECT_FLOAT_EQ(100.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
}

// The errata that keep a stored basis reuse it only within one layout under
// `WebFlexBasis`
TEST(YogaTest, errata_keep_a_web_flex_basis_only_within_a_layout) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          YGConfigGetErrata(YGConfigGetDefault()) |
          YGErrataFlexBasisKeptBetweenPasses));
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(item, 20);
  YGNodeStyleSetPaddingPercent(item, YGEdgeAll, 10);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, 500, 0, YGDirectionRTL);
  YGNodeStyleSetMaxHeight(root, 300);
  YGNodeCalculateLayout(root, 50, 300, YGDirectionLTR);

  EXPECT_FLOAT_EQ(20.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);

  // A pass at the exact size computes the basis again
  root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetMinWidth(root, 300);
  item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(item, 40);
  YGNodeStyleSetFlexShrink(item, 1);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, 300, YGDirectionLTR);

  EXPECT_FLOAT_EQ(40.0f, YGNodeLayoutGetWidth(item));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Definiteness is read and recorded through a `display: contents` node. Chrome
// gives 10 under a root of height 500 and 0 under a root with none
TEST(YogaTest, definiteness_passes_through_a_contents_node) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef box = YGNodeNew();
  YGNodeInsertChild(root, box, 0);
  YGNodeRef contents = YGNodeNew();
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeInsertChild(box, contents, 0);
  YGNodeRef column = YGNodeNew();
  YGNodeInsertChild(contents, column, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetMargin(item, YGEdgeAll, 10);
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(column, item, 0);

  YGNodeCalculateLayout(root, 50, 500, YGDirectionLTR);
  EXPECT_FLOAT_EQ(10.0f, YGNodeLayoutGetHeight(item));
  YGNodeCalculateLayout(root, 50, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
}

// A display: contents node is not the owner whose definiteness an item asks:
// the column above it is, and an item sized by its content in a column of no
// definite height gives no height to the flex basis of its own item
TEST(
    YogaTest,
    percent_flex_basis_under_a_contents_child_of_an_indefinite_column) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef column = YGNodeNew();
  YGNodeInsertChild(root, column, 0);
  YGNodeRef contents = YGNodeNew();
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeInsertChild(column, contents, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeInsertChild(contents, item, 0);
  YGNodeRef half = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(half, 50);
  YGNodeInsertChild(item, half, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(half, content, 0);

  YGNodeCalculateLayout(root, 100, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(10.0f, YGNodeLayoutGetHeight(item));
  EXPECT_EQ(10.0f, YGNodeLayoutGetHeight(half));

  YGNodeFreeRecursive(root);
}

// A grid item stretched to its area is definite (css-grid-1 §11), whatever the
// height of the grid: the flex basis of its item resolves against it
TEST(YogaTest, percent_flex_basis_in_a_grid_item_of_a_grid_without_height) {
  YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetWidth(grid, 100);
  YGNodeRef item = YGNodeNew();
  YGNodeInsertChild(grid, item, 0);
  YGNodeRef half = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(half, 50);
  YGNodeInsertChild(item, half, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetHeight(content, 20);
  YGNodeInsertChild(half, content, 0);

  YGNodeCalculateLayout(grid, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(20.0f, YGNodeLayoutGetHeight(item));
  EXPECT_EQ(10.0f, YGNodeLayoutGetHeight(half));

  YGNodeFreeRecursive(grid);
}

// A grid item is not an item of a column (css-flexbox-1 §9.8 is about flex
// items), whatever the grid's flex-direction, which a grid does not read. Its
// height is its own, or its stretched size, beside any flex basis
TEST(YogaTest, percent_flex_basis_in_a_grid_item_with_its_own_height) {
  for (const auto direction : {YGFlexDirectionColumn, YGFlexDirectionRow}) {
    const auto build = [direction] {
      std::array<YGNodeRef, 4> node{
          YGNodeNew(), YGNodeNew(), YGNodeNew(), YGNodeNew()};
      const auto [root, grid, item, half] = node;
      YGNodeStyleSetDisplay(grid, YGDisplayGrid);
      YGNodeStyleSetFlexDirection(grid, direction);
      YGNodeStyleSetWidth(grid, 40);
      YGNodeStyleSetAlignItems(grid, YGAlignBaseline);
      YGNodeStyleSetHeight(item, 80);
      YGNodeStyleSetFlexBasisPercent(item, 50);
      YGNodeStyleSetFlexBasisPercent(half, 50);
      YGNodeInsertChild(root, grid, 0);
      YGNodeInsertChild(grid, item, 0);
      YGNodeInsertChild(item, half, 0);
      return node;
    };

    const auto live = build();
    YGNodeCalculateLayout(live[0], YGUndefined, 100, YGDirectionLTR);
    YGNodeCalculateLayout(live[0], 100, 200, YGDirectionLTR);
    YGNodeCalculateLayout(live[0], YGUndefined, 100, YGDirectionLTR);
    const auto fresh = build();
    YGNodeCalculateLayout(fresh[0], YGUndefined, 100, YGDirectionLTR);

    EXPECT_EQ(40.0f, YGNodeLayoutGetHeight(fresh[3])) << direction;
    EXPECT_EQ(40.0f, YGNodeLayoutGetHeight(live[3])) << direction;

    YGNodeFreeRecursive(live[0]);
    YGNodeFreeRecursive(fresh[0]);
  }
}

// Grid lanes with their experimental feature on are a grid container, whose
// items are no items of a column: an item's own height is definite beside any
// flex basis, as in Chrome, in lanes of columns and of rows
TEST(YogaTest, percent_flex_basis_in_a_grid_lanes_item_with_its_own_height) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  for (const bool rows : {false, true}) {
    YGNodeRef lanes = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(lanes, YGDisplayGridLanes);
    YGNodeStyleSetWidth(lanes, 200);
    if (rows) {
      YGNodeStyleSetGridTemplateRowsCount(lanes, 1);
      YGNodeStyleSetGridTemplateRow(lanes, 0, YGGridTrackTypeAuto, 0);
    } else {
      YGNodeStyleSetGridTemplateColumnsCount(lanes, 1);
      YGNodeStyleSetGridTemplateColumn(lanes, 0, YGGridTrackTypePoints, 100);
    }
    YGNodeRef item = YGNodeNewWithConfig(config);
    YGNodeStyleSetHeight(item, 80);
    YGNodeStyleSetFlexBasisPercent(item, 50);
    YGNodeInsertChild(lanes, item, 0);
    YGNodeRef half = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexBasisPercent(half, 50);
    YGNodeInsertChild(item, half, 0);

    YGNodeCalculateLayout(lanes, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(80.0f, YGNodeLayoutGetHeight(item)) << rows;
    EXPECT_EQ(40.0f, YGNodeLayoutGetHeight(half)) << rows;
    YGNodeFreeRecursive(lanes);
  }
  YGConfigFree(config);
}

// So is an item under a display: contents child of the lanes
TEST(YogaTest, percent_flex_basis_in_a_grid_lanes_item_under_contents) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  YGNodeRef lanes = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(lanes, YGDisplayGridLanes);
  YGNodeStyleSetWidth(lanes, 200);
  YGNodeRef contents = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeInsertChild(lanes, contents, 0);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(item, 80);
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(contents, item, 0);
  YGNodeRef half = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(half, 50);
  YGNodeInsertChild(item, half, 0);

  YGNodeCalculateLayout(lanes, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(80.0f, YGNodeLayoutGetHeight(item));
  EXPECT_EQ(40.0f, YGNodeLayoutGetHeight(half));

  YGNodeFreeRecursive(lanes);
  YGConfigFree(config);
}

// Without their experimental feature grid lanes are a flex container, here a
// column: an item sized by its content gives no height to the flex basis of its
// own item
TEST(YogaTest, percent_flex_basis_in_grid_lanes_without_the_feature) {
  YGNodeRef column = YGNodeNew();
  YGNodeStyleSetDisplay(column, YGDisplayGridLanes);
  YGNodeStyleSetWidth(column, 200);
  YGNodeRef item = YGNodeNew();
  YGNodeInsertChild(column, item, 0);
  YGNodeRef half = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(half, 50);
  YGNodeInsertChild(item, half, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetHeight(content, 20);
  YGNodeInsertChild(half, content, 0);

  YGNodeCalculateLayout(column, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(20.0f, YGNodeLayoutGetHeight(item));
  EXPECT_EQ(20.0f, YGNodeLayoutGetHeight(half));

  YGNodeFreeRecursive(column);
}

TEST(YogaTest, grid_lanes_without_the_feature_are_a_flex_container) {
  YGNodeRef row = YGNodeNew();
  YGNodeStyleSetDisplay(row, YGDisplayGridLanes);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetWidth(row, 100);
  for (size_t i = 0; i < 2; i++) {
    YGNodeRef box = YGNodeNew();
    YGNodeStyleSetWidth(box, 30);
    YGNodeStyleSetHeight(box, 10);
    YGNodeInsertChild(row, box, i);
  }

  YGNodeCalculateLayout(row, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(30.0f, YGNodeLayoutGetLeft(YGNodeGetChild(row, 1)));
  EXPECT_EQ(0.0f, YGNodeLayoutGetTop(YGNodeGetChild(row, 1)));
  EXPECT_EQ(10.0f, YGNodeLayoutGetHeight(row));

  YGNodeFreeRecursive(row);
}

// The height of a box with a percentage basis in an item of grid lanes without
// their feature is indefinite, as in a column
TEST(YogaTest, percent_basis_below_grid_lanes_without_the_feature) {
  for (const YGDisplay display : {YGDisplayFlex, YGDisplayGridLanes}) {
    YGNodeRef root = YGNodeNew();
    YGNodeRef lanes = YGNodeNew();
    YGNodeStyleSetDisplay(lanes, display);
    YGNodeInsertChild(root, lanes, 0);
    YGNodeRef item = YGNodeNew();
    YGNodeInsertChild(lanes, item, 0);
    YGNodeRef content = YGNodeNew();
    YGNodeStyleSetWidth(content, 60);
    YGNodeStyleSetHeight(content, 10);
    YGNodeInsertChild(item, content, 0);
    YGNodeRef half = YGNodeNew();
    YGNodeStyleSetFlexBasisPercent(half, 50);
    YGNodeInsertChild(item, half, 1);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(0.0f, YGNodeLayoutGetHeight(half)) << display;

    YGNodeFreeRecursive(root);
  }
}

// align-self: baseline is flex-start in a column (css-flexbox-1 §8.3), and
// grid lanes without their feature are one
TEST(YogaTest, baseline_alignment_in_grid_lanes_without_the_feature) {
  for (const YGDisplay display : {YGDisplayFlex, YGDisplayGridLanes}) {
    YGNodeRef column = YGNodeNew();
    YGNodeStyleSetDisplay(column, display);
    YGNodeStyleSetWidth(column, 100);
    YGNodeRef item = YGNodeNew();
    YGNodeStyleSetAlignSelf(item, YGAlignBaseline);
    YGNodeStyleSetHeight(item, 10);
    YGNodeInsertChild(column, item, 0);

    YGNodeCalculateLayout(column, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(0.0f, YGNodeLayoutGetLeft(item)) << display;

    YGNodeFreeRecursive(column);
  }
}
