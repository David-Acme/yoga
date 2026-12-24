/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <cmath>
#include <iterator>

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

namespace {

// Two columns of 30 and two rows of 20. The child fills its containing block
void placeInSecondColumn(Tree& tree) {
  for (size_t i = 0; i < 2; i++) {
    YGNodeStyleSetGridTemplateColumnsCount(tree.grid, i + 1);
    YGNodeStyleSetGridTemplateColumn(tree.grid, i, YGGridTrackTypePoints, 30);
    YGNodeStyleSetGridTemplateRowsCount(tree.grid, i + 1);
    YGNodeStyleSetGridTemplateRow(tree.grid, i, YGGridTrackTypePoints, 20);
  }
  YGNodeStyleSetWidthAuto(tree.child);
  YGNodeStyleSetHeightAuto(tree.child);
  for (const YGEdge edge : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) {
    YGNodeStyleSetPosition(tree.child, edge, 0);
  }
  YGNodeStyleSetGridColumnStart(tree.child, 2);
}

void expectSameLayout(const Tree& live, const Tree& fresh) {
  EXPECT_EQ(live.left(), fresh.left());
  EXPECT_EQ(live.top(), fresh.top());
  EXPECT_EQ(
      YGNodeLayoutGetRight(live.child), YGNodeLayoutGetRight(fresh.child));
  EXPECT_EQ(
      YGNodeLayoutGetBottom(live.child), YGNodeLayoutGetBottom(fresh.child));
  EXPECT_EQ(
      YGNodeLayoutGetWidth(live.child), YGNodeLayoutGetWidth(fresh.child));
  EXPECT_EQ(
      YGNodeLayoutGetHeight(live.child), YGNodeLayoutGetHeight(fresh.child));
}

} // namespace

TEST(YogaTest, grid_absolute_child_lines_select_nothing_with_the_legacy_bit) {
  for (const YGErrata errata :
       {YGErrataNone,
        YGErrataGridAbsoluteLegacyStaticPosition,
        YGErrataClassic}) {
    SCOPED_TRACE(errata);
    const bool legacy =
        (errata & YGErrataGridAbsoluteLegacyStaticPosition) != 0;
    Tree tree{{YGFlexDirectionRow, YGWrapNoWrap}, false, errata};
    placeInSecondColumn(tree);
    tree.layout();

    EXPECT_EQ(tree.left(), legacy ? 0.0f : 30.0f);
    EXPECT_EQ(YGNodeLayoutGetWidth(tree.child), legacy ? 101.0f : 71.0f);
  }
}

TEST(YogaTest, grid_absolute_child_area_does_not_depend_on_history) {
  using Change = void (*)(Tree&);
  constexpr Change kChanges[] = {
      [](Tree& tree) { YGNodeStyleSetGridColumnStart(tree.child, 1); },
      [](Tree& tree) { YGNodeStyleSetGridColumnStartAuto(tree.child); },
      [](Tree& tree) { YGNodeStyleSetGridRowEnd(tree.child, 2); },
      [](Tree& tree) {
        YGNodeStyleSetGridTemplateColumn(
            tree.grid, 0, YGGridTrackTypePoints, 45);
      },
      [](Tree& tree) {
        YGNodeStyleSetGap(tree.grid, YGGutterColumn, 7);
        YGNodeStyleSetJustifyContent(tree.grid, YGJustifyCenter);
      },
      [](Tree& tree) { YGNodeStyleSetDirection(tree.grid, YGDirectionRTL); },
      [](Tree& tree) { YGNodeStyleSetGridTemplateColumnsCount(tree.grid, 1); },
      // An item before the explicit grid moves every line of it
      [](Tree& tree) {
        const auto item = YGNodeNewWithConfig(tree.config);
        YGNodeStyleSetGridColumnStart(item, -4);
        YGNodeStyleSetWidth(item, 9);
        YGNodeInsertChild(tree.grid, item, 1);
      },
  };
  for (size_t i = 0; i < std::size(kChanges); i++) {
    for (const bool staticGrid : {false, true}) {
      SCOPED_TRACE(
          testing::Message() << "change " << i << " static " << staticGrid);
      Tree live{{YGFlexDirectionRow, YGWrapNoWrap}, staticGrid, YGErrataNone};
      Tree fresh{{YGFlexDirectionRow, YGWrapNoWrap}, staticGrid, YGErrataNone};
      placeInSecondColumn(live);
      placeInSecondColumn(fresh);
      live.layout();
      kChanges[i](live);
      kChanges[i](fresh);
      live.layout();
      fresh.layout();
      expectSameLayout(live, fresh);
    }
  }
}

TEST(YogaTest, grid_absolute_child_lines_that_select_nothing_are_no_lines) {
  const auto layout = [](bool lines) {
    const YGConfigRef config = YGConfigNew();
    const YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetDisplay(root, YGDisplayGrid);
    YGNodeStyleSetWidth(root, 50);
    YGNodeStyleSetHeight(root, 50);
    const YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
    if (lines) {
      YGNodeStyleSetGridRowEndSpan(child, 3);
      YGNodeStyleSetGridColumnStart(child, 7);
    }
    YGNodeInsertChild(root, child, 0);
    // Content that wraps: 80 wide if it may, else the width it is given
    YGNodeSetMeasureFunc(
        child,
        [](YGNodeConstRef,
           float width,
           YGMeasureMode mode,
           float,
           YGMeasureMode) {
          return YGSize{
              mode == YGMeasureModeUndefined ? 80.0f : std::fmin(80.0f, width),
              10.0f};
        });
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    const float width = YGNodeLayoutGetWidth(child);
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
    return width;
  };
  ASSERT_FLOAT_EQ(layout(false), layout(true));
}

TEST(
    YogaTest,
    grid_without_items_keeps_its_implicit_column_with_the_legacy_bit) {
  // A display: none child and an absolute child are not items
  for (const auto display : {YGDisplayGrid, YGDisplayGridLanes}) {
    for (const auto errata :
         {YGErrataNone,
          YGErrataGridAbsoluteLegacyStaticPosition,
          YGErrataClassic}) {
      for (const int child : {0, 1, 2}) {
        const YGConfigRef config = YGConfigNew();
        YGConfigSetErrata(config, errata);
        YGConfigSetExperimentalFeatureEnabled(
            config, YGExperimentalFeatureGridLanes, true);
        const YGNodeRef root = YGNodeNewWithConfig(config);
        YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
        const YGNodeRef grid = YGNodeNewWithConfig(config);
        YGNodeStyleSetDisplay(grid, display);
        YGNodeStyleSetGridAutoColumnsCount(grid, 1);
        YGNodeStyleSetGridAutoColumn(grid, 0, YGGridTrackTypePoints, 20);
        YGNodeInsertChild(root, grid, 0);
        if (child != 0) {
          const YGNodeRef other = YGNodeNewWithConfig(config);
          if (child == 1) {
            YGNodeStyleSetDisplay(other, YGDisplayNone);
          } else {
            YGNodeStyleSetPositionType(other, YGPositionTypeAbsolute);
          }
          YGNodeInsertChild(grid, other, 0);
        }
        YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);
        ASSERT_FLOAT_EQ(
            errata == YGErrataNone ? 0.0f : 20.0f, YGNodeLayoutGetWidth(grid));
        YGNodeFreeRecursive(root);
        YGConfigFree(config);
      }
    }
  }
}

namespace {

// A grid of two columns with a static item that holds another static box, and
// in it an absolute box, which the grid is the containing block of
struct Nested {
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeRef box = YGNodeNewWithConfig(config);
  YGNodeRef child = nullptr;

  Nested() {
    YGNodeStyleSetDisplay(root, YGDisplayGrid);
    YGNodeStyleSetWidth(root, 200);
    YGNodeStyleSetHeight(root, 100);
    YGNodeStyleSetGridTemplateColumnsCount(root, 2);
    YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 100);
    YGNodeStyleSetGridTemplateColumn(root, 1, YGGridTrackTypePoints, 100);
    YGNodeStyleSetPositionType(item, YGPositionTypeStatic);
    YGNodeStyleSetPositionType(box, YGPositionTypeStatic);
    YGNodeStyleSetHeight(box, 10);
    YGNodeInsertChild(root, item, 0);
    YGNodeInsertChild(item, box, 0);
  }

  Nested(const Nested&) = delete;
  Nested& operator=(const Nested&) = delete;

  ~Nested() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  void addChild() {
    child = YGNodeNewWithConfig(config);
    YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(child, YGEdgeLeft, 0);
    YGNodeStyleSetWidthPercent(child, 100);
    YGNodeStyleSetHeight(child, 5);
    YGNodeStyleSetGridColumnStart(child, 1);
    YGNodeStyleSetGridColumnEnd(child, 2);
    YGNodeInsertChild(box, child, 0);
  }

  void layout() {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  }

  void expect(float left, float width) const {
    EXPECT_EQ(YGNodeLayoutGetLeft(child), left);
    EXPECT_EQ(YGNodeLayoutGetWidth(child), width);
  }
};

} // namespace

// The search for absolute boxes remembers the static nodes that hold none, and
// a change of grid lines must be seen all the same
TEST(YogaTest, grid_absolute_box_below_static_items_follows_its_lines) {
  Nested tree;
  // Nothing absolute yet: the search marks the static nodes
  tree.layout();
  tree.layout();

  tree.addChild();
  tree.layout();
  tree.expect(0, 100);

  YGNodeStyleSetGridColumnStart(tree.child, 2);
  YGNodeStyleSetGridColumnEnd(tree.child, 3);
  tree.layout();
  tree.expect(100, 100);

  YGNodeStyleSetGridTemplateColumn(tree.root, 0, YGGridTrackTypePoints, 40);
  tree.layout();
  tree.expect(40, 100);

  YGNodeStyleSetPositionType(tree.child, YGPositionTypeStatic);
  tree.layout();
  tree.layout();
  YGNodeStyleSetPositionType(tree.child, YGPositionTypeAbsolute);
  YGNodeStyleSetGridColumnStart(tree.child, 1);
  YGNodeStyleSetGridColumnEnd(tree.child, 2);
  tree.layout();
  tree.expect(0, 40);
}

// CSS has no line 0, so in an absolute child it is auto, as in an item
TEST(YogaTest, grid_absolute_child_line_zero_is_auto) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 100);
  YGNodeStyleSetGridTemplateColumnsCount(root, 1);
  YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 50);
  YGNodeStyleSetGridAutoColumnsCount(root, 1);
  YGNodeStyleSetGridAutoColumn(root, 0, YGGridTrackTypePoints, 30);

  // Makes implicit columns past the explicit one, which line 0 must not select
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridColumnStart(item, 3);
  YGNodeInsertChild(root, item, 0);

  YGNodeRef child = YGNodeNewWithConfig(config);
  YGNodeStyleSetPositionType(child, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(child, YGEdgeLeft, 0);
  YGNodeStyleSetPosition(child, YGEdgeRight, 0);
  YGNodeInsertChild(root, child, 1);

  YGNodeStyleSetGridColumnStart(child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0, YGNodeLayoutGetLeft(child));
  EXPECT_FLOAT_EQ(200, YGNodeLayoutGetWidth(child));

  YGNodeStyleSetGridColumnStartAuto(child);
  YGNodeStyleSetGridColumnEnd(child, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(0, YGNodeLayoutGetLeft(child));
  EXPECT_FLOAT_EQ(200, YGNodeLayoutGetWidth(child));

  // The same line as a number that exists selects it
  YGNodeStyleSetGridColumnEnd(child, 3);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(80, YGNodeLayoutGetWidth(child));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}
