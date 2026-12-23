/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/YGNodeDepth.h>
#include <yoga/node/Node.h>

#include <array>
#include <thread>
#include <utility>
#include <vector>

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

YGSize measureOther(
    YGNodeConstRef /*node*/,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  return {1, 1};
}

int dirtiedCount = 0;

void countDirtied(YGNodeConstRef /*node*/) {
  dirtiedCount++;
}

float baseline(YGNodeConstRef /*node*/, float /*width*/, float height) {
  return height;
}

uint32_t stampOf(YGNodeConstRef node) {
  return facebook::yoga::resolveRef(node)->cloneStamp();
}

} // namespace

TEST(YogaTest, swap_child_lets_go_of_the_replaced_child) {
  Tree tree;
  YGNodeRef added = column(50, 40);
  dirtiedCount = 0;
  YGNodeSetDirtiedFunc(tree.child, countDirtied);
  YGNodeSwapChild(tree.root, added, 0);

  // As when it is removed, it is not told it is dirty
  EXPECT_EQ(dirtiedCount, 0);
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

// YGNodeInsertChild takes only a child without an owner, and YGNodeSetChildren
// rejects a repeated one, but a list can still hold a child twice: a swap puts
// in a child that the list has at another index, as above; YGNodeInsertChild
// takes a child that a copy of a list holds and whose owner was freed; and a
// copy of a list that repeats a child repeats it too. The child keeps its owner
// until the last time it leaves.
TEST(YogaTest, swap_child_keeps_the_owner_of_a_child_inserted_twice) {
  const YGNodeRef original = column(200, 100);
  const YGNodeRef child = column(50, 10);
  YGNodeInsertChild(original, child, 0);
  const YGNodeRef copy = YGNodeClone(original);
  YGNodeFree(original);
  YGNodeInsertChild(copy, child, 1);

  YGNodeSwapChild(copy, column(50, 20), 0);
  EXPECT_EQ(YGNodeGetOwner(child), copy);
  layout(copy);
  EXPECT_EQ(YGNodeLayoutGetTop(child), 20);

  const YGNodeRef first = YGNodeGetChild(copy, 0);
  YGNodeSwapChild(copy, column(50, 30), 1);
  EXPECT_EQ(YGNodeGetOwner(child), nullptr);
  EXPECT_EQ(YGNodeGetOwner(first), copy);
  YGNodeFree(child);
  YGNodeFreeRecursive(copy);
}

// A reset child is still shared by the trees that held it
TEST(YogaTest, swap_child_keeps_the_owner_of_a_reset_child_inserted_twice) {
  const YGNodeRef original = column(200, 100);
  const YGNodeRef child = column(50, 10);
  YGNodeInsertChild(original, child, 0);
  const YGNodeRef copy = YGNodeClone(original);
  YGNodeFree(original);
  YGNodeReset(child);
  YGNodeInsertChild(copy, child, 1);

  YGNodeSwapChild(copy, column(50, 20), 0);
  EXPECT_EQ(YGNodeGetOwner(child), copy);
  YGNodeFreeRecursive(copy);
}

TEST(YogaTest, swap_child_keeps_the_owner_in_a_copy_of_a_list_with_a_repeat) {
  const YGNodeRef original = column(200, 100);
  const YGNodeRef child = column(50, 10);
  const YGNodeRef replaced = column(50, 20);
  YGNodeInsertChild(original, child, 0);
  YGNodeInsertChild(original, replaced, 1);
  YGNodeSwapChild(original, child, 1);
  const YGNodeRef copy = YGNodeClone(original);
  YGNodeSwapChild(copy, child, 0);

  const YGNodeRef added = column(50, 30);
  YGNodeSwapChild(copy, added, 0);
  EXPECT_EQ(YGNodeGetOwner(child), copy);
  EXPECT_EQ(YGNodeGetOwner(added), copy);
  YGNodeFree(original);
  YGNodeFree(replaced);
  YGNodeFreeRecursive(copy);
}

// The same with a child that the copy still shares when the swap moves it
TEST(YogaTest, swap_child_keeps_the_owner_of_a_shared_child_moved_in_a_copy) {
  const YGNodeRef original = column(200, 100);
  const YGNodeRef first = column(50, 10);
  const YGNodeRef second = column(50, 20);
  YGNodeInsertChild(original, first, 0);
  YGNodeInsertChild(original, second, 1);
  const YGNodeRef copy = YGNodeClone(original);
  YGNodeSwapChild(copy, second, 0);

  YGNodeSwapChild(copy, first, 1);
  EXPECT_EQ(YGNodeGetOwner(second), copy);
  EXPECT_EQ(YGNodeGetOwner(first), copy);
  YGNodeFree(original);
  YGNodeFreeRecursive(copy);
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

TEST(YogaTest, swap_child_of_a_clean_child_with_itself_keeps_the_cache) {
  Tree tree;
  YGNodeSwapChild(tree.root, tree.child, 0);
  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  EXPECT_EQ(YGNodeGetOwner(tree.child), tree.root);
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

// Changes that dirty the clone, made below it or to it
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_changed_below) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 3);

  for (const int change : {0, 1, 2}) {
    SCOPED_TRACE(change);
    Tree tree;
    YGNodeRef added = cloneWithChildren(tree.child);
    YGNodeRef grandchild = YGNodeGetChild(added, 0);
    if (change == 0) {
      YGNodeStyleSetWidth(grandchild, 20);
    } else if (change == 1) {
      YGNodeSetConfig(grandchild, config);
    } else {
      YGNodeSetIsReferenceBaseline(added, true);
    }
    YGNodeSwapChild(tree.root, added, 0);

    EXPECT_TRUE(YGNodeIsDirty(tree.root));
    YGNodeFreeRecursive(tree.child);
  }
  YGConfigFree(config);
}

// These setters do not dirty, so the clone is as clean as its original
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_with_other_inputs) {
  static float side = 5;
  static float otherSide = 7;

  for (const int input : {0, 1, 2, 3, 4, 5}) {
    SCOPED_TRACE(input);
    YGNodeRef root = column(200, 100);
    YGNodeRef measured = YGNodeNew();
    YGNodeSetContext(measured, &side);
    YGNodeSetMeasureFunc(measured, measureContext);
    YGNodeInsertChild(root, measured, 0);
    layout(root);

    YGNodeRef added = YGNodeClone(measured);
    if (input == 0) {
      YGNodeSetContext(added, &otherSide);
    } else if (input == 1) {
      YGNodeSetMeasureFunc(added, measureOther);
    } else if (input == 2) {
      YGNodeSetBaselineFunc(added, baseline);
    } else if (input == 3) {
      YGNodeSetMinContentMeasureFunc(added, measureContext);
    } else if (input == 4) {
      YGNodeSetNodeType(added, YGNodeTypeDefault);
    } else {
      YGNodeSetAlwaysFormsContainingBlock(added, true);
    }
    YGNodeSwapChild(root, added, 0);

    EXPECT_TRUE(YGNodeIsDirty(root));
    YGNodeFree(measured);
    YGNodeFreeRecursive(root);
  }
}

// Alike in their own results and laid out together, but holding other nodes
TEST(YogaTest, swap_child_marks_dirty_for_another_node_with_equal_results) {
  YGNodeRef root = column(200, 100);
  YGNodeRef nodes[2];
  const float leafWidths[] = {10, 20};
  for (const int i : {0, 1}) {
    nodes[i] = column(50, 40);
    YGNodeStyleSetPositionType(nodes[i], YGPositionTypeAbsolute);
    YGNodeInsertChild(nodes[i], column(leafWidths[i], 10), 0);
    YGNodeInsertChild(root, nodes[i], i);
  }
  layout(root);

  YGNodeRef added = cloneWithChildren(nodes[1]);
  YGNodeSwapChild(root, added, 0);
  EXPECT_TRUE(YGNodeIsDirty(root));
  YGNodeFreeRecursive(nodes[0]);
  YGNodeFreeRecursive(root);
}

// A layout since the clone may have left other results below it
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_laid_out_on_its_own) {
  Tree tree;
  YGNodeRef added = cloneWithChildren(tree.child);
  layout(added);
  YGNodeSwapChild(tree.root, added, 0);
  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  YGNodeFreeRecursive(tree.child);
}

// A clone of a dirty node is cleaned by its own layout, not by the original's
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_changed_after_it_was_made) {
  Tree tree;
  YGNodeStyleSetWidth(tree.leaf, 20);
  YGNodeRef added = cloneWithChildren(tree.child);
  YGNodeRef leaf = YGNodeGetChild(added, 0);
  YGNodeStyleSetWidth(leaf, 30);
  YGNodeRef other = column(200, 100);
  YGNodeInsertChild(other, added, 0);
  // Lay both out again, the original by giving its parent another child
  YGNodeRef spacer = column(1, 1);
  YGNodeInsertChild(tree.root, spacer, 1);
  layout(tree.root);
  layout(other);
  YGNodeRemoveChild(tree.root, spacer);
  YGNodeFree(spacer);
  layout(tree.root);

  YGNodeSwapChild(tree.root, added, 0);
  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  YGNodeFreeRecursive(tree.child);
  YGNodeFreeRecursive(other);
}

// Both are clean copies of one node, visited by the same layout, but the copy
// was given another width there
TEST(YogaTest, swap_child_marks_dirty_for_a_copy_laid_out_to_other_results) {
  YGNodeRef root = column(200, 100);
  YGNodeRef child = YGNodeNew();
  YGNodeStyleSetHeight(child, 10);
  YGNodeInsertChild(root, child, 0);
  layout(root);
  YGNodeRef copy = YGNodeClone(child);
  YGNodeRef narrow = column(30, 40);
  YGNodeInsertChild(narrow, copy, 0);
  YGNodeInsertChild(root, narrow, 1);
  layout(root);

  YGNodeSwapChild(root, copy, 0);
  EXPECT_TRUE(YGNodeIsDirty(root));
  YGNodeFree(child);
  YGNodeFreeRecursive(narrow);
  YGNodeFreeRecursive(root);
}

// A display: contents node keeps no results, so its children's say whether a
// layout came after the clone
TEST(YogaTest, swap_child_of_a_contents_node_looks_at_its_children) {
  for (const bool relaid : {false, true}) {
    SCOPED_TRACE(relaid);
    YGNodeRef root = column(200, 100);
    YGNodeRef box = YGNodeNew();
    YGNodeStyleSetDisplay(box, YGDisplayContents);
    YGNodeRef item = YGNodeNew();
    YGNodeStyleSetHeight(item, 10);
    YGNodeInsertChild(box, item, 0);
    YGNodeInsertChild(root, box, 0);
    layout(root);

    YGNodeRef added = cloneWithChildren(box);
    if (relaid) {
      YGNodeStyleSetWidth(root, 120);
      layout(root);
    }
    YGNodeSwapChild(root, added, 0);

    EXPECT_EQ(YGNodeIsDirty(root), relaid);
    layout(root);
    EXPECT_EQ(
        YGNodeLayoutGetWidth(YGNodeGetChild(added, 0)), relaid ? 120.0f : 200.0f);
    YGNodeFreeRecursive(box);
    YGNodeFreeRecursive(root);
  }
}

// Both are cleaned by the same layout, to the same results, holding other nodes:
// a clone made before its original was first laid out, or changed after
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_that_was_dirty) {
  for (const bool cleanWhenCloned : {false, true}) {
    SCOPED_TRACE(cleanWhenCloned);
    YGNodeRef root = column(200, 100);
    YGNodeRef original = column(50, 40);
    YGNodeStyleSetPositionType(original, YGPositionTypeAbsolute);
    YGNodeInsertChild(original, column(10, 10), 0);
    YGNodeInsertChild(root, original, 0);
    if (cleanWhenCloned) {
      layout(root);
    }
    YGNodeRef added = cloneWithChildren(original);
    YGNodeStyleSetWidth(YGNodeGetChild(added, 0), 20);
    YGNodeRef holder = column(200, 100);
    YGNodeStyleSetPositionType(holder, YGPositionTypeAbsolute);
    YGNodeInsertChild(holder, added, 0);
    YGNodeInsertChild(root, holder, 1);
    layout(root);

    YGNodeSwapChild(root, added, 0);
    EXPECT_TRUE(YGNodeIsDirty(root));
    YGNodeFreeRecursive(original);
    // Which it now shares with the root
    YGNodeFreeRecursive(holder);
    YGNodeFreeRecursive(root);
  }
}

// React Native copies a node with its C++ copy constructor
TEST(YogaTest, swap_child_marks_dirty_for_a_copy_of_a_dirty_shared_child) {
  Tree tree;
  YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeStyleSetHeight(tree.child, 70);
  YGNodeRef copy = new facebook::yoga::Node(
      *facebook::yoga::resolveRef(tree.child));
  YGNodeSwapChild(clone, copy, 0);

  EXPECT_TRUE(YGNodeIsDirty(clone));
  YGNodeFreeRecursive(clone);
}

// The clone shares the items, which were never cloned
TEST(YogaTest, swap_child_of_a_shallow_clone_of_a_contents_node_keeps_the_cache) {
  YGNodeRef root = column(200, 100);
  YGNodeRef box = YGNodeNew();
  YGNodeStyleSetDisplay(box, YGDisplayContents);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetHeight(item, 10);
  YGNodeInsertChild(box, item, 0);
  YGNodeInsertChild(root, box, 0);
  layout(root);

  YGNodeRef added = YGNodeClone(box);
  YGNodeSwapChild(root, added, 0);

  EXPECT_FALSE(YGNodeIsDirty(root));
  // The clone, which the root owns, shares the item with the box
  YGNodeFree(added);
  YGNodeFreeRecursive(box);
  YGNodeFreeRecursive(root);
}

// The copy and its source are cleaned by one layout, to the same results, and
// hold other children
TEST(YogaTest, swap_child_marks_dirty_for_a_cpp_copy_of_a_dirty_node) {
  YGNodeRef root = column(200, 100);
  YGNodeRef original = column(50, 40);
  YGNodeStyleSetPositionType(original, YGPositionTypeAbsolute);
  YGNodeInsertChild(original, column(10, 10), 0);
  // Made before the original has an owner, which a C++ copy would take too
  YGNodeRef copy = new facebook::yoga::Node(
      *facebook::yoga::resolveRef(original));
  YGNodeInsertChild(root, original, 0);
  YGNodeSwapChild(copy, column(20, 10), 0);
  YGNodeRef holder = column(200, 100);
  YGNodeStyleSetPositionType(holder, YGPositionTypeAbsolute);
  YGNodeInsertChild(holder, copy, 0);
  YGNodeInsertChild(root, holder, 1);
  layout(root);

  YGNodeSwapChild(root, copy, 0);
  EXPECT_TRUE(YGNodeIsDirty(root));
  YGNodeFreeRecursive(original);
  YGNodeFreeRecursive(holder);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, swap_child_numbers_only_cloned_nodes) {
  Tree tree;
  EXPECT_EQ(stampOf(tree.child), 0u);

  YGNodeRef first = YGNodeClone(tree.child);
  EXPECT_NE(stampOf(tree.child), 0u);
  EXPECT_EQ(stampOf(first), stampOf(tree.child));
  YGNodeRef second = YGNodeClone(first);
  EXPECT_EQ(stampOf(second), stampOf(tree.child));

  YGNodeStyleSetWidth(first, 60);
  EXPECT_EQ(stampOf(first), 0u);
  // A dirty source is not numbered, nor is its copy
  YGNodeRef ofDirty = YGNodeClone(first);
  EXPECT_EQ(stampOf(first), 0u);
  EXPECT_EQ(stampOf(ofDirty), 0u);

  // Neither of those took a number
  YGNodeRef other = YGNodeClone(tree.leaf);
  EXPECT_EQ(stampOf(other), stampOf(second) + 1);
  for (YGNodeRef node : {first, second, ofDirty, other}) {
    YGNodeFree(node);
  }
}

// YGNodeClone takes a const node, which it may number on several threads at once.
// Every copy has to end with the number of the source
TEST(YogaTest, swap_child_keeps_the_cache_for_clones_made_on_two_threads) {
  constexpr size_t kCount = 500;
  YGNodeRef root = column(200, 100000);
  for (size_t i = 0; i < kCount; i++) {
    YGNodeInsertChild(root, column(50, 1), i);
  }
  layout(root);

  std::array<std::vector<YGNodeRef>, 2> copies;
  std::array<std::thread, 2> threads;
  for (size_t t = 0; t < threads.size(); t++) {
    threads[t] = std::thread([root, &made = copies[t]] {
      for (size_t i = 0; i < kCount; i++) {
        made.push_back(YGNodeClone(YGNodeGetChild(root, i)));
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }

  for (size_t i = 0; i < kCount; i++) {
    YGNodeRef original = YGNodeGetChild(root, i);
    for (const auto& made : copies) {
      EXPECT_EQ(stampOf(made[i]), stampOf(original));
    }
    YGNodeSwapChild(root, copies[0][i], i);
    YGNodeFree(original);
    YGNodeSwapChild(root, copies[1][i], i);
    YGNodeFree(copies[0][i]);
  }
  EXPECT_FALSE(YGNodeIsDirty(root));
  YGNodeFreeRecursive(root);
}

// Rounding goes on where a layout answers from its cache, so a node that only
// moved has other sizes below it, and its clone does not
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_made_before_a_move) {
  YGNodeRef root = column(100, 200);
  YGNodeRef spacer = column(100, 10);
  YGNodeRef parent = column(100, 40);
  YGNodeRef child = column(100, 20);
  YGNodeInsertChild(child, column(10, 10.3f), 0);
  YGNodeInsertChild(parent, child, 0);
  YGNodeInsertChild(root, spacer, 0);
  YGNodeInsertChild(root, parent, 1);
  layout(root);

  YGNodeRef added = cloneWithChildren(child);
  YGNodeStyleSetHeight(spacer, 10.3f);
  layout(root);
  // A number given since the layout does not renew the older ones
  YGNodeRef later = YGNodeClone(spacer);
  YGNodeSwapChild(parent, added, 0);

  EXPECT_TRUE(YGNodeIsDirty(parent));
  YGNodeFree(later);
  YGNodeFreeRecursive(child);
  YGNodeFreeRecursive(root);
}

// The layout of a cloned root clones the children it shares, and numbers them
TEST(YogaTest, swap_child_marks_dirty_for_a_clone_made_by_a_layout) {
  YGNodeRef root = column(200, 100);
  YGNodeRef child = YGNodeNew();
  YGNodeStyleSetHeight(child, 10);
  YGNodeInsertChild(root, child, 0);
  layout(root);
  YGNodeRef narrow = YGNodeClone(root);
  YGNodeStyleSetWidth(narrow, 120);
  layout(narrow);
  YGNodeRef added = YGNodeGetChild(narrow, 0);
  ASSERT_NE(added, child);

  YGNodeSwapChild(root, added, 0);
  EXPECT_TRUE(YGNodeIsDirty(root));
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(added), 200);
  YGNodeFree(child);
  YGNodeFree(narrow);
  YGNodeFreeRecursive(root);
}

// The number of a source is only good until the next layout, so a later clone
// gets another
TEST(YogaTest, swap_child_keeps_the_cache_for_a_clone_made_after_another) {
  Tree tree;
  YGNodeRef early = YGNodeClone(tree.child);
  YGNodeRef other = column(1, 1);
  layout(other);
  YGNodeRef added = cloneWithChildren(tree.child);
  EXPECT_NE(stampOf(added), stampOf(early));
  YGNodeSwapChild(tree.root, added, 0);

  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  YGNodeFree(early);
  YGNodeFree(other);
  YGNodeFreeRecursive(tree.child);
}

// A clone shares the child, which is then changed: only its owner hears of it
TEST(YogaTest, swap_child_marks_dirty_for_a_dirty_shared_child_put_in_place) {
  Tree tree;
  YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeStyleSetHeight(tree.child, 70);
  YGNodeSwapChild(clone, tree.child, 0);

  EXPECT_TRUE(YGNodeIsDirty(clone));
  // The child is the clone's now
  YGNodeRemoveChild(tree.root, tree.child);
  YGNodeFreeRecursive(clone);
}

// Two swaps can put a child that the node already owns at another index
TEST(YogaTest, swap_child_to_another_index_shares_nothing) {
  Tree tree;
  const YGNodeRef added = column(10, 10);
  YGNodeInsertChild(tree.root, added, 1);
  YGNodeSwapChild(tree.root, added, 0);

  EXPECT_FALSE(facebook::yoga::resolveRef(tree.root)->isMarkedShared());
  EXPECT_FALSE(facebook::yoga::resolveRef(added)->isMarkedShared());

  YGNodeSwapChild(tree.root, tree.child, 1);
}

// The C++ API takes a list as it is given, and a move hands it over
TEST(YogaTest, swap_child_keeps_the_owner_of_a_child_set_twice) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef twice = column(10, 10);
  const YGNodeRef other = column(10, 10);
  YGNodeInsertChild(root, twice, 0);
  YGNodeInsertChild(root, other, 1);
  const auto node = facebook::yoga::resolveRef(root);
  node->setChildren(
      {facebook::yoga::resolveRef(twice),
       facebook::yoga::resolveRef(other),
       facebook::yoga::resolveRef(twice)});
  const YGNodeRef added = column(10, 10);

  YGNodeSwapChild(root, added, 0);

  EXPECT_EQ(YGNodeGetOwner(twice), root);
  YGNodeFree(other);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, swap_child_keeps_the_owner_of_a_twice_listed_child_after_a_move) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef twice = column(10, 10);
  const YGNodeRef replaced = column(10, 10);
  YGNodeInsertChild(root, twice, 0);
  YGNodeInsertChild(root, replaced, 1);
  YGNodeSwapChild(root, twice, 1);
  facebook::yoga::Node moved{std::move(*facebook::yoga::resolveRef(root))};
  const YGNodeRef added = column(10, 10);

  YGNodeSwapChild(&moved, added, 0);

  EXPECT_EQ(YGNodeGetOwner(twice), &moved);
  YGNodeRemoveAllChildren(&moved);
  for (const YGNodeRef node : {root, twice, replaced, added}) {
    YGNodeFree(node);
  }
}
