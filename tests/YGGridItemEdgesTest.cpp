/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <functional>

namespace {

struct Tree {
  YGDisplay grid;
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef container = YGNodeNewWithConfig(config);
  YGNodeRef sibling = YGNodeNewWithConfig(config);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGDirection direction = YGDirectionLTR;

  explicit Tree(YGDisplay gridDisplay) : grid(gridDisplay) {
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureGridLanes, true);
    YGNodeStyleSetWidth(root, 200);
    YGNodeStyleSetHeight(root, 200);
    YGNodeStyleSetDisplay(container, grid);
    YGNodeStyleSetWidth(container, 100);
    YGNodeStyleSetHeight(container, 80);
    YGNodeStyleSetWidth(item, 20);
    YGNodeStyleSetHeight(item, 10);
    YGNodeStyleSetMargin(item, YGEdgeLeft, 3);
    YGNodeStyleSetMargin(item, YGEdgeTop, 4);
    YGNodeStyleSetMargin(item, YGEdgeRight, 5);
    YGNodeStyleSetMargin(item, YGEdgeBottom, 6);
    YGNodeInsertChild(root, container, 0);
    YGNodeInsertChild(root, sibling, 1);
    YGNodeInsertChild(container, item, 0);
  }
  ~Tree() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  void layout() {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, direction);
  }
};

struct History {
  const char* name;
  // Each leaves the styles and the tree as a new tree has them
  std::function<void(Tree&)> run;
};

const History kHistories[] = {
    {"the container was a flex container",
     [](Tree& tree) {
       YGNodeStyleSetDisplay(tree.container, YGDisplayFlex);
       tree.layout();
       YGNodeStyleSetDisplay(tree.container, tree.grid);
     }},
    {"the container was a flex container with a reverse flow",
     [](Tree& tree) {
       YGNodeStyleSetDisplay(tree.container, YGDisplayFlex);
       YGNodeStyleSetFlexDirection(
           tree.container, YGFlexDirectionColumnReverse);
       tree.layout();
       YGNodeStyleSetFlexDirection(tree.container, YGFlexDirectionColumn);
       YGNodeStyleSetDisplay(tree.container, tree.grid);
     }},
    {"the container had display: contents",
     [](Tree& tree) {
       YGNodeStyleSetDisplay(tree.container, YGDisplayContents);
       tree.layout();
       YGNodeStyleSetDisplay(tree.container, tree.grid);
     }},
    {"the item had the other position type, right to left",
     [](Tree& tree) {
       const YGDirection direction = tree.direction;
       const YGPositionType type = YGNodeStyleGetPositionType(tree.item);
       YGNodeStyleSetPositionType(
           tree.item,
           type == YGPositionTypeAbsolute ? YGPositionTypeRelative
                                          : YGPositionTypeAbsolute);
       tree.direction = YGDirectionRTL;
       tree.layout();
       YGNodeStyleSetPositionType(tree.item, type);
       tree.direction = direction;
     }},
    {"the item had display: contents",
     [](Tree& tree) {
       YGNodeStyleSetDisplay(tree.container, YGDisplayFlex);
       tree.layout();
       YGNodeStyleSetDisplay(tree.item, YGDisplayContents);
       tree.layout();
       YGNodeStyleSetDisplay(tree.container, tree.grid);
       YGNodeStyleSetDisplay(tree.item, YGDisplayFlex);
     }},
    {"the item was hidden in a flex container",
     [](Tree& tree) {
       YGNodeStyleSetDisplay(tree.container, YGDisplayFlex);
       tree.layout();
       YGNodeStyleSetDisplay(tree.item, YGDisplayNone);
       tree.layout();
       YGNodeStyleSetDisplay(tree.container, tree.grid);
       tree.layout();
       YGNodeStyleSetDisplay(tree.item, YGDisplayFlex);
     }},
};

} // namespace

// A grid places an item by `left` and `top` only, so the item kept `right` and
// `bottom` of an earlier layout
TEST(YogaTest, grid_item_edges_do_not_depend_on_earlier_layouts) {
  for (const YGDisplay grid : {YGDisplayGrid, YGDisplayGridLanes}) {
    for (const YGPositionType type :
         {YGPositionTypeRelative, YGPositionTypeAbsolute}) {
      for (const YGDirection direction : {YGDirectionLTR, YGDirectionRTL}) {
        for (const History& history : kHistories) {
          SCOPED_TRACE(
              testing::Message()
              << "display " << grid << " position " << type << " direction "
              << direction << ", " << history.name);
          Tree live{grid};
          Tree fresh{grid};
          for (Tree* tree : {&live, &fresh}) {
            tree->direction = direction;
            YGNodeStyleSetPositionType(tree->item, type);
          }
          history.run(live);
          live.layout();
          fresh.layout();
          // A grid places an item by left and top, so a new tree reports no
          // other edge
          if (type == YGPositionTypeRelative) {
            EXPECT_EQ(YGNodeLayoutGetRight(fresh.item), 0.0f);
            EXPECT_EQ(YGNodeLayoutGetBottom(fresh.item), 0.0f);
          }
          EXPECT_EQ(
              YGNodeLayoutGetLeft(live.item), YGNodeLayoutGetLeft(fresh.item));
          EXPECT_EQ(
              YGNodeLayoutGetTop(live.item), YGNodeLayoutGetTop(fresh.item));
          EXPECT_EQ(
              YGNodeLayoutGetRight(live.item),
              YGNodeLayoutGetRight(fresh.item));
          EXPECT_EQ(
              YGNodeLayoutGetBottom(live.item),
              YGNodeLayoutGetBottom(fresh.item));
        }
      }
    }
  }
}
