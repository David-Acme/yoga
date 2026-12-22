/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/YGNodeDepth.h>

namespace {

YGNodeRef column(float width, float height) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, width);
  YGNodeStyleSetHeight(node, height);
  return node;
}

void layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

// As YogaNode.cloneWithChildren does in the Java binding
YGNodeRef cloneWithChildren(YGNodeRef node) {
  YGNodeRef clone = YGNodeClone(node);
  for (size_t i = 0; i < YGNodeGetChildCount(clone); i++) {
    YGNodeSwapChild(clone, cloneWithChildren(YGNodeGetChild(clone, i)), i);
  }
  return clone;
}

// A root with a child that holds a leaf, laid out
struct Tree {
  YGNodeRef root = column(200, 100);
  YGNodeRef child = column(50, 40);
  YGNodeRef leaf = column(10, 10);

  Tree() {
    YGNodeInsertChild(child, leaf, 0);
    YGNodeInsertChild(root, child, 0);
    layout(root);
  }
  ~Tree() {
    YGNodeFreeRecursive(root);
  }
};

YGSize measureContext(
    YGNodeConstRef node,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  const float side = *static_cast<const float*>(YGNodeGetContext(node));
  return {side, side};
}

} // namespace

TEST(YogaTest, swap_child_lets_go_of_the_replaced_child) {
  Tree tree;
  YGNodeRef added = column(50, 40);
  YGNodeSwapChild(tree.root, added, 0);

  ASSERT_EQ(YGNodeGetOwner(tree.child), nullptr);
  EXPECT_TRUE(YGFloatIsUndefined(YGNodeLayoutGetWidth(tree.child)));
  EXPECT_TRUE(YGNodeIsDirty(tree.child));
  // So it can be given another parent
  YGNodeInsertChild(added, tree.child, 0);
}

// Run under AddressSanitizer: the replaced child must not reach its old owner
TEST(YogaTest, swap_child_replaced_child_outlives_its_owner) {
  YGNodeRef root = column(200, 100);
  YGNodeRef replaced = column(50, 40);
  YGNodeInsertChild(root, replaced, 0);
  layout(root);
  YGNodeSwapChild(root, column(50, 40), 0);
  YGNodeFreeRecursive(root);

  YGNodeStyleSetWidth(replaced, 20);
  YGNodeFree(replaced);
}

TEST(YogaTest, swap_child_leaves_a_shared_child_to_its_owner) {
  Tree tree;
  YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeSwapChild(clone, column(50, 40), 0);

  EXPECT_EQ(YGNodeGetOwner(tree.child), tree.root);
  EXPECT_EQ(YGNodeLayoutGetWidth(tree.child), 50);
  EXPECT_FALSE(YGNodeIsDirty(tree.child));
  YGNodeFreeRecursive(clone);
}

// Two swaps reorder children, with one child in both places in between
TEST(YogaTest, swap_child_keeps_the_owner_of_a_child_that_stays) {
  YGNodeRef root = column(200, 100);
  YGNodeRef first = column(50, 10);
  YGNodeRef second = column(50, 20);
  YGNodeInsertChild(root, first, 0);
  YGNodeInsertChild(root, second, 1);
  layout(root);

  YGNodeSwapChild(root, second, 0);
  YGNodeSwapChild(root, first, 1);
  EXPECT_EQ(YGNodeGetOwner(first), root);
  EXPECT_EQ(YGNodeGetOwner(second), root);
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetTop(second), 0);
  EXPECT_EQ(YGNodeLayoutGetTop(first), 20);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, swap_child_lays_out_a_different_child) {
  Tree tree;
  YGNodeRef added = column(50, 70);
  YGNodeSwapChild(tree.root, added, 0);

  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  layout(tree.root);
  EXPECT_EQ(YGNodeLayoutGetHeight(added), 70);
  YGNodeFreeRecursive(tree.child);
}

// A clean clone carries the results of what it replaces, so the cache holds
TEST(YogaTest, swap_child_of_a_clean_clone_keeps_the_cache) {
  Tree tree;
  YGNodeRef clone = cloneWithChildren(tree.root);

  EXPECT_FALSE(YGNodeIsDirty(clone));
  layout(clone);
  YGNodeRef child = YGNodeGetChild(clone, 0);
  EXPECT_NE(child, tree.child);
  EXPECT_EQ(YGNodeLayoutGetHeight(child), 40);
  EXPECT_EQ(YGNodeLayoutGetHeight(YGNodeGetChild(child, 0)), 10);
  YGNodeFreeRecursive(clone);
}

// The depth layout writes where a node reads its depth from, which 2D ignores
TEST(YogaTest, swap_child_keeps_the_cache_after_a_depth_layout) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 30);
  YGNodeCalculateLayout3D(
      tree.root, YGUndefined, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef clone = cloneWithChildren(tree.root);
  EXPECT_FALSE(YGNodeIsDirty(clone));

  // A depth style alone is no reason to lay out 2D again
  YGNodeRef deeper = cloneWithChildren(YGNodeGetChild(clone, 0));
  YGNodeStyleSetDepth(deeper, 20);
  YGNodeRef replaced = YGNodeGetChild(clone, 0);
  YGNodeSwapChild(clone, deeper, 0);
  EXPECT_FALSE(YGNodeIsDirty(clone));
  YGNodeCalculateLayout3D(
      clone, YGUndefined, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetDepth(deeper), 20);
  YGNodeFreeRecursive(replaced);
  YGNodeFreeRecursive(clone);
}

// Each of these clones is as clean as a fresh one, or looks it
TEST(YogaTest, swap_child_marks_dirty_when_the_old_results_may_not_hold) {
  static float side = 5;
  static float otherSide = 7;
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 3);

  for (const int difference : {0, 1, 2, 3, 4, 5}) {
    SCOPED_TRACE(difference);
    Tree tree;
    YGNodeRef measured = YGNodeNew();
    YGNodeSetContext(measured, &side);
    YGNodeSetMeasureFunc(measured, measureContext);
    YGNodeInsertChild(tree.child, measured, 1);
    layout(tree.root);

    YGNodeRef added = cloneWithChildren(tree.child);
    YGNodeRef grandchild = YGNodeGetChild(added, difference == 0 ? 0 : 1);
    if (difference == 0) {
      YGNodeStyleSetWidth(grandchild, 20);
    } else if (difference == 1) {
      YGNodeSetContext(grandchild, &otherSide);
    } else if (difference == 2) {
      YGNodeSetMeasureFunc(grandchild, nullptr);
    } else if (difference == 3) {
      YGNodeSetConfig(grandchild, config);
    } else if (difference == 4) {
      YGNodeSetIsReferenceBaseline(added, true);
    } else {
      YGNodeSetNodeType(grandchild, YGNodeTypeText);
    }
    YGNodeSwapChild(tree.root, added, 0);

    EXPECT_TRUE(YGNodeIsDirty(tree.root));
    YGNodeFreeRecursive(tree.child);
  }
  YGConfigFree(config);
}
