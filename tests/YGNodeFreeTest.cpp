/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>

#include "util/TestUtil.h"

#include <cstddef>
#include <utility>
#include <vector>

using facebook::yoga::Event;
using facebook::yoga::test::ScopedEventSubscription;

namespace {

std::vector<YGNodeConstRef> freedBy(YGNodeRef root) {
  std::vector<YGNodeConstRef> freed;
  const ScopedEventSubscription subscription{
      [&](YGNodeConstRef node, Event::Type type, Event::Data /*data*/) {
        if (type == Event::NodeDeallocation) {
          freed.push_back(node);
        }
      }};
  YGNodeFreeRecursive(root);
  return freed;
}

std::vector<std::pair<YGNodeConstRef, size_t>> gDirtied;

void recordDirtied(YGNodeConstRef node) {
  gDirtied.emplace_back(node, YGNodeGetChildCount(node));
}

} // namespace

// Document order, each child with its subtree before the next one. A child that
// another node owns is left alone
TEST(YogaTest, free_recursive_frees_in_document_order) {
  const YGNodeRef original = YGNodeNew();
  const YGNodeRef shared = YGNodeNew();
  YGNodeInsertChild(original, shared, 0);
  const YGNodeRef root = YGNodeClone(original);
  const YGNodeRef first = YGNodeNew();
  const YGNodeRef below = YGNodeNew();
  const YGNodeRef last = YGNodeNew();
  YGNodeInsertChild(first, below, 0);
  YGNodeInsertChild(root, first, 0);
  YGNodeInsertChild(root, last, 2);

  const std::vector<YGNodeConstRef> expected{below, first, last, root};
  EXPECT_EQ(freedBy(root), expected);
  EXPECT_EQ(YGNodeGetOwner(shared), original);
  YGNodeFreeRecursive(original);
}

// The first child is removed as any child is, so the dirtied functions run with
// the rest of the list still in place
TEST(YogaTest, free_recursive_runs_dirtied_after_the_first_removal) {
  const YGNodeRef outer = YGNodeNew();
  const YGNodeRef root = YGNodeNew();
  YGNodeInsertChild(outer, root, 0);
  YGNodeInsertChild(root, YGNodeNew(), 0);
  YGNodeInsertChild(root, YGNodeNew(), 1);
  YGNodeCalculateLayout(outer, 100, 100, YGDirectionLTR);
  YGNodeSetDirtiedFunc(outer, recordDirtied);
  YGNodeSetDirtiedFunc(root, recordDirtied);
  gDirtied.clear();

  YGNodeFreeRecursive(root);

  const std::vector<std::pair<YGNodeConstRef, size_t>> expected{
      {root, 1}, {outer, 1}};
  EXPECT_EQ(gDirtied, expected);
  YGNodeFree(outer);
}

// A swap can list a child twice, and only the address sanitizer sees a second
// read of a freed one
TEST(YogaTest, free_recursive_frees_a_child_listed_twice_once) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef twice = YGNodeNew();
  const YGNodeRef replaced = YGNodeNew();
  YGNodeInsertChild(root, twice, 0);
  YGNodeInsertChild(root, replaced, 1);
  YGNodeSwapChild(root, twice, 1);
  YGNodeFree(replaced);

  const std::vector<YGNodeConstRef> expected{twice, root};
  EXPECT_EQ(freedBy(root), expected);
}

TEST(YogaTest, free_recursive_frees_a_later_child_listed_twice_once) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef first = YGNodeNew();
  const YGNodeRef twice = YGNodeNew();
  const YGNodeRef replaced = YGNodeNew();
  YGNodeInsertChild(root, first, 0);
  YGNodeInsertChild(root, twice, 1);
  YGNodeInsertChild(root, replaced, 2);
  YGNodeSwapChild(root, twice, 2);
  YGNodeFree(replaced);

  const std::vector<YGNodeConstRef> expected{first, twice, root};
  EXPECT_EQ(freedBy(root), expected);
}

// The count only picks how the children are walked, so no layout shows it
TEST(YogaTest, remove_child_from_the_back_uncounts_a_contents_child) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef contents = YGNodeNew();
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeInsertChild(root, YGNodeNew(), 0);
  YGNodeInsertChild(root, contents, 1);

  YGNodeRemoveChild(root, contents);

  EXPECT_FALSE(facebook::yoga::resolveRef(root)->hasContentsChildren());
  YGNodeFree(contents);
  YGNodeFreeRecursive(root);
}

// The engine does not call Node::replaceChild by node, a C++ host can
TEST(
    YogaTest,
    remove_child_takes_the_first_place_of_a_child_put_twice_by_replace) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef twice = YGNodeNew();
  const YGNodeRef between = YGNodeNew();
  const YGNodeRef replaced = YGNodeNew();
  YGNodeInsertChild(root, twice, 0);
  YGNodeInsertChild(root, between, 1);
  YGNodeInsertChild(root, replaced, 2);
  facebook::yoga::resolveRef(root)->replaceChild(
      facebook::yoga::resolveRef(replaced), facebook::yoga::resolveRef(twice));

  YGNodeRemoveChild(root, twice);

  ASSERT_EQ(YGNodeGetChildCount(root), 2);
  EXPECT_EQ(YGNodeGetChild(root, 0), between);
  EXPECT_EQ(YGNodeGetChild(root, 1), twice);
  YGNodeRemoveChild(root, twice);
  YGNodeFree(twice);
  YGNodeFree(replaced);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, remove_child_takes_the_first_place_of_a_child_listed_twice) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef twice = YGNodeNew();
  const YGNodeRef between = YGNodeNew();
  const YGNodeRef replaced = YGNodeNew();
  YGNodeInsertChild(root, twice, 0);
  YGNodeInsertChild(root, between, 1);
  YGNodeInsertChild(root, replaced, 2);
  YGNodeSwapChild(root, twice, 2);

  YGNodeRemoveChild(root, twice);

  ASSERT_EQ(YGNodeGetChildCount(root), 2);
  EXPECT_EQ(YGNodeGetChild(root, 0), between);
  EXPECT_EQ(YGNodeGetChild(root, 1), twice);
  YGNodeRemoveChild(root, twice);
  YGNodeFree(twice);
  YGNodeFree(replaced);
  YGNodeFreeRecursive(root);
}
