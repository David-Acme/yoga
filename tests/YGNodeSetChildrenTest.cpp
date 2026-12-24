/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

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

// Each node once, as listed, all owned and laid out
void expectChildren(const Tree& tree, const std::vector<YGNodeRef>& expected) {
  ASSERT_EQ(YGNodeGetChildCount(tree.root), expected.size());
  tree.layout();
  for (size_t i = 0; i < expected.size(); i++) {
    EXPECT_EQ(YGNodeGetChild(tree.root, i), expected[i]);
    EXPECT_EQ(YGNodeGetOwner(expected[i]), tree.root);
  }
}

TEST(YogaTest, set_children_rejects_a_child_of_its_own_listed_twice) {
  const Tree tree;
  const auto [first, second] = tree.children;
  const std::array<YGNodeRef, 3> list{second, second, first};

  EXPECT_THROW(
      YGNodeSetChildren(tree.root, list.data(), list.size()), std::logic_error);
  expectChildren(tree, {second, first});
}

TEST(YogaTest, set_children_rejects_a_new_child_listed_twice) {
  const Tree tree;
  const auto [first, second] = tree.children;
  const YGNodeRef added = YGNodeNew();
  const std::array<YGNodeRef, 4> list{first, added, second, added};

  EXPECT_THROW(
      YGNodeSetChildren(tree.root, list.data(), list.size()), std::logic_error);
  expectChildren(tree, {first, added, second});
}

TEST(YogaTest, set_children_rejects_a_child_listed_twice_on_an_empty_node) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef first = YGNodeNew();
  const YGNodeRef second = YGNodeNew();
  const std::array<YGNodeRef, 3> list{first, second, first};

  EXPECT_THROW(
      YGNodeSetChildren(root, list.data(), list.size()), std::logic_error);
  ASSERT_EQ(YGNodeGetChildCount(root), 2);
  EXPECT_EQ(YGNodeGetChild(root, 0), first);
  EXPECT_EQ(YGNodeGetChild(root, 1), second);
  EXPECT_EQ(YGNodeGetOwner(first), root);
  EXPECT_EQ(YGNodeGetOwner(second), root);
  YGNodeFreeRecursive(root);
}

// A node another tree may still hold is shared with it, owner or not
TEST(YogaTest, set_children_shares_an_empty_node_with_the_holder_of_a_child) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef child = YGNodeNew();
  facebook::yoga::resolveRef(child)->markShared();
  YGNodeSetChildren(root, &child, 1);

  EXPECT_TRUE(facebook::yoga::resolveRef(root)->isMarkedShared());
  YGNodeFreeRecursive(root);
}

// What the dropped children were held by is read before the new ones join
TEST(YogaTest, set_children_shares_no_dropped_child_because_of_a_new_one) {
  const Tree tree;
  const YGNodeRef other = YGNodeNew();
  const YGNodeRef borrowed = YGNodeNew();
  YGNodeInsertChild(other, borrowed, 0);
  YGNodeSetChildren(tree.root, &borrowed, 1);

  EXPECT_FALSE(
      facebook::yoga::resolveRef(tree.children[0])->isMarkedShared());
  YGNodeRemoveAllChildren(tree.root);
  YGNodeFree(tree.children[0]);
  YGNodeFree(tree.children[1]);
  YGNodeFree(other);
  YGNodeFree(borrowed);
}

// Two swaps can leave a node twice for a moment
TEST(YogaTest, set_children_rejects_the_list_two_swaps_left) {
  const Tree tree;
  const auto [first, second] = tree.children;
  YGNodeSwapChild(tree.root, first, 1);
  tree.layout();
  const std::array<YGNodeRef, 2> list{first, first};

  EXPECT_THROW(
      YGNodeSetChildren(tree.root, list.data(), list.size()), std::logic_error);
  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  expectChildren(tree, {first});
  YGNodeFree(second);
}

TEST(YogaTest, set_children_shows_every_owner_to_a_dirtied_function) {
  const Tree tree;
  static int calls = 0;
  calls = 0;
  YGNodeSetDirtiedFunc(tree.root, [](YGNodeConstRef node) {
    calls++;
    auto* const root = const_cast<YGNodeRef>(node);
    for (size_t i = 0; i < YGNodeGetChildCount(root); i++) {
      EXPECT_EQ(YGNodeGetOwner(YGNodeGetChild(root, i)), root);
    }
  });
  const std::array<YGNodeRef, 2> reversed{tree.children[1], tree.children[0]};
  YGNodeSetChildren(tree.root, reversed.data(), reversed.size());

  EXPECT_EQ(calls, 1);
}

// A child without a depth style reads its z from its owner's last layout
TEST(YogaTest, set_children_keeps_the_depth_of_the_children_it_keeps) {
  const Tree tree;
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeBack, 2);
  tree.layout();
  ASSERT_EQ(YGNodeLayoutGetZ(tree.children[0]), 2);

  const std::array<YGNodeRef, 2> reversed{tree.children[1], tree.children[0]};
  YGNodeSetChildren(tree.root, reversed.data(), reversed.size());

  EXPECT_EQ(YGNodeLayoutGetZ(tree.children[0]), 2);
}

// The owner needs a depth record when any child has one, not only the last
TEST(YogaTest, set_children_records_the_depth_of_a_child_before_a_flat_one) {
  const YGNodeRef owner = YGNodeNew();
  const std::array<YGNodeRef, 2> children{YGNodeNew(), YGNodeNew()};
  YGNodeStyleSetDepth(children[0], 3);

  YGNodeSetChildren(owner, children.data(), children.size());
  YGNodeCalculateLayout3D(owner, 100, 100, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(YGNodeLayoutGetDepth(children[0]), 3);
  YGNodeFreeRecursive(owner);
}

// A clone still says that it reads its z from its owner and has none, so the
// owner it is given must make it forget that before it lays out
TEST(YogaTest, set_children_forgets_the_depth_a_clone_read) {
  const Tree tree;
  const YGNodeRef owner = YGNodeNew();
  YGNodeStyleSetDepthPadding(owner, YGDepthEdgeBack, 5);
  YGNodeCalculateLayout3D(owner, 100, 100, YGUndefined, YGDirectionLTR);
  const YGNodeRef clone = YGNodeClone(tree.children[0]);

  YGNodeSetChildren(owner, &clone, 1);

  EXPECT_EQ(YGNodeLayoutGetZ(clone), 0);
  YGNodeFreeRecursive(owner);
}

// A display: contents child hands its own children to the owner's layout
TEST(YogaTest, set_children_lays_out_the_children_of_a_contents_child) {
  const YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  const YGNodeRef contents = YGNodeNew();
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  const YGNodeRef item = YGNodeNew();
  YGNodeStyleSetHeight(item, 10);
  YGNodeInsertChild(contents, item, 0);

  YGNodeSetChildren(root, &contents, 1);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_EQ(YGNodeLayoutGetHeight(root), 10);
  EXPECT_EQ(YGNodeLayoutGetWidth(item), 100);
  YGNodeFreeRecursive(root);
}

// A copy made while a call keeps the node is not left with the mark, which a
// later call on that owner would take for its own
TEST(YogaTest, set_children_mark_stays_out_of_readers_and_copies) {
  facebook::yoga::Node owner;
  auto* const self = &owner;
  facebook::yoga::Node child;
  child.storeOwner(
      reinterpret_cast<facebook::yoga::Node*>(
          reinterpret_cast<uintptr_t>(self) | 1U));

  const facebook::yoga::Node copy{child};

  EXPECT_EQ(child.getOwner(), self);
  EXPECT_TRUE(copy.isOwnedBy(self));
}

// The C++ Node::setChildren changes the list alone, so a child that left it
// that way still names the node as its owner. It is not listed twice
TEST(YogaTest, set_children_takes_back_a_child_the_cpp_list_let_go) {
  const Tree tree;
  facebook::yoga::resolveRef(tree.root)->setChildren({});
  YGNodeSetChildren(tree.root, tree.children.data(), tree.children.size());

  expectChildren(tree, {tree.children[0], tree.children[1]});
}

// So a list on an empty node can hold new children and owned ones, and only the
// second kind may show the owner once
TEST(YogaTest, set_children_tells_a_child_let_go_from_one_listed_twice) {
  const Tree tree;
  const auto [first, second] = tree.children;
  facebook::yoga::resolveRef(tree.root)->setChildren({});
  const YGNodeRef added = YGNodeNew();
  const std::array<YGNodeRef, 4> list{added, first, second, added};

  EXPECT_THROW(
      YGNodeSetChildren(tree.root, list.data(), list.size()), std::logic_error);
  expectChildren(tree, {added, first, second});
}
