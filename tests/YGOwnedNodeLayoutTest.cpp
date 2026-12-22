/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// A layout started on a node that has an owner gives the node what it gives it
// in a new tree, and the next layout of the root gives the whole tree what a
// new one has.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/algorithm/PixelGrid.h>
#include <yoga/event/event.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

using facebook::yoga::Event;

// 50.5 by 39.3 points of content, and the height an exact request asks for
YGSize content(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  float measuredWidth = 50.5F;
  if (widthMode == YGMeasureModeExactly) {
    measuredWidth = width;
  } else if (widthMode == YGMeasureModeAtMost) {
    measuredWidth = std::fmin(width, 50.5F);
  }
  return YGSize{
      .width = measuredWidth,
      .height = heightMode == YGMeasureModeExactly ? height : 39.3F};
}

enum class Shape { Leaf, Container, Deep };

// A row root with the measured leaf in it, below a box, or two boxes down. The
// node laid out on its own is the leaf, or the box of the container shape.
struct Tree {
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef inner = nullptr;

  explicit Tree(Shape shape, YGErrata errata = YGErrataNone) {
    YGConfigSetErrata(config, errata);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeRef holder = root;
    if (shape == Shape::Deep) {
      // The row takes the column's height, and stretches the leaf to it
      holder = add(add(root), YGFlexDirectionRow);
      YGNodeStyleSetFlexGrow(holder, 1);
    }
    YGNodeRef box = shape == Shape::Container ? add(holder) : holder;
    YGNodeRef leaf = YGNodeNewWithConfig(config);
    YGNodeSetMeasureFunc(leaf, content);
    YGNodeInsertChild(box, leaf, 0);
    inner = shape == Shape::Container ? box : leaf;
  }
  Tree(const Tree&) = delete;
  Tree& operator=(const Tree&) = delete;
  ~Tree() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  YGNodeRef add(
      YGNodeRef parent,
      YGFlexDirection direction = YGFlexDirectionColumn) const {
    YGNodeRef node = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(node, direction);
    YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
    return node;
  }
};

// The public box of every node, as bits
void boxes(YGNodeRef node, std::vector<uint32_t>& out) {
  for (const float value :
       {YGNodeLayoutGetLeft(node),
        YGNodeLayoutGetTop(node),
        YGNodeLayoutGetWidth(node),
        YGNodeLayoutGetHeight(node)}) {
    out.push_back(std::bit_cast<uint32_t>(value));
  }
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    boxes(YGNodeGetChild(node, i), out);
  }
}

std::vector<uint32_t> boxes(YGNodeRef node) {
  std::vector<uint32_t> out;
  boxes(node, out);
  return out;
}

void layout(
    YGNodeRef node,
    float width = YGUndefined,
    float height = YGUndefined) {
  YGNodeCalculateLayout(node, width, height, YGDirectionLTR);
}

// Root at no size, root at 200 by 150, the inner node on its own, root again.
// Each step gives what a new tree gives for it.
void expectAsNewTrees(Shape shape, YGErrata errata = YGErrataNone) {
  Tree live{shape, errata};

  layout(live.root);
  {
    Tree fresh{shape, errata};
    layout(fresh.root);
    EXPECT_EQ(boxes(live.root), boxes(fresh.root));
  }
  layout(live.root, 200, 150);
  {
    Tree fresh{shape, errata};
    layout(fresh.root, 200, 150);
    EXPECT_EQ(boxes(live.root), boxes(fresh.root));
  }
  layout(live.inner);
  {
    Tree fresh{shape, errata};
    layout(fresh.inner);
    EXPECT_EQ(boxes(live.inner), boxes(fresh.inner));
  }
  layout(live.root, 200, 150);
  {
    Tree fresh{shape, errata};
    layout(fresh.root, 200, 150);
    EXPECT_EQ(boxes(live.root), boxes(fresh.root));
  }
}

// Answered from a measurement of another size, the leaf kept its old public
// size, and the root then kept what the inner layout had written
TEST(YogaTest, owned_leaf_laid_out_on_its_own_is_as_new) {
  expectAsNewTrees(Shape::Leaf);
}

TEST(YogaTest, owned_box_laid_out_on_its_own_is_as_new) {
  expectAsNewTrees(Shape::Container);
}

TEST(YogaTest, owned_node_two_levels_down_laid_out_on_its_own_is_as_new) {
  expectAsNewTrees(Shape::Deep);
}

TEST(YogaTest, owned_node_laid_out_on_its_own_with_the_earlier_rounding) {
  expectAsNewTrees(Shape::Leaf, YGErrataPixelGridRoundingFeedsLayout);
}

// A clone of the root shares the leaf
TEST(YogaTest, owned_leaf_shared_with_a_clone_laid_out_on_its_own) {
  Tree live{Shape::Deep};
  layout(live.root, 200, 150);
  YGNodeRef clone = YGNodeClone(live.root);
  layout(clone, 200, 150);
  layout(live.inner);
  layout(live.root, 200, 150);
  layout(clone, 200, 150);
  Tree fresh{Shape::Deep};
  layout(fresh.root, 200, 150);
  EXPECT_EQ(boxes(live.root), boxes(fresh.root));
  EXPECT_TRUE(
      facebook::yoga::isRoundedAsByFullPass(facebook::yoga::resolveRef(clone)));
  YGNodeFreeRecursive(clone);
}

// The original is freed, so the leaf a clone holds has no owner, and a layout
// of it is one of a root that a cached measurement answers, without moving it.
// The clone's root sits a quarter of a point down, which its rounding sees.
TEST(YogaTest, leaf_left_to_a_clone_laid_out_on_its_own) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetPosition(root, YGEdgeTop, 0.25F);
  YGNodeRef leaf = YGNodeNew();
  YGNodeSetMeasureFunc(leaf, content);
  YGNodeInsertChild(root, leaf, 0);
  layout(root);
  layout(root, 200, 150);
  YGNodeRef clone = YGNodeClone(root);
  YGNodeFree(root);
  layout(clone, 200, 150);
  layout(leaf);
  layout(clone, 200, 150);
  EXPECT_TRUE(
      facebook::yoga::isRoundedAsByFullPass(facebook::yoga::resolveRef(clone)));
  YGNodeFree(clone);
  YGNodeFree(leaf);
}

// An inner layout answered from the node's cache leaves the root's: the next
// layout of the root visits the root alone
TEST(YogaTest, inner_layout_that_changes_nothing_keeps_the_root_cached) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef row = YGNodeNew();
  YGNodeInsertChild(root, row, 0);
  YGNodeRef box = YGNodeNew();
  YGNodeStyleSetWidth(box, 33.4F);
  YGNodeStyleSetHeight(box, 10.4F);
  YGNodeInsertChild(row, box, 0);
  layout(root);
  layout(box, 100, 100);
  layout(root);
  layout(box, 100, 100);
  layout(root);
  layout(box, 100, 100);
  int cachedLayouts = 0;
  int rounded = 0;
  Event::subscribe([&](YGNodeConstRef, Event::Type type, Event::Data data) {
    if (type == Event::LayoutPassEnd) {
      cachedLayouts =
          data.get<Event::LayoutPassEnd>().layoutData->cachedLayouts;
      rounded = data.get<Event::LayoutPassEnd>().layoutData->roundedNodes;
    }
  });
  layout(root);
  Event::reset();
  EXPECT_EQ(cachedLayouts, 1);
  EXPECT_EQ(rounded, 1);
  YGNodeFreeRecursive(root);
}

} // namespace
