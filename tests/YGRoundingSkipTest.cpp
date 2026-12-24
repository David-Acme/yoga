/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Pixel rounding visits only the nodes whose public values can have changed,
// and leaves every node with the values a full pass would write.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/algorithm/PixelGrid.h>
#include <yoga/event/event.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace {

using facebook::yoga::Event;

struct Config {
  YGConfigRef ref = YGConfigNew();

  explicit Config(float pointScaleFactor = 1.0F) {
    YGConfigSetPointScaleFactor(ref, pointScaleFactor);
  }
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;
  ~Config() {
    YGConfigFree(ref);
  }
};

YGNodeRef newBox(const Config& config, float height = YGUndefined) {
  YGNodeRef node = YGNodeNewWithConfig(config.ref);
  if (!YGFloatIsUndefined(height)) {
    YGNodeStyleSetHeight(node, height);
  }
  return node;
}

YGNodeRef
addChild(YGNodeRef parent, const Config& config, float height = YGUndefined) {
  YGNodeRef node = newBox(config, height);
  YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
  return node;
}

// Nodes rounding computed in one layout of the root.
int visited(YGNodeRef root, float width = 100.0F) {
  int count = -1;
  Event::subscribe(
      [&count](YGNodeConstRef, Event::Type type, Event::Data data) {
        if (type == Event::LayoutPassEnd) {
          count = data.get<Event::LayoutPassEnd>().layoutData->roundedNodes;
        }
      });
  YGNodeCalculateLayout(root, width, YGUndefined, YGDirectionLTR);
  Event::reset();
  return count;
}

void layout(YGNodeRef root, float width = 100.0F) {
  YGNodeCalculateLayout(root, width, YGUndefined, YGDirectionLTR);
}

bool roundedInFull(YGNodeRef root) {
  return facebook::yoga::isRoundedAsByFullPass(
      facebook::yoga::resolveRef(root));
}

YGNodeRef child(YGNodeRef node, size_t index) {
  return YGNodeGetChild(node, index);
}

// A copy of a whole tree, made as YogaNode.cloneWithChildren makes it
YGNodeRef cloneTree(YGNodeRef node) {
  YGNodeRef copy = YGNodeClone(node);
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    YGNodeSwapChild(copy, cloneTree(child(node, i)), i);
  }
  return copy;
}

// Lays out a clone after a change of its own, so that what it keeps sharing is
// stamped as rounded now
void settle(YGNodeRef clone, float padding) {
  YGNodeStyleSetPadding(clone, YGEdgeBottom, padding);
  layout(clone);
}

// Three children per node, four levels below the root: 121 nodes.
void grow(YGNodeRef node, const Config& config, int levels) {
  for (int i = 0; i < 3; i++) {
    if (levels == 1) {
      addChild(node, config, 10);
    } else {
      grow(addChild(node, config), config, levels - 1);
    }
  }
}

YGNodeRef deepTree(const Config& config) {
  YGNodeRef root = newBox(config);
  grow(root, config, 4);
  return root;
}

// The last leaf of the middle subtree: it has siblings before it.
YGNodeRef deepLeaf(YGNodeRef root) {
  return child(child(child(child(root, 1), 1), 1), 2);
}

constexpr int ROWS = 8;
constexpr int CELLS = 4;

// A column of rows, each a row of cells whose rounding depends on where the row
// is: a quarter of a pixel below its top, ten and a quarter high.
YGNodeRef list(const Config& config) {
  YGNodeRef root = newBox(config);
  for (int i = 0; i < ROWS; i++) {
    YGNodeRef row = addChild(root, config, 20);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(row, YGAlignFlexStart);
    for (int k = 0; k < CELLS; k++) {
      YGNodeRef cell = addChild(row, config, 10.25F);
      YGNodeStyleSetWidth(cell, 10);
      YGNodeStyleSetMargin(cell, YGEdgeTop, 0.25F);
    }
  }
  return root;
}

TEST(YogaTest, rounding_of_an_unchanged_tree_visits_only_the_root) {
  const Config config;
  YGNodeRef root = deepTree(config);
  EXPECT_EQ(visited(root), 121);
  EXPECT_EQ(visited(root), 1);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_after_a_leaf_change_visits_its_path_and_siblings) {
  const Config config;
  YGNodeRef root = deepTree(config);
  layout(root);
  YGNodeStyleSetWidth(deepLeaf(root), 50);
  EXPECT_EQ(visited(root), 1 + 3 * 4);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_skips_subtrees_moved_by_whole_pixels) {
  for (const float scale : {1.0F, 1.5F, 2.0F, 3.0F, 100.0F}) {
    const Config config{scale};
    YGNodeRef root = list(config);
    layout(root);
    YGNodeStyleSetHeight(child(root, 2), 40);
    EXPECT_EQ(visited(root), 1 + ROWS + CELLS) << scale;
    EXPECT_TRUE(roundedInFull(root)) << scale;
    YGNodeFreeRecursive(root);
  }
}

TEST(YogaTest, rounding_visits_subtrees_moved_by_part_of_a_pixel) {
  const Config config;
  YGNodeRef root = list(config);
  layout(root);
  YGNodeStyleSetHeight(child(root, 2), 20.5F);
  // The row that grew and the five rows that moved, with their cells
  EXPECT_EQ(visited(root), 1 + ROWS + 6 * CELLS);
  EXPECT_TRUE(roundedInFull(root));
  EXPECT_EQ(YGNodeLayoutGetHeight(child(child(root, 3), 0)), 10);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_of_a_moved_root_skips_only_whole_pixel_moves) {
  const Config config;
  YGNodeRef root = deepTree(config);
  layout(root);
  YGNodeStyleSetPosition(root, YGEdgeLeft, 3);
  EXPECT_EQ(visited(root), 1 + 3);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeStyleSetPosition(root, YGEdgeLeft, 3.5F);
  EXPECT_EQ(visited(root), 121);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_of_an_unscaled_tree_visits_its_changed_path) {
  const Config config{0.0F};
  YGNodeRef root = deepTree(config);
  layout(root);
  YGNodeStyleSetWidth(deepLeaf(root), 50.5F);
  EXPECT_EQ(visited(root), 1 + 3 * 4);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_of_a_changed_clone_skips_the_shared_subtrees) {
  const Config config;
  YGNodeRef original = list(config);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  YGNodeRef row = YGNodeClone(child(clone, 2));
  YGNodeSwapChild(clone, row, 2);
  YGNodeRef cell = YGNodeClone(child(row, 1));
  YGNodeSwapChild(row, cell, 1);
  YGNodeStyleSetHeight(cell, 12);
  EXPECT_EQ(visited(clone), 1 + ROWS + CELLS);
  EXPECT_TRUE(roundedInFull(clone));
  EXPECT_TRUE(roundedInFull(original));
  // A shared subtree was not cloned
  EXPECT_EQ(YGNodeGetOwner(child(child(clone, 0), 0)), child(original, 0));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

TEST(YogaTest, rounding_of_a_clone_sees_the_original_laid_out_again) {
  const Config config;
  YGNodeRef original = list(config);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  // The clone takes its own rows, which keep sharing their cells
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 1);
  layout(clone);
  ASSERT_TRUE(roundedInFull(clone));
  // The original moves every row by half a pixel and rounds the shared cells
  YGNodeStyleSetMargin(child(original, 0), YGEdgeTop, 0.5F);
  layout(original);
  ASSERT_TRUE(roundedInFull(original));
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 2);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

// The same with the C++ copy constructor, which React Native clones with
TEST(YogaTest, rounding_of_a_copied_node_sees_the_original_laid_out_again) {
  const Config config;
  YGNodeRef original = list(config);
  layout(original);
  YGNodeRef clone =
      new facebook::yoga::Node{*facebook::yoga::resolveRef(original)};
  facebook::yoga::resolveRef(clone)->setOwner(nullptr);
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 1);
  layout(clone);
  YGNodeStyleSetMargin(child(original, 0), YGEdgeTop, 0.5F);
  layout(original);
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 2);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

// The clone's rows share their cells with the original's, and a cell then moves
// to a tree that rounds it elsewhere, when it arrives and again later.
TEST(YogaTest, rounding_of_a_clone_sees_a_shared_node_taken_by_another_tree) {
  const Config config;
  YGNodeRef original = list(config);
  YGNodeStyleSetPadding(original, YGEdgeTop, 0.5F);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  settle(clone, 1);
  settle(clone, 2);
  YGNodeRef cell = child(child(original, 0), 0);
  YGNodeRemoveChild(child(original, 0), cell);
  YGNodeRef other = newBox(config);
  YGNodeStyleSetPadding(other, YGEdgeTop, 0.5F);
  YGNodeInsertChild(other, cell, 0);
  layout(other);
  settle(clone, 3);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeStyleSetPadding(other, YGEdgeTop, 0.75F);
  YGNodeStyleSetMargin(cell, YGEdgeTop, 0.6F);
  layout(other);
  settle(clone, 4);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeRemoveChild(other, cell);
  YGNodeFree(other);
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
  YGNodeFree(cell);
}

// The same when the cell's row is freed: the cells it leaves are still held by
// the clone's row.
TEST(YogaTest, rounding_of_a_clone_sees_the_cell_of_a_freed_row_move) {
  const Config config;
  YGNodeRef original = list(config);
  YGNodeStyleSetPadding(original, YGEdgeTop, 0.5F);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  settle(clone, 1);
  settle(clone, 2);
  YGNodeRef row = child(original, 0);
  std::vector<YGNodeRef> cells;
  for (size_t i = 0; i < YGNodeGetChildCount(row); i++) {
    cells.push_back(child(row, i));
  }
  YGNodeFree(row);
  YGNodeRef other = newBox(config);
  YGNodeStyleSetPadding(other, YGEdgeTop, 0.5F);
  YGNodeInsertChild(other, cells[0], 0);
  layout(other);
  settle(clone, 3);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeRemoveChild(other, cells[0]);
  YGNodeFree(other);
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
  for (YGNodeRef cell : cells) {
    YGNodeFree(cell);
  }
}

// The original removes a row, or all of them, which resets them, and a clone
// still holds them: their cells are now rounded from the origin.
TEST(YogaTest, rounding_of_a_clone_sees_shared_rows_removed) {
  for (const bool all : {false, true}) {
    for (const bool set : {false, true}) {
      SCOPED_TRACE(testing::Message() << "all " << all << ", set " << set);
      const Config config;
      YGNodeRef original = list(config);
      YGNodeStyleSetPadding(original, YGEdgeTop, 0.5F);
      layout(original);
      YGNodeRef clone = YGNodeClone(original);
      layout(clone);
      std::vector<YGNodeRef> removed;
      std::vector<YGNodeRef> kept;
      for (size_t i = 0; i < YGNodeGetChildCount(original); i++) {
        (all || i == 2 ? removed : kept).push_back(child(original, i));
      }
      if (set) {
        YGNodeSetChildren(original, kept.data(), kept.size());
      } else if (all) {
        YGNodeRemoveAllChildren(original);
      } else {
        YGNodeRemoveChild(original, removed.front());
      }
      layout(clone);
      EXPECT_TRUE(roundedInFull(clone));
      YGNodeFreeRecursive(clone);
      YGNodeFreeRecursive(original);
      for (YGNodeRef row : removed) {
        YGNodeFreeRecursive(row);
      }
    }
  }
}

// A clone that sets other children, or none, leaves a shared one with its owner.
// Another tree may take it from there and round it elsewhere.
TEST(YogaTest, rounding_sees_a_child_that_another_tree_takes) {
  for (const size_t others : {0, 1}) {
    SCOPED_TRACE(others);
    const Config config;
    YGNodeRef root = newBox(config);
    YGNodeRef box = addChild(root, config, 20);
    YGNodeStyleSetWidth(box, 20.3F);
    YGNodeStyleSetWidth(addChild(box, config, 5), 10.4F);
    layout(root);
    YGNodeRef clone = YGNodeClone(root);
    YGNodeRef other = newBox(config);
    YGNodeSetChildren(clone, &other, others);
    YGNodeRef third = newBox(config);
    YGNodeRef shifted = addChild(third, config);
    YGNodeStyleSetMargin(shifted, YGEdgeLeft, 0.3F);
    YGNodeSetChildren(shifted, &box, 1);
    layout(third);
    layout(root);
    EXPECT_TRUE(roundedInFull(root));
    YGNodeFreeRecursive(clone);
    if (others == 0) {
      YGNodeFree(other);
    }
    YGNodeFreeRecursive(third);
    YGNodeFreeRecursive(root);
  }
}

// A copy of a box holds a shared one with another scale inside it, so a whole
// pixel does not leave the copy alone.
TEST(YogaTest, rounding_of_a_clone_visits_a_shared_box_of_another_scale) {
  const Config config;
  const Config other{1.5F};
  YGNodeRef original = newBox(config);
  YGNodeRef box = addChild(addChild(original, config, 20), config, 12);
  YGNodeStyleSetMargin(addChild(box, other, 10.25F), YGEdgeTop, 0.25F);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  settle(clone, 1);
  YGNodeStyleSetPadding(clone, YGEdgeTop, 1);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

// A change of config or type marks the original's path dirty, not the clone
// that shares the node, whose public values it changes all the same.
TEST(YogaTest, rounding_of_a_clone_sees_a_config_set_on_a_shared_node) {
  const Config config;
  const Config other{3.0F};
  YGNodeRef original = list(config);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  layout(clone);
  YGNodeSetConfig(child(child(original, 0), 0), other.ref);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

TEST(YogaTest, rounding_of_a_clone_sees_a_type_set_on_a_shared_node) {
  const Config config;
  YGNodeRef original = list(config);
  YGNodeStyleSetMargin(child(child(original, 0), 0), YGEdgeTop, 0.6F);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  layout(clone);
  YGNodeSetNodeType(child(child(original, 0), 0), YGNodeTypeText);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

// A layout started on a cell writes it as if it were the root, and a clone of
// the root shares it.
TEST(YogaTest, rounding_of_a_clone_sees_a_layout_started_on_a_shared_cell) {
  const Config config;
  YGNodeRef original = list(config);
  YGNodeStyleSetPadding(original, YGEdgeTop, 0.5F);
  YGNodeStyleSetWidthPercent(child(child(original, 2), 1), 10);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  layout(clone);
  layout(child(child(original, 2), 1), 90);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
}

TEST(YogaTest, rounding_sees_a_node_given_to_another_parent) {
  const Config config;
  YGNodeRef original = list(config);
  YGNodeStyleSetPadding(original, YGEdgeTop, 0.5F);
  layout(original);
  YGNodeRef row = child(original, 0);
  std::vector<YGNodeRef> cells = {child(row, 0), child(row, 1)};
  YGNodeRef other = newBox(config);
  YGNodeStyleSetPadding(other, YGEdgeTop, 0.5F);
  // Takes the cells while the row still lists them
  YGNodeSetChildren(other, cells.data(), cells.size());
  layout(other);
  YGNodeStyleSetHeight(child(original, 3), 30);
  layout(original);
  EXPECT_TRUE(roundedInFull(original));
  YGNodeRemoveAllChildren(other);
  YGNodeFree(other);
  YGNodeFreeRecursive(original);
  // The row no longer owns the cells it listed, so it does not free them
  for (YGNodeRef cell : cells) {
    YGNodeFree(cell);
  }
}

// A grid lays out a baseline aligned item even when the grid is only measured,
// and then keeps the layout it has: the item is written with no node above it
// laid out.
TEST(YogaTest, rounding_sees_an_item_laid_out_while_its_grid_is_measured) {
  const Config config;
  YGNodeRef root = newBox(config);
  YGNodeRef grid = addChild(root, config);
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 1);
  YGNodeStyleSetGridTemplateColumn(grid, 0, YGGridTrackTypePercent, 43);
  YGNodeRef item = addChild(grid, config);
  YGNodeStyleSetAlignSelf(item, YGAlignBaseline);
  YGNodeStyleSetPaddingPercent(item, YGEdgeTop, 31);
  // A text node, which is never rounded down
  YGNodeSetMeasureFunc(
      item,
      [](YGNodeConstRef,
         float width,
         YGMeasureMode widthMode,
         float,
         YGMeasureMode) {
        return widthMode == YGMeasureModeUndefined ? YGSize{60, 7}
                                                   : YGSize{width, 56};
      });
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(root, YGUndefined, 455, YGDirectionLTR);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_sees_a_child_swapped_in_from_another_tree) {
  const Config config;
  YGNodeRef root = list(config);
  layout(root);
  YGNodeRef other = list(config);
  YGNodeStyleSetPadding(other, YGEdgeTop, 0.5F);
  layout(other);
  YGNodeRef moved = child(other, 0);
  YGNodeRef replaced = child(root, 3);
  YGNodeSwapChild(root, moved, 3);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeSwapChild(root, replaced, 3);
  YGNodeSwapChild(other, moved, 0);
  YGNodeFreeRecursive(other);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_sees_a_layout_started_on_an_inner_node) {
  const Config config;
  YGNodeRef root = list(config);
  YGNodeStyleSetPadding(root, YGEdgeTop, 0.5F);
  YGNodeStyleSetWidthPercent(child(child(root, 2), 1), 10);
  layout(root);
  layout(child(child(root, 2), 1), 90);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// A clean clone leaves its new parent clean, and holds what the replaced child
// held.
TEST(YogaTest, rounding_after_a_clean_clone_is_swapped_in) {
  const Config config;
  YGNodeRef root = list(config);
  YGNodeStyleSetPadding(root, YGEdgeTop, 0.5F);
  layout(root);
  YGNodeRef replaced = child(root, 3);
  YGNodeSwapChild(root, cloneTree(replaced), 3);
  EXPECT_FALSE(YGNodeIsDirty(root));
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeStyleSetHeight(child(root, 0), 20.5F);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(replaced);
  YGNodeFreeRecursive(root);
}

// The absolute box is laid out by the root, through static boxes that are
// answered from their cache.
TEST(YogaTest, rounding_reaches_an_absolute_child_through_static_boxes) {
  const Config config;
  YGNodeRef root = newBox(config);
  YGNodeRef outer = addChild(root, config, 20);
  YGNodeStyleSetPositionType(outer, YGPositionTypeStatic);
  YGNodeRef inner = addChild(outer, config, 10);
  YGNodeStyleSetPositionType(inner, YGPositionTypeStatic);
  YGNodeRef absolute = addChild(inner, config, 5);
  YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
  YGNodeStyleSetWidthPercent(absolute, 33);
  addChild(root, config, 10);
  layout(root);
  layout(root, 150);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeStyleSetHeight(child(root, 1), 12);
  layout(root, 150);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_sees_a_scale_change_deep_in_an_unchanged_tree) {
  Config config;
  Config deep;
  YGNodeRef root = list(config);
  YGNodeSetConfig(child(child(root, 5), 1), deep.ref);
  layout(root);
  YGConfigSetPointScaleFactor(deep.ref, 4.0F);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGConfigSetPointScaleFactor(deep.ref, 3.0F);
  YGNodeStyleSetHeight(child(root, 0), 40);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// A child at another scale is rounded from its absolute position, so a move by
// whole pixels of its parent is not one for it.
TEST(YogaTest, rounding_of_a_child_at_another_scale_follows_its_parent) {
  const Config config;
  const Config other{3.0F};
  YGNodeRef root = list(config);
  YGNodeSetConfig(child(child(root, 5), 1), other.ref);
  layout(root);
  YGNodeStyleSetHeight(child(root, 2), 21);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// Boxes that hold another scale, as a leaf and as a box with children, moved by
// a whole pixel of their own, which is one and a half of the other scale's.
TEST(YogaTest, rounding_visits_boxes_that_hold_another_scale) {
  const Config config;
  const Config other{1.5F};
  YGNodeRef root = newBox(config);
  YGNodeRef above = addChild(root, config, 10);
  YGNodeRef leaf = addChild(addChild(root, config, 20), other, 10.25F);
  YGNodeStyleSetMargin(leaf, YGEdgeTop, 0.25F);
  YGNodeRef row = addChild(addChild(root, config, 20), other, 12);
  YGNodeStyleSetMargin(row, YGEdgeTop, 0.25F);
  addChild(row, other, 10.25F);
  layout(root);
  YGNodeStyleSetHeight(above, 11);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// A node without a box passes on that its child has another scale.
TEST(YogaTest, rounding_visits_a_contents_node_that_holds_another_scale) {
  const Config config;
  const Config other{1.5F};
  YGNodeRef root = newBox(config);
  YGNodeRef above = addChild(root, config, 10);
  YGNodeRef contents = addChild(addChild(root, config, 20), config);
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeStyleSetMargin(addChild(contents, other, 10.25F), YGEdgeTop, 0.25F);
  layout(root);
  YGNodeStyleSetHeight(above, 11);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// A Text node with children stays at the same part of a pixel while the box
// around it starts elsewhere in one, which its children's positions show.
TEST(YogaTest, rounding_visits_text_with_children_when_its_parent_moves) {
  const Config config;
  YGNodeRef root = newBox(config);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef box = addChild(root, config, 20);
  YGNodeStyleSetWidth(box, 50);
  YGNodeStyleSetMargin(box, YGEdgeLeft, 0.25F);
  YGNodeStyleSetPadding(box, YGEdgeLeft, 0.5F);
  YGNodeRef text = addChild(box, config, 10);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetWidth(text, 30);
  YGNodeRef inside = addChild(text, config, 5);
  YGNodeStyleSetWidth(inside, 10);
  YGNodeStyleSetMargin(inside, YGEdgeLeft, 0.5F);
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetLeft(inside), 1);
  YGNodeStyleSetMargin(box, YGEdgeLeft, 0.75F);
  YGNodeStyleSetPadding(box, YGEdgeLeft, 0);
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetLeft(inside), 0);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// A part of a pixel that a float does not hold matches nothing: the float
// nearest to it is another part, on the other side of a half.
TEST(YogaTest, rounding_visits_a_box_whose_part_of_a_pixel_floats_cannot_hold) {
  const Config config;
  YGNodeRef root = newBox(config);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef outer = addChild(root, config, 20);
  YGNodeStyleSetWidth(outer, 50);
  YGNodeStyleSetMargin(outer, YGEdgeLeft, 0.25F);
  YGNodeStyleSetPadding(outer, YGEdgeLeft, 0x1p-27F);
  YGNodeRef box = addChild(outer, config, 10);
  YGNodeStyleSetWidth(box, 30);
  YGNodeRef inside = addChild(box, config, 5);
  YGNodeStyleSetWidth(inside, 10);
  // With a quarter, 0.2498999983 is just below the half that the pass snaps to
  YGNodeStyleSetMargin(inside, YGEdgeLeft, 0x1.ffcb92p-3F);
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetLeft(inside), 1);
  YGNodeStyleSetPadding(outer, YGEdgeLeft, 0);
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetLeft(inside), 0);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// Positions that overflow a float round to NaN, written as YGUndefined whatever
// sign the processor gave it.
TEST(YogaTest, rounding_writes_one_nan) {
  const Config config;
  YGNodeRef root = newBox(config);
  YGNodeRef box = addChild(root, config, 10);
  YGNodeStyleSetMargin(box, YGEdgeLeft, -3e38F);
  YGNodeStyleSetPosition(box, YGEdgeLeft, -3e38F);
  layout(root);
  EXPECT_EQ(
      std::bit_cast<uint32_t>(YGNodeLayoutGetLeft(box)),
      std::bit_cast<uint32_t>(YGUndefined));
  EXPECT_EQ(
      std::bit_cast<uint32_t>(YGNodeLayoutGetWidth(box)),
      std::bit_cast<uint32_t>(YGUndefined));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_after_the_earlier_rounding_computes_every_node_again) {
  Config config;
  YGNodeRef root = list(config);
  YGNodeStyleSetPadding(root, YGEdgeTop, 0.5F);
  layout(root);
  YGConfigSetErrata(config.ref, YGErrataPixelGridRoundingFeedsLayout);
  layout(root);
  YGConfigSetErrata(config.ref, YGErrataNone);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// The same when only the root changes its config, which leaves the configs of
// the other nodes as they were.
TEST(YogaTest, rounding_after_a_root_with_the_earlier_rounding) {
  const Config config;
  Config earlier;
  YGConfigSetErrata(earlier.ref, YGErrataPixelGridRoundingFeedsLayout);
  YGNodeRef root = list(config);
  YGNodeStyleSetPadding(root, YGEdgeTop, 0.5F);
  layout(root);
  YGNodeSetConfig(root, earlier.ref);
  layout(root);
  YGNodeSetConfig(root, config.ref);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// The earlier rounding floors the public position of a text box again, which
// far from the origin is a float below the whole pixel it was floored to.
TEST(YogaTest, rounding_after_the_earlier_rounding_of_a_kept_text_box) {
  const Config config{1.5F};
  const Config own{1.5F};
  YGNodeRef root = newBox(own);
  YGNodeRef box = addChild(root, config, 10);
  YGNodeRef text = addChild(box, config, 5);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetMargin(text, YGEdgeLeft, 66666.67F);
  layout(root);
  YGConfigSetErrata(own.ref, YGErrataPixelGridRoundingFeedsLayout);
  layout(root);
  YGConfigSetErrata(own.ref, YGErrataNone);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

YGSize measureCell(
    YGNodeConstRef /*node*/,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  return YGSize{.width = 10.25F, .height = 10.25F};
}

TEST(YogaTest, rounding_sees_a_node_type_change_without_a_relayout) {
  const Config config;
  YGNodeRef root = list(config);
  YGNodeStyleSetMargin(child(child(root, 5), 0), YGEdgeTop, 0.6F);
  layout(root);
  YGNodeSetMeasureFunc(child(child(root, 5), 0), measureCell);
  YGNodeStyleSetHeight(child(root, 0), 40);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// A Text node with children gives them an edge that its own position floored,
// which the part of its origin below a pixel does not say.
TEST(YogaTest, rounding_of_text_with_children_follows_its_position) {
  const Config config;
  YGNodeRef root = newBox(config);
  YGNodeRef above = addChild(root, config, 10);
  YGNodeRef text = addChild(root, config, 20);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetMargin(text, YGEdgeTop, 0.6F);
  YGNodeRef inside = addChild(text, config);
  YGNodeRef deepest = addChild(inside, config, 10.25F);
  YGNodeStyleSetMargin(deepest, YGEdgeTop, 0.25F);
  layout(root);
  YGNodeStyleSetHeight(above, 11);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

// The edge a Text node gives its children is its parent's plus the float its
// public position holds, which at a scale of 1.5 is not a whole pixel.
TEST(YogaTest, rounding_measures_children_from_the_public_edge_of_a_text_node) {
  const Config config{1.5F};
  YGNodeRef root = newBox(config);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef text = addChild(root, config, 20);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetWidth(text, 50);
  YGNodeStyleSetMargin(text, YGEdgeLeft, 101);
  YGNodeStyleSetMargin(text, YGEdgeTop, 101);
  YGNodeRef inside = addChild(text, config, 10);
  YGNodeStyleSetWidth(inside, 10);
  YGNodeStyleSetMargin(inside, YGEdgeLeft, 0.5F);
  YGNodeStyleSetMargin(inside, YGEdgeTop, 0.5F);
  layout(root, 300);
  // The child starts at pixel 152, the text node's public edge is at the float
  // nearest to pixel 151
  EXPECT_EQ(
      YGNodeLayoutGetLeft(inside),
      static_cast<float>(152 / 1.5 - static_cast<float>(151 / 1.5)));
  EXPECT_EQ(YGNodeLayoutGetTop(inside), YGNodeLayoutGetLeft(inside));
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_sees_nodes_hidden_shown_and_without_a_box) {
  const Config config;
  YGNodeRef root = list(config);
  layout(root);
  for (const auto display :
       {YGDisplayNone, YGDisplayFlex, YGDisplayContents, YGDisplayFlex}) {
    YGNodeStyleSetDisplay(child(root, 3), display);
    layout(root);
    EXPECT_TRUE(roundedInFull(root)) << display;
    YGNodeStyleSetHeight(child(root, 0), 20.5F + static_cast<float>(display));
    layout(root);
    EXPECT_TRUE(roundedInFull(root)) << display;
  }
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_of_a_tree_above_and_left_of_the_origin) {
  const Config config{3.0F};
  YGNodeRef root = list(config);
  YGNodeStyleSetPosition(root, YGEdgeTop, -1000.1F);
  YGNodeStyleSetPosition(root, YGEdgeLeft, -0.1F);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeStyleSetHeight(child(root, 2), 40);
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
  YGNodeFreeRecursive(root);
}

YGSize measureText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float full =
      static_cast<float>(*static_cast<uint32_t*>(YGNodeGetContext(node))) *
      7.3F;
  const float used =
      widthMode == YGMeasureModeUndefined ? full : std::fmin(full, width);
  const float lines = std::ceil(full / std::fmax(used, 7.3F));
  return YGSize{
      .width = widthMode == YGMeasureModeExactly ? width : used,
      .height = heightMode == YGMeasureModeExactly ? height : lines * 9.7F};
}

// One random history of a tree, its draws made one by one so that every
// compiler makes the same one. With full, a change of the scale of a config
// that no node uses comes before each layout, so that rounding skips nothing.
class History {
 public:
  History(uint32_t seed, bool full) : random_{seed}, full_{full} {
    for (YGConfigRef config : configs_) {
      YGConfigSetPointScaleFactor(config, scale());
    }
    if (pick(6) == 0) {
      YGConfigSetErrata(configs_[1], YGErrataPixelGridRoundingFeedsLayout);
    }
    const uint32_t count = 4 + pick(9);
    texts_.reserve(count);
    for (uint32_t i = 0; i < count; i++) {
      add(i);
    }
  }
  History(const History&) = delete;
  History& operator=(const History&) = delete;
  ~History() {
    // The copies that a layout of the clone made are its own
    if (clone_ != nullptr) {
      YGNodeFreeRecursive(clone_);
    }
    YGNodeFreeRecursive(nodes_[0]);
    for (YGConfigRef config : configs_) {
      YGConfigFree(config);
    }
    YGConfigFree(unused_);
  }

  // The public boxes of the tree and of its clone after every layout
  std::vector<std::vector<uint32_t>> run() {
    width_ = 80 + number(200);
    height_ = pick(2) != 0 ? YGUndefined : 60 + number(200);
    for (int step = 0; step < 16; step++) {
      change();
      lay(nodes_[0], width_, height_);
      if (pick(4) == 0) {
        lay(nodes_[0], width_, height_);
      }
    }
    return log_;
  }

 private:
  uint32_t pick(uint32_t count) {
    return static_cast<uint32_t>(random_()) % count;
  }

  float number(uint32_t below) {
    return static_cast<float>(pick(below * 10)) / 10.0F * 1.037F;
  }

  float scale() {
    constexpr float SCALES[] = {1.0F, 2.0F, 1.5F, 3.0F};
    return SCALES[pick(4)];
  }

  void add(uint32_t index) {
    const uint32_t config = pick(5) == 0 ? 1 : 0;
    YGNodeRef node = YGNodeNewWithConfig(configs_[config]);
    YGNodeRef parent = nullptr;
    if (index > 0) {
      do {
        parent = nodes_[pick(index)];
      } while (YGNodeHasMeasureFunc(parent));
      if (pick(3) == 0) {
        texts_.push_back(1 + pick(14));
        YGNodeSetContext(node, &texts_.back());
        YGNodeSetMeasureFunc(node, measureText);
        if (pick(2) != 0) {
          YGNodeSetNodeType(node, YGNodeTypeText);
        }
      }
    }
    for (uint32_t i = pick(4) + 1; i > 0; i--) {
      restyle(node);
    }
    if (parent != nullptr) {
      YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
    }
    nodes_.push_back(node);
  }

  void restyle(YGNodeRef node) {
    constexpr YGDisplay DISPLAYS[] = {
        YGDisplayFlex, YGDisplayNone, YGDisplayContents, YGDisplayGrid};
    const uint32_t kind = pick(12);
    const auto edge = static_cast<YGEdge>(pick(4));
    switch (kind) {
      case 0:
        YGNodeStyleSetPadding(node, edge, number(4));
        break;
      case 1:
        YGNodeStyleSetMargin(node, edge, number(5));
        break;
      case 2:
        YGNodeStyleSetFlexDirection(
            node, static_cast<YGFlexDirection>(pick(4)));
        break;
      case 3:
        YGNodeStyleSetAlignItems(node, static_cast<YGAlign>(1 + pick(5)));
        break;
      case 4:
        YGNodeStyleSetJustifyContent(node, static_cast<YGJustify>(pick(6)));
        break;
      case 5:
        YGNodeStyleSetWidth(node, number(80));
        break;
      case 6:
        YGNodeStyleSetHeight(node, number(60));
        break;
      case 7:
        YGNodeStyleSetWidthPercent(node, number(90));
        break;
      case 8:
        YGNodeStyleSetFlexGrow(node, static_cast<float>(pick(2)));
        break;
      case 9:
        YGNodeStyleSetDisplay(node, DISPLAYS[pick(4)]);
        break;
      case 10:
        YGNodeStyleSetPositionType(node, static_cast<YGPositionType>(pick(3)));
        YGNodeStyleSetPosition(node, YGEdgeLeft, number(9));
        break;
      default:
        YGNodeStyleSetWidthAuto(node);
        break;
    }
  }

  bool isUnder(YGNodeConstRef ancestor, YGNodeRef node) {
    while (node != nullptr && node != ancestor) {
      node = YGNodeGetOwner(node);
    }
    return node != nullptr;
  }

  void move(YGNodeRef node) {
    YGNodeRef parent = nodes_[pick(static_cast<uint32_t>(nodes_.size()))];
    if (node != nodes_[0] && YGNodeGetOwner(node) != nullptr &&
        !YGNodeHasMeasureFunc(parent) && !isUnder(node, parent)) {
      YGNodeRemoveChild(YGNodeGetOwner(node), node);
      YGNodeInsertChild(
          parent,
          node,
          pick(static_cast<uint32_t>(YGNodeGetChildCount(parent)) + 1));
    }
  }

  void change() {
    YGNodeRef node = nodes_[pick(static_cast<uint32_t>(nodes_.size()))];
    switch (pick(14)) {
      case 0:
        width_ += pick(2) != 0 ? 0.3F : -7.0F;
        break;
      case 1:
      case 2:
        restyle(node);
        break;
      case 3:
        if (YGNodeHasMeasureFunc(node)) {
          *static_cast<uint32_t*>(YGNodeGetContext(node)) = 1 + pick(14);
          YGNodeMarkDirty(node);
        }
        break;
      case 4: {
        const float width =
            pick(3) != 0 ? YGNodeLayoutGetWidth(node) : number(90);
        lay(node, width, pick(2) != 0 ? YGUndefined : number(90));
        break;
      }
      case 5:
        lay(node, YGUndefined, YGUndefined);
        break;
      case 6:
        move(node);
        break;
      case 7:
        YGNodeSetNodeType(
            node, pick(2) != 0 ? YGNodeTypeText : YGNodeTypeDefault);
        break;
      case 8: {
        YGConfigRef config = configs_[pick(2)];
        YGConfigSetPointScaleFactor(config, scale());
        break;
      }
      case 9:
        YGNodeSetConfig(node, configs_[pick(2)]);
        break;
      case 10:
        if (clone_ == nullptr) {
          clone_ = YGNodeClone(nodes_[0]);
        }
        break;
      case 11:
        if (clone_ != nullptr) {
          lay(clone_, width_ + (pick(2) != 0 ? 0 : number(9)), height_);
        }
        break;
      default:
        width_ += 0.5F;
        break;
    }
  }

  void lay(YGNodeRef node, float width, float height) {
    if (full_) {
      unusedScale_ = unusedScale_ == 1.0F ? 2.0F : 1.0F;
      YGConfigSetPointScaleFactor(unused_, unusedScale_);
    }
    YGNodeCalculateLayout(node, width, height, YGDirectionLTR);
    log_.emplace_back();
    record(nodes_[0]);
    if (clone_ != nullptr) {
      record(clone_);
    }
  }

  void record(YGNodeRef node) {
    for (const float value :
         {YGNodeLayoutGetLeft(node),
          YGNodeLayoutGetTop(node),
          YGNodeLayoutGetWidth(node),
          YGNodeLayoutGetHeight(node)}) {
      log_.back().push_back(std::bit_cast<uint32_t>(value));
    }
    for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
      record(YGNodeGetChild(node, i));
    }
  }

  std::mt19937 random_;
  bool full_;
  YGConfigRef configs_[2] = {YGConfigNew(), YGConfigNew()};
  YGConfigRef unused_ = YGConfigNew();
  float unusedScale_ = 1;
  float width_ = 0;
  float height_ = 0;
  std::vector<YGNodeRef> nodes_;
  std::vector<uint32_t> texts_;
  YGNodeRef clone_ = nullptr;
  std::vector<std::vector<uint32_t>> log_;
};

// Layouts of the root and of inner nodes, children moved, clones, changes of
// styles, scales, configs and node types: skipping a subtree never changes a
// public value
TEST(YogaTest, rounding_of_random_histories_skips_nothing_that_changes) {
  for (uint32_t seed = 0; seed < 300; seed++) {
    // This one reaches an assertion about an indefinite size, with or without
    // the skip
    if (seed == 31) {
      continue;
    }
    const auto skipped = History{seed, false}.run();
    const auto full = History{seed, true}.run();
    ASSERT_EQ(skipped, full) << "seed " << seed;
  }
}

} // namespace
