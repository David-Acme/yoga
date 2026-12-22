/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <limits>

#include "util/AllocationCounter.h"

// The depth style of a node: its defaults, its setters and getters, how it
// follows the node through copy, clone, reset and free, and that editing it
// leaves the 2D tree clean.

namespace {

using facebook::yoga::test::countAllocations;
using facebook::yoga::test::liveAllocations;

constexpr YGValue kAuto{YGUndefined, YGUnitAuto};
constexpr YGValue kUndefined{YGUndefined, YGUnitUndefined};

YGValue points(float value) {
  return {value, YGUnitPoint};
}

YGValue percent(float value) {
  return {value, YGUnitPercent};
}

int gDirtiedCalls = 0; // NOLINT

void countDirtied(YGNodeConstRef /*node*/) {
  gDirtiedCalls++;
}

// Every depth setter, each with a value other than the default.
void setEveryDepthStyle(YGNodeRef node) {
  YGNodeStyleSetDepth(node, 40);
  YGNodeStyleSetMinDepth(node, 5);
  YGNodeStyleSetMaxDepthPercent(node, 80);
  YGNodeStyleSetDepthPadding(node, YGDepthEdgeBack, 2);
  YGNodeStyleSetDepthPaddingPercent(node, YGDepthEdgeFront, 3);
  YGNodeStyleSetDepthPosition(node, YGDepthEdgeBack, 4);
  YGNodeStyleSetDepthPositionPercent(node, YGDepthEdgeFront, 6);
  YGNodeStyleSetDepthAlignItems(node, YGDepthAlignCenter);
  YGNodeStyleSetDepthAlignSelf(node, YGDepthAlignFront);
}

void expectEveryDepthStyle(YGNodeConstRef node) {
  EXPECT_EQ(YGNodeStyleGetDepth(node), points(40));
  EXPECT_EQ(YGNodeStyleGetMinDepth(node), points(5));
  EXPECT_EQ(YGNodeStyleGetMaxDepth(node), percent(80));
  EXPECT_EQ(YGNodeStyleGetDepthPadding(node, YGDepthEdgeBack), points(2));
  EXPECT_EQ(YGNodeStyleGetDepthPadding(node, YGDepthEdgeFront), percent(3));
  EXPECT_EQ(YGNodeStyleGetDepthPosition(node, YGDepthEdgeBack), points(4));
  EXPECT_EQ(YGNodeStyleGetDepthPosition(node, YGDepthEdgeFront), percent(6));
  EXPECT_EQ(YGNodeStyleGetDepthAlignItems(node), YGDepthAlignCenter);
  EXPECT_EQ(YGNodeStyleGetDepthAlignSelf(node), YGDepthAlignFront);
}

void expectDefaultDepthStyle(YGNodeConstRef node) {
  EXPECT_EQ(YGNodeStyleGetDepth(node), kAuto);
  EXPECT_EQ(YGNodeStyleGetMinDepth(node), kUndefined);
  EXPECT_EQ(YGNodeStyleGetMaxDepth(node), kUndefined);
  for (const auto edge : {YGDepthEdgeBack, YGDepthEdgeFront}) {
    EXPECT_EQ(YGNodeStyleGetDepthPadding(node, edge), kUndefined);
    EXPECT_EQ(YGNodeStyleGetDepthPosition(node, edge), kUndefined);
  }
  EXPECT_EQ(YGNodeStyleGetDepthAlignItems(node), YGDepthAlignBack);
  EXPECT_EQ(YGNodeStyleGetDepthAlignSelf(node), YGDepthAlignAuto);
}

void setDefaultDepthStyle(YGNodeRef node) {
  YGNodeStyleSetDepthAuto(node);
  YGNodeStyleSetMinDepth(node, YGUndefined);
  YGNodeStyleSetMaxDepth(node, YGUndefined);
  for (const auto edge : {YGDepthEdgeBack, YGDepthEdgeFront}) {
    YGNodeStyleSetDepthPadding(node, edge, YGUndefined);
    YGNodeStyleSetDepthPosition(node, edge, YGUndefined);
  }
  YGNodeStyleSetDepthAlignItems(node, YGDepthAlignBack);
  YGNodeStyleSetDepthAlignSelf(node, YGDepthAlignAuto);
}

struct Tree {
  YGNodeRef root = YGNodeNew();
  YGNodeRef row = YGNodeNew();
  YGNodeRef leaf = YGNodeNew();

  Tree() {
    YGNodeInsertChild(root, row, 0);
    YGNodeInsertChild(row, leaf, 0);
    YGNodeStyleSetHeight(leaf, 10);
    YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);
  }
  Tree(const Tree&) = delete;
  Tree& operator=(const Tree&) = delete;
  ~Tree() {
    YGNodeFreeRecursive(root);
  }
};

} // namespace

TEST(YogaTest, depth_style_defaults) {
  YGNodeRef node = YGNodeNew();
  expectDefaultDepthStyle(node);
  YGNodeFree(node);
}

TEST(YogaTest, depth_style_setters_and_getters) {
  YGNodeRef node = YGNodeNew();
  setEveryDepthStyle(node);
  expectEveryDepthStyle(node);

  YGNodeStyleSetDepthPercent(node, 50);
  EXPECT_EQ(YGNodeStyleGetDepth(node), percent(50));
  YGNodeStyleSetDepthAuto(node);
  EXPECT_EQ(YGNodeStyleGetDepth(node), kAuto);
  YGNodeStyleSetMinDepthPercent(node, 10);
  EXPECT_EQ(YGNodeStyleGetMinDepth(node), percent(10));
  YGNodeStyleSetMaxDepth(node, 90);
  EXPECT_EQ(YGNodeStyleGetMaxDepth(node), points(90));
  YGNodeStyleSetDepthPositionAuto(node, YGDepthEdgeBack);
  EXPECT_EQ(YGNodeStyleGetDepthPosition(node, YGDepthEdgeBack), kAuto);

  setDefaultDepthStyle(node);
  expectDefaultDepthStyle(node);
  YGNodeFree(node);
}

TEST(YogaTest, depth_style_of_a_number_that_is_not_finite_is_undefined) {
  YGNodeRef node = YGNodeNew();
  for (const float value :
       {YGUndefined,
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()}) {
    setEveryDepthStyle(node);
    YGNodeStyleSetDepth(node, value);
    YGNodeStyleSetMinDepthPercent(node, value);
    YGNodeStyleSetDepthPadding(node, YGDepthEdgeBack, value);
    YGNodeStyleSetDepthPosition(node, YGDepthEdgeFront, value);
    EXPECT_EQ(YGNodeStyleGetDepth(node), kUndefined);
    EXPECT_EQ(YGNodeStyleGetMinDepth(node), kUndefined);
    EXPECT_EQ(YGNodeStyleGetDepthPadding(node, YGDepthEdgeBack), kUndefined);
    EXPECT_EQ(YGNodeStyleGetDepthPosition(node, YGDepthEdgeFront), kUndefined);
  }
  YGNodeFree(node);
}

TEST(YogaTest, depth_edit_leaves_the_2d_tree_clean) {
  Tree tree;
  gDirtiedCalls = 0;
  for (const auto node : {tree.root, tree.row, tree.leaf}) {
    YGNodeSetDirtiedFunc(node, countDirtied);
  }
  for (const auto node : {tree.root, tree.row, tree.leaf}) {
    setEveryDepthStyle(node);
    setDefaultDepthStyle(node);
    setEveryDepthStyle(node);
  }
  for (const auto node : {tree.root, tree.row, tree.leaf}) {
    EXPECT_FALSE(YGNodeIsDirty(node));
  }
  EXPECT_EQ(gDirtiedCalls, 0);
}

TEST(YogaTest, depth_default_allocates_nothing) {
  Tree tree;
  YGNodeRef detached = YGNodeNew();
  const auto count = countAllocations([&] {
    setDefaultDepthStyle(tree.leaf);
    setDefaultDepthStyle(detached);
    YGNodeCopyStyle(detached, tree.leaf);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(detached);
}

// A node with a depth style and its ancestors hold a depth record, so a later
// edit of any of them allocates nothing.
TEST(YogaTest, depth_record_reaches_every_ancestor) {
  Tree tree;
  setEveryDepthStyle(tree.leaf);
  const auto count = countAllocations([&] {
    setDefaultDepthStyle(tree.leaf);
    setEveryDepthStyle(tree.leaf);
    setEveryDepthStyle(tree.row);
    setEveryDepthStyle(tree.root);
  });
  EXPECT_EQ(count.allocations, 0u);
}

TEST(YogaTest, depth_record_reaches_the_ancestors_of_an_attached_child) {
  for (const int how : {0, 1, 2}) {
    Tree tree;
    YGNodeRef child = YGNodeNew();
    setEveryDepthStyle(child);
    if (how == 0) {
      YGNodeInsertChild(tree.row, child, 1);
    } else if (how == 1) {
      YGNodeSwapChild(tree.row, child, 0);
      YGNodeFree(tree.leaf);
    } else {
      const YGNodeRef children[] = {tree.leaf, child};
      YGNodeSetChildren(tree.row, children, 2);
    }
    const auto count = countAllocations([&] {
      setEveryDepthStyle(tree.row);
      setEveryDepthStyle(tree.root);
    });
    EXPECT_EQ(count.allocations, 0u) << "attached the way " << how;
  }
}

TEST(YogaTest, depth_copy_style_copies_the_depth_style) {
  Tree tree;
  YGNodeRef source = YGNodeNew();
  setEveryDepthStyle(source);
  YGNodeStyleSetHeight(source, 10);

  YGNodeCopyStyle(tree.leaf, source);
  expectEveryDepthStyle(tree.leaf);
  EXPECT_FALSE(YGNodeIsDirty(tree.root)) << "only the depth style changed";

  YGNodeStyleSetHeight(source, 20);
  YGNodeCopyStyle(tree.leaf, source);
  EXPECT_TRUE(YGNodeIsDirty(tree.root)) << "the 2D style changed";

  YGNodeRef flat = YGNodeNew();
  YGNodeCopyStyle(tree.leaf, flat);
  expectDefaultDepthStyle(tree.leaf);

  YGNodeFree(source);
  YGNodeFree(flat);
}

TEST(YogaTest, depth_clone_has_its_own_depth_style) {
  YGNodeRef node = YGNodeNew();
  setEveryDepthStyle(node);
  YGNodeRef clone = YGNodeClone(node);
  expectEveryDepthStyle(clone);

  YGNodeStyleSetDepth(clone, 7);
  expectEveryDepthStyle(node);
  YGNodeStyleSetDepth(node, 9);
  EXPECT_EQ(YGNodeStyleGetDepth(clone), points(7));

  YGNodeFree(node);
  YGNodeFree(clone);
}

TEST(YogaTest, depth_reset_and_free_release_the_depth_style) {
  const auto live = liveAllocations();
  {
    YGNodeRef node = YGNodeNew();
    setEveryDepthStyle(node);
    YGNodeRef clone = YGNodeClone(node);
    YGNodeReset(node);
    expectDefaultDepthStyle(node);
    YGNodeFree(node);
    YGNodeFree(clone);
  }
  EXPECT_EQ(liveAllocations(), live);
}
