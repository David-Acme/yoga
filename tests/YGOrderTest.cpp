/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

// Lays out a row of `count` items of width 10 whose `order` runs against
// document order, and checks where every one of them lands. With
// `withContents`, the items 5 to 7 are children of a display: contents node.
void expectReversedRow(std::size_t count, bool withContents) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef wrapper = nullptr;
  std::vector<YGNodeRef> items;
  for (std::size_t i = 0; i < count; ++i) {
    YGNodeRef item = YGNodeNew();
    YGNodeStyleSetWidth(item, 10);
    YGNodeStyleSetOrder(item, static_cast<int32_t>(count - i));
    items.push_back(item);
    YGNodeRef parent = root;
    if (withContents && i >= 5 && i < 8) {
      if (wrapper == nullptr) {
        wrapper = YGNodeNew();
        YGNodeStyleSetDisplay(wrapper, YGDisplayContents);
        YGNodeInsertChild(root, wrapper, YGNodeGetChildCount(root));
      }
      parent = wrapper;
    }
    YGNodeInsertChild(parent, item, YGNodeGetChildCount(parent));
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  for (std::size_t i = 0; i < count; ++i) {
    EXPECT_FLOAT_EQ(
        static_cast<float>(10 * (count - 1 - i)), YGNodeLayoutGetLeft(items[i]))
        << "item " << i << " of " << count;
  }
  YGNodeFreeRecursive(root);
}

} // namespace

// 16 is the most that OrderedChildren sorts in its inline array; above it, it
// sorts a copy.
TEST(YogaTest, order_places_every_child_on_both_sides_of_the_inline_capacity) {
  expectReversedRow(16, false);
  expectReversedRow(17, false);
}

TEST(YogaTest, order_places_every_child_of_a_display_contents_node) {
  expectReversedRow(16, true);
  expectReversedRow(20, true);
}

TEST(YogaTest, order_change_lays_out_again) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);

  YGNodeRef root_child0 = YGNodeNew();
  YGNodeStyleSetWidth(root_child0, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNew();
  YGNodeStyleSetWidth(root_child1, 20);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_EQ(0, YGNodeStyleGetOrder(root_child1));
  ASSERT_FLOAT_EQ(10, YGNodeLayoutGetLeft(root_child1));

  YGNodeStyleSetOrder(root_child1, 0);
  ASSERT_FALSE(YGNodeIsDirty(root));

  YGNodeStyleSetOrder(root_child1, -1);
  ASSERT_EQ(-1, YGNodeStyleGetOrder(root_child1));
  ASSERT_TRUE(YGNodeIsDirty(root));

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetLeft(root_child1));
  ASSERT_FLOAT_EQ(20, YGNodeLayoutGetLeft(root_child0));
  ASSERT_EQ(root_child0, YGNodeGetChild(root, 0));

  // YGNodeCopyStyle only copies a style that compares unequal, and these
  // differ in nothing but order
  YGNodeStyleSetWidth(root_child0, 20);
  YGNodeCopyStyle(root_child0, root_child1);
  ASSERT_EQ(-1, YGNodeStyleGetOrder(root_child0));

  YGNodeFreeRecursive(root);
}
