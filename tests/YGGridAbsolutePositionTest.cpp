/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

namespace {

// flex-direction and flex-wrap do not apply to a grid container
struct Flow {
  YGFlexDirection direction;
  YGWrap wrap;
};

constexpr Flow kReversed[] = {
    {YGFlexDirectionRowReverse, YGWrapNoWrap},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap},
    {YGFlexDirectionColumn, YGWrapWrapReverse},
    {YGFlexDirectionRow, YGWrapWrapReverse},
};

struct Tree {
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef grid = YGNodeNewWithConfig(config);
  YGNodeRef child = YGNodeNewWithConfig(config);

  // The child's containing block is the grid, or else the root, 7 points left
  // of and 5 above a static grid
  Tree(Flow flow, bool staticGrid, YGErrata errata) {
    YGConfigSetErrata(config, errata);
    YGNodeStyleSetWidth(root, 200);
    YGNodeStyleSetHeight(root, 200);
    YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
    YGNodeStyleSetPadding(root, YGEdgeLeft, 7);
    YGNodeStyleSetPadding(root, YGEdgeTop, 5);
    YGNodeStyleSetDisplay(grid, YGDisplayGrid);
    if (staticGrid) {
      YGNodeStyleSetPositionType(grid, YGPositionTypeStatic);
    }
    YGNodeStyleSetFlexDirection(grid, flow.direction);
    YGNodeStyleSetFlexWrap(grid, flow.wrap);
    YGNodeStyleSetWidth(grid, 101);
    YGNodeStyleSetHeight(grid, 83);
    YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
    YGNodeStyleSetWidth(child, 10);
    YGNodeStyleSetHeight(child, 20);
    YGNodeInsertChild(grid, child, 0);
    YGNodeInsertChild(root, grid, 0);
  }
  ~Tree() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  void layout(YGDirection direction = YGDirectionLTR) {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, direction);
  }
  float left() const {
    return YGNodeLayoutGetLeft(child);
  }
  float top() const {
    return YGNodeLayoutGetTop(child);
  }
};

} // namespace

TEST(YogaTest, grid_absolute_child_ignores_reverse_flows) {
  for (const Flow flow : kReversed) {
    for (const bool staticGrid : {false, true}) {
      SCOPED_TRACE(
          testing::Message()
          << flow.direction << " " << flow.wrap << " static " << staticGrid);
      Tree tree{flow, staticGrid, YGErrataNone};
      tree.layout();
      EXPECT_EQ(tree.left(), 0.0f);
      EXPECT_EQ(tree.top(), 0.0f);
      tree.layout(YGDirectionRTL);
      EXPECT_EQ(tree.left(), 91.0f);
      EXPECT_EQ(tree.top(), 0.0f);
    }
  }
}

TEST(YogaTest, grid_absolute_child_keeps_insets_in_reverse_flows) {
  for (const Flow flow : kReversed) {
    for (const bool staticGrid : {false, true}) {
      SCOPED_TRACE(
          testing::Message()
          << flow.direction << " " << flow.wrap << " static " << staticGrid);
      Tree tree{flow, staticGrid, YGErrataNone};
      YGNodeStyleSetPosition(tree.child, YGEdgeLeft, 30);
      YGNodeStyleSetPosition(tree.child, YGEdgeTop, 40);
      tree.layout();
      // Relative to the grid, which a static one is not
      EXPECT_EQ(tree.left(), staticGrid ? 23.0f : 30.0f);
      EXPECT_EQ(tree.top(), staticGrid ? 35.0f : 40.0f);
    }
  }
}

// Only a grid left the edges of an earlier layout on the child: `right` from a
// right-to-left one, or all four from the time it was a flex container
TEST(YogaTest, grid_absolute_child_forgets_earlier_layouts) {
  for (const YGErrata errata :
       {YGErrataNone, YGErrataGridAbsoluteLegacyStaticPosition}) {
    for (const Flow flow : kReversed) {
      for (const bool insets : {false, true}) {
        for (const bool wasFlex : {false, true}) {
          SCOPED_TRACE(
              testing::Message()
              << errata << " " << flow.direction << " " << flow.wrap
              << " insets " << insets << " was flex " << wasFlex);
          Tree live{flow, true, errata};
          Tree fresh{flow, true, errata};
          for (Tree* tree : {&live, &fresh}) {
            YGNodeStyleSetMargin(tree->child, YGEdgeAll, 3);
            if (insets) {
              YGNodeStyleSetPosition(tree->child, YGEdgeLeft, 30);
              YGNodeStyleSetPosition(tree->child, YGEdgeTop, 40);
            }
          }
          if (wasFlex) {
            YGNodeStyleSetDisplay(live.grid, YGDisplayFlex);
            live.layout();
            YGNodeStyleSetDisplay(live.grid, YGDisplayGrid);
          } else {
            live.layout(YGDirectionRTL);
          }
          live.layout();
          fresh.layout();
          EXPECT_EQ(live.left(), fresh.left());
          EXPECT_EQ(live.top(), fresh.top());
          EXPECT_EQ(
              YGNodeLayoutGetRight(live.child),
              YGNodeLayoutGetRight(fresh.child));
          EXPECT_EQ(
              YGNodeLayoutGetBottom(live.child),
              YGNodeLayoutGetBottom(fresh.child));
        }
      }
    }
  }
}

// Below a static grid with a reverse flow, nothing wrote `left` before the
// offset of the grid was subtracted from it, in every pass again
TEST(YogaTest, grid_absolute_child_stays_in_place_over_layouts) {
  constexpr int kBit27 = YGErrataGridAbsoluteLegacyStaticPosition;
  for (const int errata :
       {static_cast<int>(YGErrataClassic),
        YGErrataClassic & ~kBit27,
        static_cast<int>(YGErrataNone)}) {
    SCOPED_TRACE(errata);
    Tree live{kReversed[0], true, static_cast<YGErrata>(errata)};
    Tree fresh{kReversed[0], true, static_cast<YGErrata>(errata)};
    for (Tree* tree : {&live, &fresh}) {
      YGNodeStyleSetPosition(tree->child, YGEdgeLeft, 10);
    }
    fresh.layout(YGDirectionRTL);
    // The height changes so that each layout runs
    for (const float height : {20.0f, 21.0f, 20.0f}) {
      YGNodeStyleSetHeight(live.child, height);
      live.layout(YGDirectionRTL);
      EXPECT_EQ(live.left(), fresh.left());
    }
  }
}

TEST(YogaTest, grid_absolute_child_follows_flex_flow_with_the_erratum) {
  for (const YGErrata errata :
       {YGErrataGridAbsoluteLegacyStaticPosition, YGErrataClassic}) {
    SCOPED_TRACE(errata);
    Tree row{kReversed[0], false, errata};
    row.layout();
    EXPECT_EQ(row.left(), 91.0f);
    EXPECT_EQ(row.top(), 0.0f);
    Tree column{kReversed[1], false, errata};
    column.layout();
    EXPECT_EQ(column.left(), 0.0f);
    EXPECT_EQ(column.top(), 63.0f);
    Tree wrapped{kReversed[2], false, errata};
    wrapped.layout();
    EXPECT_EQ(wrapped.left(), 0.0f);
    EXPECT_EQ(wrapped.top(), 63.0f);
  }
}

// css-grid-1 §9.2 places a child without insets as the only item of an area
// with the content edges of the grid, or its padding edges when the grid is the
// containing block. Bit 1, of the padding edge of flex containers, has no say
TEST(YogaTest, grid_absolute_child_static_position_edges) {
  constexpr int kBit1 = YGErrataAbsolutePositionWithoutInsetsExcludesPadding;
  constexpr int kBit27 = YGErrataGridAbsoluteLegacyStaticPosition;
  // left and top at the start, the middle and the end
  constexpr float kPaddingBox[3][2] = {{4, 1}, {46, 30}, {88, 59}};
  constexpr float kContentBox[3][2] = {{15, 6}, {48, 28}, {81, 50}};
  constexpr YGJustify kJustify[] = {
      YGJustifyStart, YGJustifyCenter, YGJustifyEnd};
  constexpr YGAlign kAlign[] = {YGAlignStart, YGAlignCenter, YGAlignEnd};

  for (const int errata : {0, kBit1, kBit27, kBit1 | kBit27}) {
    for (const bool staticGrid : {false, true}) {
      for (const YGDirection direction : {YGDirectionLTR, YGDirectionRTL}) {
        for (int at = 0; at < 3; at++) {
          SCOPED_TRACE(
              testing::Message() << errata << " static " << staticGrid
                                 << " direction " << direction << " at " << at);
          Tree tree{
              {YGFlexDirectionColumn, YGWrapNoWrap},
              staticGrid,
              static_cast<YGErrata>(errata)};
          YGNodeStyleSetPadding(tree.grid, YGEdgeLeft, 11);
          YGNodeStyleSetPadding(tree.grid, YGEdgeTop, 5);
          YGNodeStyleSetPadding(tree.grid, YGEdgeRight, 7);
          YGNodeStyleSetPadding(tree.grid, YGEdgeBottom, 9);
          YGNodeStyleSetBorder(tree.grid, YGEdgeLeft, 4);
          YGNodeStyleSetBorder(tree.grid, YGEdgeTop, 1);
          YGNodeStyleSetBorder(tree.grid, YGEdgeRight, 2);
          YGNodeStyleSetBorder(tree.grid, YGEdgeBottom, 3);
          YGNodeStyleSetWidth(tree.child, 11);
          YGNodeStyleSetHeight(tree.child, 21);
          YGNodeStyleSetJustifySelf(tree.child, kJustify[at]);
          YGNodeStyleSetAlignSelf(tree.child, kAlign[at]);
          tree.layout(direction);

          const bool contentBox = staticGrid && (errata & kBit27) == 0;
          const auto& expected = contentBox ? kContentBox : kPaddingBox;
          // Right to left, the start is at the other side
          const int across = direction == YGDirectionRTL ? 2 - at : at;
          EXPECT_EQ(tree.left(), expected[across][0]);
          EXPECT_EQ(tree.top(), expected[at][1]);
        }
      }
    }
  }
}

// The rules above are for grids only: under a flex container, bit 1 still
// chooses the edge a child without insets starts at
TEST(YogaTest, flex_absolute_child_starts_at_the_edge_bit_1_chooses) {
  for (const bool paddingEdge : {false, true}) {
    const auto config = YGConfigNew();
    YGConfigSetErrata(
        config,
        paddingEdge ? YGErrataAbsolutePositionWithoutInsetsExcludesPadding
                    : YGErrataNone);
    const auto root = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(root, 100);
    YGNodeStyleSetHeight(root, 80);
    YGNodeStyleSetPadding(root, YGEdgeAll, 5);
    YGNodeStyleSetBorder(root, YGEdgeAll, 2);
    const auto child = YGNodeNewWithConfig(config);
    YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
    YGNodeStyleSetWidth(child, 10);
    YGNodeStyleSetHeight(child, 20);
    YGNodeInsertChild(root, child, 0);
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(YGNodeLayoutGetLeft(child), paddingEdge ? 2.0f : 7.0f);
    EXPECT_EQ(YGNodeLayoutGetTop(child), paddingEdge ? 2.0f : 7.0f);

    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// Only a grid leaves the edges of its absolute children to be cleared. A flex
// container writes all four, and the far ones are public
TEST(YogaTest, flex_absolute_child_keeps_the_far_edges_of_its_container) {
  const auto root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 80);
  const auto child = YGNodeNew();
  YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
  YGNodeStyleSetWidth(child, 10);
  YGNodeStyleSetHeight(child, 20);
  YGNodeStyleSetMargin(child, YGEdgeAll, 3);
  YGNodeInsertChild(root, child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(YGNodeLayoutGetLeft(child), 3.0f);
  EXPECT_EQ(YGNodeLayoutGetTop(child), 3.0f);
  EXPECT_EQ(YGNodeLayoutGetRight(child), 3.0f);
  EXPECT_EQ(YGNodeLayoutGetBottom(child), 3.0f);

  YGNodeFreeRecursive(root);
}

// Nodes of one tree can have different configurations: the grid's own chooses
// where it places the child
TEST(YogaTest, grid_absolute_child_static_position_follows_the_grid_config) {
  const auto legacy = YGConfigNew();
  YGConfigSetErrata(legacy, YGErrataGridAbsoluteLegacyStaticPosition);
  for (const bool legacyGrid : {false, true}) {
    Tree tree{{YGFlexDirectionRow, YGWrapNoWrap}, true, YGErrataNone};
    YGNodeSetConfig(legacyGrid ? tree.grid : tree.child, legacy);
    YGNodeStyleSetPadding(tree.grid, YGEdgeAll, 11);
    tree.layout();

    EXPECT_EQ(tree.left(), legacyGrid ? 0.0f : 11.0f);
    EXPECT_EQ(tree.top(), legacyGrid ? 0.0f : 11.0f);
  }
  YGConfigFree(legacy);
}
