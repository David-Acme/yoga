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

// The clone's rows share their cells with rows that are later freed, and the
// cells then move to a tree that rounds them elsewhere.
TEST(YogaTest, rounding_of_a_clone_sees_a_shared_node_taken_by_another_tree) {
  const Config config;
  YGNodeRef original = list(config);
  layout(original);
  YGNodeRef clone = YGNodeClone(original);
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 1);
  layout(clone);
  YGNodeRef cell = child(child(original, 0), 0);
  YGNodeRemoveChild(child(original, 0), cell);
  YGNodeRef other = newBox(config);
  YGNodeStyleSetPadding(other, YGEdgeTop, 0.5F);
  YGNodeInsertChild(other, cell, 0);
  layout(other);
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 2);
  layout(clone);
  EXPECT_TRUE(roundedInFull(clone));
  YGNodeRemoveChild(other, cell);
  YGNodeFree(other);
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
  YGNodeFree(cell);
}

TEST(YogaTest, rounding_sees_a_node_given_to_another_parent) {
  const Config config;
  YGNodeRef original = list(config);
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

TEST(YogaTest, rounding_sees_a_swapped_child_without_a_relayout) {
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
  layout(root);
  layout(child(root, 2));
  layout(root);
  EXPECT_TRUE(roundedInFull(root));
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

} // namespace
