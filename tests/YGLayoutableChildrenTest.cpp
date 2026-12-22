/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>
#include <cstdio>
#include <new>

#include "util/AllocationCounter.h"

TEST(YogaTest, layoutable_children_single_contents_node) {
  YGNodeRef root = YGNodeNew();

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeRef root_child1 = YGNodeNew();
  YGNodeRef root_child2 = YGNodeNew();

  YGNodeRef root_grandchild0 = YGNodeNew();
  YGNodeRef root_grandchild1 = YGNodeNew();

  YGNodeInsertChild(root, root_child0, 0);
  YGNodeInsertChild(root, root_child1, 1);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeInsertChild(root_child1, root_grandchild0, 0);
  YGNodeInsertChild(root_child1, root_grandchild1, 1);

  YGNodeStyleSetDisplay(root_child1, YGDisplayContents);

  std::vector<facebook::yoga::Node*> order = {
      facebook::yoga::resolveRef(root_child0),
      facebook::yoga::resolveRef(root_grandchild0),
      facebook::yoga::resolveRef(root_grandchild1),
      facebook::yoga::resolveRef(root_child2),
  };
  auto correctOrderIt = order.begin();

  for (auto node : facebook::yoga::resolveRef(root)->getLayoutChildren()) {
    ASSERT_EQ(node, *correctOrderIt);
    correctOrderIt++;
  }

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, layoutable_children_multiple_contents_nodes) {
  YGNodeRef root = YGNodeNew();

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeRef root_child1 = YGNodeNew();
  YGNodeRef root_child2 = YGNodeNew();

  YGNodeRef root_grandchild0 = YGNodeNew();
  YGNodeRef root_grandchild1 = YGNodeNew();
  YGNodeRef root_grandchild2 = YGNodeNew();
  YGNodeRef root_grandchild3 = YGNodeNew();
  YGNodeRef root_grandchild4 = YGNodeNew();
  YGNodeRef root_grandchild5 = YGNodeNew();

  YGNodeInsertChild(root, root_child0, 0);
  YGNodeInsertChild(root, root_child1, 1);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeInsertChild(root_child0, root_grandchild0, 0);
  YGNodeInsertChild(root_child0, root_grandchild1, 1);
  YGNodeInsertChild(root_child1, root_grandchild2, 0);
  YGNodeInsertChild(root_child1, root_grandchild3, 1);
  YGNodeInsertChild(root_child2, root_grandchild4, 0);
  YGNodeInsertChild(root_child2, root_grandchild5, 1);

  YGNodeStyleSetDisplay(root_child0, YGDisplayContents);
  YGNodeStyleSetDisplay(root_child1, YGDisplayContents);
  YGNodeStyleSetDisplay(root_child2, YGDisplayContents);

  std::vector<facebook::yoga::Node*> order = {
      facebook::yoga::resolveRef(root_grandchild0),
      facebook::yoga::resolveRef(root_grandchild1),
      facebook::yoga::resolveRef(root_grandchild2),
      facebook::yoga::resolveRef(root_grandchild3),
      facebook::yoga::resolveRef(root_grandchild4),
      facebook::yoga::resolveRef(root_grandchild5),
  };
  auto correctOrderIt = order.begin();

  for (auto node : facebook::yoga::resolveRef(root)->getLayoutChildren()) {
    ASSERT_EQ(node, *correctOrderIt);
    correctOrderIt++;
  }

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, layoutable_children_nested_contents_nodes) {
  YGNodeRef root = YGNodeNew();

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeRef root_child1 = YGNodeNew();
  YGNodeRef root_child2 = YGNodeNew();

  YGNodeRef root_grandchild0 = YGNodeNew();
  YGNodeRef root_grandchild1 = YGNodeNew();

  YGNodeRef root_great_grandchild0 = YGNodeNew();
  YGNodeRef root_great_grandchild1 = YGNodeNew();

  YGNodeInsertChild(root, root_child0, 0);
  YGNodeInsertChild(root, root_child1, 1);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeInsertChild(root_child1, root_grandchild0, 0);
  YGNodeInsertChild(root_child1, root_grandchild1, 1);

  YGNodeInsertChild(root_grandchild1, root_great_grandchild0, 0);
  YGNodeInsertChild(root_grandchild1, root_great_grandchild1, 1);

  YGNodeStyleSetDisplay(root_child1, YGDisplayContents);
  YGNodeStyleSetDisplay(root_grandchild1, YGDisplayContents);

  std::vector<facebook::yoga::Node*> order = {
      facebook::yoga::resolveRef(root_child0),
      facebook::yoga::resolveRef(root_grandchild0),
      facebook::yoga::resolveRef(root_great_grandchild0),
      facebook::yoga::resolveRef(root_great_grandchild1),
      facebook::yoga::resolveRef(root_child2),
  };
  auto correctOrderIt = order.begin();

  for (auto node : facebook::yoga::resolveRef(root)->getLayoutChildren()) {
    ASSERT_EQ(node, *correctOrderIt);
    correctOrderIt++;
  }

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, layoutable_children_contents_leaf_node) {
  YGNodeRef root = YGNodeNew();

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeRef root_child1 = YGNodeNew();
  YGNodeRef root_child2 = YGNodeNew();

  YGNodeInsertChild(root, root_child0, 0);
  YGNodeInsertChild(root, root_child1, 1);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeStyleSetDisplay(root_child1, YGDisplayContents);

  std::vector<facebook::yoga::Node*> order = {
      facebook::yoga::resolveRef(root_child0),
      facebook::yoga::resolveRef(root_child2),
  };
  auto correctOrderIt = order.begin();

  for (auto node : facebook::yoga::resolveRef(root)->getLayoutChildren()) {
    ASSERT_EQ(node, *correctOrderIt);
    correctOrderIt++;
  }

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, layoutable_children_contents_root_node) {
  YGNodeRef root = YGNodeNew();

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeRef root_child1 = YGNodeNew();
  YGNodeRef root_child2 = YGNodeNew();

  YGNodeInsertChild(root, root_child0, 0);
  YGNodeInsertChild(root, root_child1, 1);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeStyleSetDisplay(root, YGDisplayContents);

  std::vector<facebook::yoga::Node*> order = {
      facebook::yoga::resolveRef(root_child0),
      facebook::yoga::resolveRef(root_child1),
      facebook::yoga::resolveRef(root_child2),
  };
  auto correctOrderIt = order.begin();

  for (auto node : facebook::yoga::resolveRef(root)->getLayoutChildren()) {
    ASSERT_EQ(node, *correctOrderIt);
    correctOrderIt++;
  }

  YGNodeFreeRecursive(root);
}

// A copied or assigned iterator inside nested display: contents subtrees keeps
// its own way back up, so each one finishes the walk on its own.
TEST(YogaTest, layoutable_children_iterator_copies_walk_independently) {
  // [A (contents: B (contents: c, d), e), f]
  YGNodeRef root = YGNodeNew();
  YGNodeRef a = YGNodeNew();
  YGNodeRef b = YGNodeNew();
  YGNodeRef c = YGNodeNew();
  YGNodeRef d = YGNodeNew();
  YGNodeRef e = YGNodeNew();
  YGNodeRef f = YGNodeNew();
  YGNodeStyleSetDisplay(a, YGDisplayContents);
  YGNodeStyleSetDisplay(b, YGDisplayContents);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(root, f, 1);
  YGNodeInsertChild(a, b, 0);
  YGNodeInsertChild(a, e, 1);
  YGNodeInsertChild(b, c, 0);
  YGNodeInsertChild(b, d, 1);

  const auto children = facebook::yoga::resolveRef(root)->getLayoutChildren();
  const auto rest = [&children](auto iterator) {
    std::vector<facebook::yoga::Node*> nodes;
    for (; iterator != children.end(); ++iterator) {
      nodes.push_back(*iterator);
    }
    return nodes;
  };
  const std::vector<facebook::yoga::Node*> fromC = {
      facebook::yoga::resolveRef(c),
      facebook::yoga::resolveRef(d),
      facebook::yoga::resolveRef(e),
      facebook::yoga::resolveRef(f),
  };

  auto first = children.begin();
  auto copy = first;
  EXPECT_EQ(rest(first++), fromC);
  EXPECT_EQ(rest(copy), fromC);

  auto assigned = children.end();
  assigned = copy;
  EXPECT_EQ(rest(std::move(copy)), fromC);
  EXPECT_EQ(rest(assigned), fromC);

  // Replacing an iterator that is still inside a subtree releases its way back
  // up, which the sanitizer job checks
  assigned = children.end();
  EXPECT_TRUE(assigned == children.end());

  YGNodeFreeRecursive(root);
}

// Copying an iterator copies its way back up, one allocation for each display:
// contents node it is inside. When one of them fails, the earlier ones are
// freed.
TEST(YogaTest, layoutable_children_iterator_copy_that_runs_out_of_memory) {
  // [A (contents: B (contents: c))]
  YGNodeRef root = YGNodeNew();
  YGNodeRef a = YGNodeNew();
  YGNodeRef b = YGNodeNew();
  YGNodeRef c = YGNodeNew();
  YGNodeStyleSetDisplay(a, YGDisplayContents);
  YGNodeStyleSetDisplay(b, YGDisplayContents);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(a, b, 0);
  YGNodeInsertChild(b, c, 0);

  const auto children = facebook::yoga::resolveRef(root)->getLayoutChildren();
  const auto atC = children.begin();
  bool threw = false;
  const auto count = facebook::yoga::test::countAllocations([&] {
    facebook::yoga::test::failAllocationAfter(1);
    try {
      const auto copy = atC;
    } catch (const std::bad_alloc&) {
      threw = true;
    }
  });
  EXPECT_TRUE(threw);
  EXPECT_EQ(count.allocations, 1);
  EXPECT_EQ(facebook::yoga::test::liveAllocations(count), 0);

  YGNodeFreeRecursive(root);
}
