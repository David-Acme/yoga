/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cmath>
#include <vector>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

namespace {

bool everyLayoutValueIsFinite(YGNodeRef node) {
  if (!std::isfinite(YGNodeLayoutGetLeft(node)) ||
      !std::isfinite(YGNodeLayoutGetTop(node)) ||
      !std::isfinite(YGNodeLayoutGetWidth(node)) ||
      !std::isfinite(YGNodeLayoutGetHeight(node))) {
    return false;
  }
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    if (!everyLayoutValueIsFinite(YGNodeGetChild(node, i))) {
      return false;
    }
  }
  return true;
}

// Lays out an item whose aspect ratio transfers a size past the float range,
// in the column or the row, and returns whether every layout value is finite.
bool layoutIsFinite(
    YGFlexDirection rootDirection,
    float ratio,
    float size,
    int sizedDimension) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, rootDirection);
  YGNodeStyleSetWidth(root, 750);
  YGNodeStyleSetHeight(root, 1334);

  YGNodeRef item = YGNodeNewWithConfig(config);
  if (sizedDimension == 0) {
    YGNodeStyleSetWidth(item, size);
  } else if (sizedDimension == 1) {
    YGNodeStyleSetHeight(item, size);
  } else {
    YGNodeStyleSetFlexBasis(item, size);
  }
  YGNodeStyleSetAspectRatio(item, ratio);
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const bool finite = everyLayoutValueIsFinite(root);

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return finite;
}

} // namespace

// The aspect ratio of an item transfers its defined size to the other axis.
// When the transferred size passes the float range it is not a size, so every
// layout value must stay finite, whichever axis carries the transfer.
TEST(
    YGAspectRatioFiniteLayoutTest,
    transferred_size_past_float_range_keeps_layout_finite) {
  const std::vector<float> ratios = {1e-37f, 1e-30f, 1e30f, 1e37f};
  const std::vector<float> sizes = {100, 1e6f, 1e30f};
  const YGFlexDirection rootDirections[] = {
      YGFlexDirectionColumn, YGFlexDirectionRow};

  for (YGFlexDirection rootDirection : rootDirections) {
    for (float ratio : ratios) {
      for (float size : sizes) {
        for (int sizedDimension = 0; sizedDimension < 3; sizedDimension++) {
          EXPECT_TRUE(
              layoutIsFinite(rootDirection, ratio, size, sizedDimension))
              << "root direction " << rootDirection << ", ratio " << ratio
              << ", size " << size << ", sized dimension " << sizedDimension;
        }
      }
    }
  }
}

namespace {

struct Box {
  float left;
  float top;
  float width;
  float height;
};

void expectBox(YGNodeRef node, Box expected) {
  EXPECT_FLOAT_EQ(expected.left, YGNodeLayoutGetLeft(node));
  EXPECT_FLOAT_EQ(expected.top, YGNodeLayoutGetTop(node));
  EXPECT_FLOAT_EQ(expected.width, YGNodeLayoutGetWidth(node));
  EXPECT_FLOAT_EQ(expected.height, YGNodeLayoutGetHeight(node));
}

// A 300 x 400 root holding one item with a ratio past the float range and, if
// `content` is set, a 30 x 20 child inside it.
struct OverflowingItem {
  YGNodeRef root = YGNodeNew();
  YGNodeRef item = YGNodeNew();

  OverflowingItem(YGFlexDirection direction, float ratio, bool content) {
    YGNodeStyleSetFlexDirection(root, direction);
    YGNodeStyleSetWidth(root, 300);
    YGNodeStyleSetHeight(root, 400);
    YGNodeStyleSetAspectRatio(item, ratio);
    YGNodeInsertChild(root, item, 0);
    if (content) {
      YGNodeRef child = YGNodeNew();
      YGNodeStyleSetWidth(child, 30);
      YGNodeStyleSetHeight(child, 20);
      YGNodeInsertChild(item, child, 0);
    }
  }

  ~OverflowingItem() {
    YGNodeFreeRecursive(root);
  }

  void layout() {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_TRUE(everyLayoutValueIsFinite(root));
  }
};

} // namespace

TEST(YGAspectRatioFiniteLayoutTest, absolute_item_drops_an_overflowing_width) {
  OverflowingItem tree(YGFlexDirectionColumn, 1e37f, false);
  YGNodeStyleSetPositionType(tree.item, YGPositionTypeAbsolute);
  YGNodeStyleSetHeight(tree.item, 100);
  tree.layout();
  expectBox(tree.item, {0, 0, 0, 100});
}

// The transferred width, 3e38, fits. With its margin it does not, so the item is
// sized as without the ratio: the margin leaves it no room.
TEST(YGAspectRatioFiniteLayoutTest, margin_takes_a_width_past_float_range) {
  OverflowingItem tree{YGFlexDirectionColumn, 3e37f, true};
  YGNodeStyleSetPositionType(tree.item, YGPositionTypeAbsolute);
  YGNodeStyleSetHeight(tree.item, 10);
  YGNodeStyleSetMargin(tree.item, YGEdgeLeft, 2e38f);
  tree.layout();
  expectBox(tree.item, {2e38f, 0, 0, 10});
}

TEST(YGAspectRatioFiniteLayoutTest, absolute_item_drops_an_overflowing_height) {
  OverflowingItem tree(YGFlexDirectionColumn, 1e-37f, false);
  YGNodeStyleSetPositionType(tree.item, YGPositionTypeAbsolute);
  YGNodeStyleSetWidth(tree.item, 100);
  tree.layout();
  expectBox(tree.item, {0, 0, 100, 0});
}

TEST(YGAspectRatioFiniteLayoutTest, flexed_item_drops_an_overflowing_width) {
  OverflowingItem tree(YGFlexDirectionColumn, 1e37f, false);
  YGNodeStyleSetAlignItems(tree.root, YGAlignFlexStart);
  YGNodeStyleSetHeight(tree.item, 100);
  tree.layout();
  expectBox(tree.item, {0, 0, 0, 100});
}

TEST(YGAspectRatioFiniteLayoutTest, column_basis_keeps_content_height) {
  OverflowingItem tree(YGFlexDirectionColumn, 1e-37f, true);
  YGNodeStyleSetWidth(tree.item, 100);
  tree.layout();
  expectBox(tree.item, {0, 0, 100, 20});
}

TEST(YGAspectRatioFiniteLayoutTest, row_basis_keeps_content_width) {
  OverflowingItem tree(YGFlexDirectionRow, 1e37f, true);
  YGNodeStyleSetHeight(tree.item, 100);
  tree.layout();
  expectBox(tree.item, {0, 0, 30, 100});
}

TEST(YGAspectRatioFiniteLayoutTest, stretched_column_item_keeps_content) {
  OverflowingItem tree(YGFlexDirectionColumn, 1e-37f, true);
  tree.layout();
  expectBox(tree.item, {0, 0, 0, 20});
}

TEST(YGAspectRatioFiniteLayoutTest, stretched_row_item_keeps_content) {
  OverflowingItem tree(YGFlexDirectionRow, 1e37f, true);
  tree.layout();
  expectBox(tree.item, {0, 0, 30, 0});
}

TEST(YGAspectRatioFiniteLayoutTest, min_content_drops_an_overflowing_height) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 20);
  YGNodeStyleSetHeight(root, 20);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexShrink(item, 1);
  YGNodeStyleSetAspectRatio(item, 1e-37f);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(child, 100);
  YGNodeStyleSetAspectRatio(child, 1e-37f);
  YGNodeInsertChild(item, child, 0);
  // The sibling makes the line overflow, so the item's automatic minimum
  // size, and with it the min-content walk, is computed
  YGNodeRef sibling = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(sibling, 15);
  YGNodeStyleSetHeight(sibling, 15);
  YGNodeInsertChild(root, sibling, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(everyLayoutValueIsFinite(root));
  expectBox(item, {0, 0, 20, 0});

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YGAspectRatioFiniteLayoutTest, grid_item_drops_an_overflowing_width) {
  OverflowingItem tree(YGFlexDirectionColumn, 1e37f, false);
  YGNodeStyleSetDisplay(tree.root, YGDisplayGrid);
  tree.layout();
  EXPECT_FLOAT_EQ(300, YGNodeLayoutGetWidth(tree.item));
}

// The item's own width is still not finite: 50% of the column times this ratio
// is a huge but finite size, which nothing saturates yet. The height transfer
// from it does overflow, and must not reach the sibling.
TEST(YGAspectRatioFiniteLayoutTest, grid_height_overflow_spares_the_sibling) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 20);
  YGNodeStyleSetHeight(root, 20);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetAspectRatio(item, 1e37f);
  YGNodeStyleSetWidthPercent(item, 50);
  YGNodeStyleSetFlexShrink(item, 1);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef sibling = YGNodeNew();
  YGNodeStyleSetWidth(sibling, 15);
  YGNodeStyleSetHeight(sibling, 15);
  YGNodeInsertChild(root, sibling, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(3, YGNodeLayoutGetHeight(item));
  EXPECT_FLOAT_EQ(3, YGNodeLayoutGetTop(sibling));

  YGNodeFreeRecursive(root);
}

// The erratum keeps the old results in grid too, for the width the height gives
// and for the height the width gives
TEST(YGAspectRatioFiniteLayoutTest, erratum_keeps_grid_transfers) {
  const auto config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexAspectRatioTransferDropsSizes);

  const auto wide = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(wide, YGDisplayGrid);
  YGNodeStyleSetWidth(wide, 300);
  YGNodeStyleSetHeight(wide, 400);
  const auto wideItem = YGNodeNewWithConfig(config);
  YGNodeStyleSetAspectRatio(wideItem, 1e37f);
  YGNodeInsertChild(wide, wideItem, 0);
  YGNodeCalculateLayout(wide, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(std::isnan(YGNodeLayoutGetWidth(wideItem)));
  YGNodeFreeRecursive(wide);

  const auto tall = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(tall, YGDisplayGrid);
  YGNodeStyleSetWidth(tall, 20);
  YGNodeStyleSetHeight(tall, 20);
  const auto tallItem = YGNodeNewWithConfig(config);
  YGNodeStyleSetAspectRatio(tallItem, 1e37f);
  YGNodeStyleSetWidthPercent(tallItem, 50);
  YGNodeInsertChild(tall, tallItem, 0);
  const auto sibling = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(sibling, 15);
  YGNodeStyleSetHeight(sibling, 15);
  YGNodeInsertChild(tall, sibling, 1);
  YGNodeCalculateLayout(tall, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(std::isnan(YGNodeLayoutGetTop(sibling)));
  YGNodeFreeRecursive(tall);
  YGConfigFree(config);
}

namespace {

// A 300 x 100 root with one item holding a 30 x 10 child. Lays it out and
// expects finite values, then the given size of the item.
void expectItemSize(
    void (*style)(YGNodeRef root, YGNodeRef item),
    float expectedWidth,
    float expectedHeight) {
  const auto root = YGNodeNew();
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);
  const auto item = YGNodeNew();
  YGNodeInsertChild(root, item, 0);
  const auto content = YGNodeNew();
  YGNodeStyleSetWidth(content, 30);
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(item, content, 0);
  style(root, item);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(everyLayoutValueIsFinite(root));
  EXPECT_FLOAT_EQ(expectedWidth, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(expectedHeight, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
}

} // namespace

// A `max-content` size comes from the content where the ratio gives no size.
TEST(YGAspectRatioFiniteLayoutTest, max_content_width_from_the_content) {
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetHeight(item, 50);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      30,
      50);
  expectItemSize(
      [](YGNodeRef root, YGNodeRef item) {
        YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetFlexBasis(item, 50);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      30,
      50);
}

TEST(YGAspectRatioFiniteLayoutTest, max_content_width_bounded_by_the_maximum) {
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetHeight(item, 50);
        YGNodeStyleSetMaxWidth(item, 40);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      40,
      50);
}

// A minimum height that transfers to an infinite width is no limit
TEST(YGAspectRatioFiniteLayoutTest, transferred_minimum_past_float_range) {
  expectItemSize(
      [](YGNodeRef root, YGNodeRef item) {
        YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetMinHeight(item, 50);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      30,
      50);
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetMinHeight(item, 50);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      30,
      50);
}

TEST(YGAspectRatioFiniteLayoutTest, max_content_height_from_the_content) {
  expectItemSize(
      [](YGNodeRef root, YGNodeRef item) {
        YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
        YGNodeStyleSetHeightMaxContent(item);
        YGNodeStyleSetAspectRatio(item, 1e-38f);
      },
      30,
      10);
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetWidth(item, 50);
        YGNodeStyleSetHeightMaxContent(item);
        YGNodeStyleSetAspectRatio(item, 1e-38f);
      },
      50,
      10);
}

TEST(YGAspectRatioFiniteLayoutTest, max_content_root) {
  const auto layoutRoot = [](bool widthIsMaxContent) {
    const auto root = YGNodeNew();
    if (widthIsMaxContent) {
      YGNodeStyleSetWidthMaxContent(root);
      YGNodeStyleSetHeight(root, 50);
      YGNodeStyleSetAspectRatio(root, 1e38f);
    } else {
      YGNodeStyleSetWidth(root, 50);
      YGNodeStyleSetHeightMaxContent(root);
      YGNodeStyleSetAspectRatio(root, 1e-38f);
    }
    const auto content = YGNodeNew();
    YGNodeStyleSetWidth(content, 30);
    YGNodeStyleSetHeight(content, 10);
    YGNodeInsertChild(root, content, 0);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_TRUE(everyLayoutValueIsFinite(root));
    EXPECT_FLOAT_EQ(
        widthIsMaxContent ? 30.0f : 50.0f, YGNodeLayoutGetWidth(root));
    EXPECT_FLOAT_EQ(
        widthIsMaxContent ? 50.0f : 10.0f, YGNodeLayoutGetHeight(root));
    YGNodeFreeRecursive(root);
  };
  layoutRoot(true);
  layoutRoot(false);
}

TEST(YGAspectRatioFiniteLayoutTest, absolute_max_content_item) {
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetHeight(item, 50);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      30,
      50);
}

// A sibling keeps its place after an item whose ratio gives no size, in a row
// and after the row is laid out again at another width.
TEST(YGAspectRatioFiniteLayoutTest, live_layout_matches_a_new_one) {
  const auto build = [](float width) {
    const auto root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, width);
    const auto item = YGNodeNew();
    YGNodeStyleSetHeightPercent(item, 50);
    YGNodeStyleSetMaxWidthPercent(item, 30);
    YGNodeStyleSetAspectRatio(item, 1e38f);
    YGNodeInsertChild(root, item, 0);
    return root;
  };
  const auto live = build(300);
  YGNodeStyleSetHeight(live, 100);
  for (const float width : {300.0f, 100.0f, 600.0f, 300.0f}) {
    YGNodeStyleSetWidth(live, width);
    YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);
    const auto fresh = build(width);
    YGNodeStyleSetHeight(fresh, 100);
    YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_TRUE(everyLayoutValueIsFinite(live));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetWidth(YGNodeGetChild(fresh, 0)),
        YGNodeLayoutGetWidth(YGNodeGetChild(live, 0)));
    EXPECT_FLOAT_EQ(
        YGNodeLayoutGetHeight(YGNodeGetChild(fresh, 0)),
        YGNodeLayoutGetHeight(YGNodeGetChild(live, 0)));
    YGNodeFreeRecursive(fresh);
  }
  YGNodeFreeRecursive(live);
}

// A percentage of a huge owner overflows. Such a definite cross size is no size
// to keep, so the ratio still gives the cross size.
TEST(
    YGAspectRatioFiniteLayoutTest,
    overflowing_percentage_cross_size_is_not_kept) {
  const auto root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  const auto parent = YGNodeNew();
  YGNodeStyleSetFlexDirection(parent, YGFlexDirectionRow);
  YGNodeStyleSetMinWidth(parent, 10);
  YGNodeStyleSetAspectRatio(parent, 1e-37f);
  YGNodeInsertChild(root, parent, 0);
  const auto item = YGNodeNew();
  YGNodeStyleSetHeightPercent(item, 75);
  YGNodeStyleSetAspectRatio(item, 2);
  YGNodeInsertChild(parent, item, 0);

  YGNodeCalculateLayout(root, 87, 175, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetWidth(item));
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(item));

  YGNodeFreeRecursive(root);
}

// Where the width comes from `max-content` and the height it transfers to is
// not a size, the height comes from the content, in each place that transfers
TEST(YGAspectRatioFiniteLayoutTest, max_content_width_keeps_content_height) {
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetAspectRatio(item, 1e-38f);
      },
      30,
      10);
  expectItemSize(
      [](YGNodeRef root, YGNodeRef item) {
        YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetAspectRatio(item, 1e-38f);
      },
      // The content's height then gives the width through the ratio
      0,
      10);
  expectItemSize(
      [](YGNodeRef root, YGNodeRef item) {
        YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
        YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
        YGNodeStyleSetHeightMaxContent(item);
        YGNodeStyleSetOverflow(item, YGOverflowHidden);
        YGNodeStyleSetAspectRatio(item, 1e-38f);
      },
      30,
      10);
}

TEST(
    YGAspectRatioFiniteLayoutTest,
    max_content_root_width_keeps_content_height) {
  const auto root = YGNodeNew();
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetAspectRatio(root, 1e-38f);
  const auto content = YGNodeNew();
  YGNodeStyleSetWidth(content, 30);
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(root, content, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_TRUE(everyLayoutValueIsFinite(root));
  EXPECT_FLOAT_EQ(30, YGNodeLayoutGetWidth(root));
  EXPECT_FLOAT_EQ(10, YGNodeLayoutGetHeight(root));

  YGNodeFreeRecursive(root);
}

// Without a width from the ratio, the content gives it, above the width that a
// minimum height transfers
TEST(
    YGAspectRatioFiniteLayoutTest,
    absolute_max_content_width_and_minimum_height) {
  expectItemSize(
      [](YGNodeRef, YGNodeRef item) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetWidthMaxContent(item);
        YGNodeStyleSetHeight(item, 50);
        YGNodeStyleSetMinHeight(item, 1e-37f);
        YGNodeStyleSetAspectRatio(item, 1e38f);
      },
      30,
      50);
}

// The last pass stretches the item again
TEST(YGAspectRatioFiniteLayoutTest, stretched_item_keeps_the_line_size) {
  expectItemSize(
      [](YGNodeRef root, YGNodeRef item) {
        YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
        YGNodeStyleSetFlexBasis(item, 50);
        YGNodeStyleSetAspectRatio(item, 1e-38f);
      },
      50,
      100);
}
