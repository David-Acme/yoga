/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>

namespace {

// A root 100 wide holding two children 10 high, the second with a depth
struct Tree {
  YGNodeRef root = YGNodeNew();
  std::array<YGNodeRef, 2> children{YGNodeNew(), YGNodeNew()};

  Tree() {
    YGNodeStyleSetWidth(root, 100);
    for (size_t i = 0; i < children.size(); i++) {
      YGNodeStyleSetHeight(children[i], 10);
      YGNodeInsertChild(root, children[i], i);
    }
    YGNodeStyleSetDepth(children[1], 3);
    layout();
  }

  ~Tree() {
    YGNodeFreeRecursive(root);
  }

  Tree(const Tree&) = delete;
  Tree& operator=(const Tree&) = delete;

  void layout() const {
    YGNodeCalculateLayout3D(root, 100, 100, YGUndefined, YGDirectionLTR);
  }

  void expectWhole() const {
    for (const YGNodeRef child : children) {
      EXPECT_EQ(YGNodeGetOwner(child), root);
      EXPECT_EQ(YGNodeLayoutGetWidth(child), 100);
      EXPECT_EQ(YGNodeLayoutGetHeight(child), 10);
    }
    EXPECT_EQ(YGNodeLayoutGetDepth(children[1]), 3);
  }
};

} // namespace

TEST(YogaTest, set_children_of_a_clone_leaves_the_children_it_drops) {
  for (const size_t count : {0, 1}) {
    SCOPED_TRACE(count);
    const Tree tree;
    const YGNodeRef clone = YGNodeClone(tree.root);
    YGNodeRef other = YGNodeNew();
    YGNodeSetChildren(clone, &other, count);

    tree.expectWhole();
    // The tree is clean, so its next layout would not restore them
    tree.layout();
    tree.expectWhole();

    YGNodeFree(clone);
    YGNodeFree(other);
  }
}

TEST(YogaTest, set_children_of_a_clone_takes_only_the_children_it_keeps) {
  const Tree tree;
  const YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeSetChildren(clone, &tree.children[0], 1);

  EXPECT_EQ(YGNodeGetOwner(tree.children[0]), clone);
  EXPECT_EQ(YGNodeGetOwner(tree.children[1]), tree.root);
  EXPECT_EQ(YGNodeLayoutGetHeight(tree.children[1]), 10);
  EXPECT_EQ(YGNodeLayoutGetDepth(tree.children[1]), 3);

  YGNodeFree(clone);
  // Given back, so that the tree frees it
  YGNodeSwapChild(tree.root, tree.children[0], 0);
}

TEST(YogaTest, set_children_resets_the_children_it_owns) {
  for (const size_t count : {0, 1}) {
    SCOPED_TRACE(count);
    const Tree tree;
    YGNodeRef other = YGNodeNew();
    YGNodeSetChildren(tree.root, &other, count);

    for (const YGNodeRef child : tree.children) {
      EXPECT_EQ(YGNodeGetOwner(child), nullptr);
      EXPECT_TRUE(YGFloatIsUndefined(YGNodeLayoutGetHeight(child)));
      YGNodeFree(child);
    }
    if (count == 0) {
      YGNodeFree(other);
    }
  }
}
