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
      // As YGNodeRemoveChild leaves it
      EXPECT_TRUE(YGNodeIsDirty(child));
      YGNodeFree(child);
    }
    if (count == 0) {
      YGNodeFree(other);
    }
  }
}

TEST(YogaTest, set_children_of_the_same_list_leaves_the_parent_clean) {
  const Tree tree;
  YGNodeSetChildren(tree.root, tree.children.data(), tree.children.size());

  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  tree.expectWhole();
}

TEST(YogaTest, set_children_with_clones_of_the_children_keeps_the_cache) {
  const Tree tree;
  const YGNodeRef clone = YGNodeClone(tree.root);
  std::array<YGNodeRef, 2> copies{
      YGNodeClone(tree.children[0]), YGNodeClone(tree.children[1])};
  YGNodeSetChildren(clone, copies.data(), copies.size());

  EXPECT_FALSE(YGNodeIsDirty(clone));
  YGNodeCalculateLayout3D(clone, 100, 100, YGUndefined, YGDirectionLTR);
  for (const YGNodeRef copy : copies) {
    EXPECT_EQ(YGNodeGetOwner(copy), clone);
    EXPECT_EQ(YGNodeLayoutGetWidth(copy), 100);
    EXPECT_EQ(YGNodeLayoutGetHeight(copy), 10);
  }
  EXPECT_EQ(YGNodeLayoutGetDepth(copies[1]), 3);
  tree.expectWhole();

  YGNodeFreeRecursive(clone);
}

// Dropping the originals dirties them, after they were compared
TEST(YogaTest, set_children_with_clones_of_its_own_children_keeps_the_cache) {
  const Tree tree;
  std::array<YGNodeRef, 2> copies{
      YGNodeClone(tree.children[0]), YGNodeClone(tree.children[1])};
  YGNodeSetChildren(tree.root, copies.data(), copies.size());

  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  tree.layout();
  for (size_t i = 0; i < copies.size(); i++) {
    EXPECT_EQ(YGNodeGetOwner(copies[i]), tree.root);
    EXPECT_EQ(YGNodeLayoutGetHeight(copies[i]), 10);
    EXPECT_EQ(YGNodeGetOwner(tree.children[i]), nullptr);
    EXPECT_TRUE(YGNodeIsDirty(tree.children[i]));
    YGNodeFree(tree.children[i]);
  }
}

TEST(YogaTest, set_children_dirties_the_parent_of_a_reordered_list) {
  const Tree tree;
  const std::array<YGNodeRef, 2> reversed{tree.children[1], tree.children[0]};
  YGNodeSetChildren(tree.root, reversed.data(), reversed.size());

  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetTop(tree.children[1]), 0);
  EXPECT_EQ(YGNodeLayoutGetTop(tree.children[0]), 10);
}

TEST(YogaTest, set_children_dirties_the_parent_of_a_longer_list) {
  const Tree tree;
  const std::array<YGNodeRef, 3> longer{
      tree.children[0], tree.children[1], YGNodeNew()};
  YGNodeSetChildren(tree.root, longer.data(), longer.size());

  EXPECT_TRUE(YGNodeIsDirty(tree.root));
}

TEST(YogaTest, set_children_dirties_the_parent_of_a_shorter_list) {
  const Tree tree;
  YGNodeSetChildren(tree.root, tree.children.data(), 1);

  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  YGNodeFree(tree.children[1]);
}

// Another tree still writes the children that a clone holds, so the clone can
// hold a changed child without being dirty itself
TEST(YogaTest, set_children_dirties_the_parent_of_a_changed_child) {
  const Tree tree;
  const YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeStyleSetHeight(tree.children[0], 20);
  YGNodeSetChildren(clone, tree.children.data(), tree.children.size());

  EXPECT_TRUE(YGNodeIsDirty(clone));
  YGNodeFree(clone);
  // Given back, so that the tree frees them
  for (size_t i = 0; i < tree.children.size(); i++) {
    YGNodeSwapChild(tree.root, tree.children[i], i);
  }
}

TEST(YogaTest, set_children_dirties_the_parent_of_a_clone_kept_over_a_layout) {
  const Tree tree;
  const YGNodeRef clone = YGNodeClone(tree.root);
  std::array<YGNodeRef, 2> copies{
      YGNodeClone(tree.children[0]), YGNodeClone(tree.children[1])};
  tree.layout();
  YGNodeSetChildren(clone, copies.data(), copies.size());

  EXPECT_TRUE(YGNodeIsDirty(clone));
  YGNodeFreeRecursive(clone);
}
