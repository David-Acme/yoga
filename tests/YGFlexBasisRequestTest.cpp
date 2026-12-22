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
