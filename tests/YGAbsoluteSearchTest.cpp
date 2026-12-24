/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// A containing block looks for its absolute boxes through the static nodes
// below it, which remember that a search found none. After each layout, what
// they remember is compared with a direct search, and each box with that of the
// same tree built new.

#include <gtest/gtest.h>

#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

#include <array>
#include <random>
#include <vector>

namespace facebook::yoga {
namespace {

using Boxes = std::vector<std::array<float, 4>>;

YGNodeRef add(YGNodeRef owner, YGNodeRef child) {
  YGNodeInsertChild(owner, child, YGNodeGetChildCount(owner));
  return child;
}

YGNodeRef newBox(YGPositionType type, float padding = 0) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetPositionType(node, type);
  YGNodeStyleSetPadding(node, YGEdgeAll, padding);
  return node;
}

YGNodeRef newStatic() {
  return newBox(YGPositionTypeStatic, 3);
}

// At 1, 2 of its containing block
YGNodeRef newAbsolute() {
  YGNodeRef node = newBox(YGPositionTypeAbsolute);
  YGNodeStyleSetWidth(node, 5);
  YGNodeStyleSetHeight(node, 5);
  YGNodeStyleSetPosition(node, YGEdgeLeft, 1);
  YGNodeStyleSetPosition(node, YGEdgeTop, 2);
  return node;
}

bool holdsAbsolute(const Node* node) {
  for (const Node* child : node->getLayoutChildren()) {
    if (child->style().display() == Display::None) {
      continue;
    }
    if (child->style().positionType() == PositionType::Absolute ||
        (child->style().positionType() == PositionType::Static &&
         !child->alwaysFormsContainingBlock() && holdsAbsolute(child))) {
      return true;
    }
  }
  return false;
}

// How many nodes remember that they hold no absolute box, all of them rightly
int checkRemembered(const Node* node) {
  int count = 0;
  if (node->hasNoAbsoluteBelow()) {
    EXPECT_FALSE(holdsAbsolute(node));
    count++;
  }
  for (const Node* child : node->getChildren()) {
    count += checkRemembered(child);
  }
  return count;
}

YGNodeRef copyOf(YGNodeConstRef node) {
  YGNodeRef copy = YGNodeNewWithConfig(YGNodeGetConfig(
      const_cast<YGNodeRef>(node))); // NOLINT: the getter takes no const
  YGNodeCopyStyle(copy, node);
  YGNodeSetAlwaysFormsContainingBlock(
      copy, YGNodeGetAlwaysFormsContainingBlock(node));
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    add(copy, copyOf(YGNodeGetChild(const_cast<YGNodeRef>(node), i)));
  }
  return copy;
}

void appendBoxes(YGNodeRef node, Boxes& boxes) {
  boxes.push_back(
      {YGNodeLayoutGetLeft(node),
       YGNodeLayoutGetTop(node),
       YGNodeLayoutGetWidth(node),
       YGNodeLayoutGetHeight(node)});
  if (YGNodeStyleGetDisplay(node) == YGDisplayNone) {
    return;
  }
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    appendBoxes(YGNodeGetChild(node, i), boxes);
  }
}

Boxes boxesOf(YGNodeRef root) {
  Boxes boxes;
  appendBoxes(root, boxes);
  return boxes;
}

// Lays the tree out and returns how many nodes remember a search
int layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, 100, YGUndefined, YGDirectionLTR);
  YGNodeRef fresh = copyOf(root);
  YGNodeCalculateLayout(fresh, 100, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(boxesOf(fresh), boxesOf(root));
  YGNodeFreeRecursive(fresh);
  return checkRemembered(resolveRef(root));
}

// The left edge of a node from that of a node above it
float leftFrom(YGNodeRef above, YGNodeRef node) {
  float left = 0;
  for (; node != above; node = YGNodeGetOwner(node)) {
    left += YGNodeLayoutGetLeft(node);
  }
  return left;
}

int clones = 0;

YGNodeRef countClone(YGNodeConstRef node, YGNodeConstRef, size_t) {
  clones++;
  return YGNodeClone(node);
}

struct AbsoluteSearchTest : testing::Test {
  // root > outer > middle > inner > leaf, all static but the root. The root has
  // another child, for changes that leave the path clean
  YGNodeRef root = newBox(YGPositionTypeRelative);
  YGNodeRef outer = add(root, newStatic());
  YGNodeRef middle = add(outer, newStatic());
  YGNodeRef inner = add(middle, newStatic());
  YGNodeRef leaf = add(inner, newStatic());
  YGNodeRef other = add(root, newStatic());

  void SetUp() override {
    ASSERT_EQ(5, layout(root));
  }

  void TearDown() override {
    YGNodeFreeRecursive(root);
  }

  // Makes the root lay out while the path stays clean
  void changeOther() {
    YGNodeStyleSetHeight(
        other, YGNodeStyleGetHeight(other).value == 7.0f ? 8.0f : 7.0f);
  }
};

TEST_F(AbsoluteSearchTest, position_type_of_a_deep_node) {
  YGNodeStyleSetPositionType(leaf, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(leaf, YGEdgeLeft, 1);
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, leaf));

  // Found again while the path to it stays clean
  YGNodeStyleSetWidth(root, 50);
  YGNodeStyleSetPosition(leaf, YGEdgeLeft, YGUndefined);
  YGNodeStyleSetPosition(leaf, YGEdgeRight, 1);
  EXPECT_EQ(1, layout(root));
  YGNodeStyleSetWidth(root, 80);
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(80 - 1 - YGNodeLayoutGetWidth(leaf), leftFrom(root, leaf));

  YGNodeStyleSetPositionType(leaf, YGPositionTypeStatic);
  EXPECT_EQ(5, layout(root));
}

TEST_F(AbsoluteSearchTest, inserted_and_removed) {
  YGNodeRef box = add(inner, newAbsolute());
  EXPECT_EQ(2, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));

  YGNodeRemoveChild(inner, box);
  EXPECT_EQ(5, layout(root));
  YGNodeFree(box);
}

TEST_F(AbsoluteSearchTest, swapped_in) {
  YGNodeRef box = newAbsolute();
  YGNodeSwapChild(inner, box, 0);
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));

  YGNodeSwapChild(inner, leaf, 0);
  EXPECT_EQ(5, layout(root));
  YGNodeFree(box);
}

TEST_F(AbsoluteSearchTest, given_by_set_children) {
  YGNodeRef box = newAbsolute();
  const std::array<YGNodeRef, 2> both{leaf, box};
  YGNodeSetChildren(inner, both.data(), 2);
  EXPECT_EQ(2, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));

  YGNodeSetChildren(inner, both.data(), 1);
  EXPECT_EQ(5, layout(root));
  YGNodeFree(box);
}

TEST_F(AbsoluteSearchTest, inner_node_that_stops_forming_a_containing_block) {
  YGNodeSetAlwaysFormsContainingBlock(inner, true);
  YGNodeRef box = add(leaf, newAbsolute());
  // The nodes around the inner one hold nothing for the root
  EXPECT_EQ(3, layout(root));
  EXPECT_EQ(1, leftFrom(inner, box));

  // Which dirties nothing
  YGNodeSetAlwaysFormsContainingBlock(inner, false);
  EXPECT_FALSE(YGNodeIsDirty(root));
  changeOther();
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));
}

TEST_F(AbsoluteSearchTest, middle_node_that_stops_being_relative) {
  YGNodeStyleSetPositionType(middle, YGPositionTypeRelative);
  YGNodeRef box = add(leaf, newAbsolute());
  layout(root);
  EXPECT_EQ(1, leftFrom(middle, box));

  YGNodeStyleSetPositionType(middle, YGPositionTypeStatic);
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));
}

TEST_F(AbsoluteSearchTest, hidden_node_that_is_shown) {
  YGNodeStyleSetDisplay(inner, YGDisplayNone);
  layout(root);
  YGNodeRef box = add(leaf, newAbsolute());
  layout(root);
  EXPECT_EQ(0, YGNodeLayoutGetWidth(box));

  YGNodeStyleSetDisplay(inner, YGDisplayFlex);
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));
}

TEST_F(AbsoluteSearchTest, box_below_display_contents) {
  YGNodeStyleSetDisplay(inner, YGDisplayContents);
  layout(root);
  YGNodeRef box = add(inner, newAbsolute());
  layout(root);
  EXPECT_EQ(1, leftFrom(root, box));

  YGNodeStyleSetDisplay(inner, YGDisplayFlex);
  EXPECT_EQ(2, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));
}

TEST_F(AbsoluteSearchTest, node_moved_to_another_owner) {
  YGNodeRef box = add(leaf, newAbsolute());
  EXPECT_EQ(1, layout(root));
  YGNodeRemoveChild(middle, inner);
  EXPECT_EQ(3, layout(root));
  add(other, inner);
  EXPECT_EQ(2, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));
}

TEST_F(AbsoluteSearchTest, layout_that_starts_at_an_inner_node) {
  YGNodeRef box = add(leaf, newAbsolute());
  // The root of a layout is a containing block
  YGNodeCalculateLayout(inner, 50, YGUndefined, YGDirectionLTR);
  checkRemembered(resolveRef(root));
  EXPECT_EQ(1, leftFrom(inner, box));

  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, box));
}

TEST_F(AbsoluteSearchTest, containing_block_above_the_edited_part) {
  // Its box is that of the root, which another child resizes
  YGNodeRef box = add(inner, newAbsolute());
  YGNodeStyleSetPosition(box, YGEdgeTop, YGUndefined);
  YGNodeStyleSetPosition(box, YGEdgeBottom, 0);
  layout(root);
  changeOther();
  EXPECT_EQ(2, layout(root));
  changeOther();
  EXPECT_EQ(2, layout(root));
}

TEST_F(AbsoluteSearchTest, clone_that_is_edited) {
  YGNodeRef copy = YGNodeClone(root);
  YGNodeRef outerCopy = YGNodeClone(outer);
  YGNodeRef middleCopy = YGNodeClone(middle);
  YGNodeRef box = newAbsolute();
  add(middleCopy, box);
  YGNodeSwapChild(outerCopy, middleCopy, 0);
  YGNodeSwapChild(copy, outerCopy, 0);
  YGNodeCalculateLayout(copy, 100, YGUndefined, YGDirectionLTR);
  // The middle node and the outer one hold a box, in the copy alone
  EXPECT_EQ(3, checkRemembered(resolveRef(copy)));
  EXPECT_EQ(1, leftFrom(copy, box));

  changeOther();
  EXPECT_EQ(5, layout(root));
  YGNodeFreeRecursive(copy);
}

// As React Native clones a tree: the list of a clean copy is made again through
// Node, and nothing is dirtied for a child that no longer forms a containing
// block
TEST_F(AbsoluteSearchTest, clean_copy_given_another_child) {
  YGNodeSetAlwaysFormsContainingBlock(inner, true);
  YGNodeRef box = add(leaf, newAbsolute());
  EXPECT_EQ(3, layout(root));

  YGNodeRef innerCopy = YGNodeClone(inner);
  YGNodeSetAlwaysFormsContainingBlock(innerCopy, false);
  YGNodeRef copy = innerCopy;
  for (YGNodeRef source : {middle, outer}) {
    YGNodeRef sourceCopy = YGNodeClone(source);
    if (source == middle) {
      resolveRef(sourceCopy)->setChildren({resolveRef(copy)});
    } else {
      resolveRef(sourceCopy)
          ->replaceChild(resolveRef(middle), resolveRef(copy));
    }
    resolveRef(copy)->setOwner(resolveRef(sourceCopy));
    copy = sourceCopy;
  }
  EXPECT_FALSE(YGNodeIsDirty(copy));
  YGNodeSwapChild(root, copy, 0);
  changeOther();
  YGNodeCalculateLayout(root, 100, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(1, checkRemembered(resolveRef(root)));

  float left = 0;
  YGNodeRef node = root;
  while (YGNodeGetChildCount(node) > 0) {
    node = YGNodeGetChild(node, 0);
    left += YGNodeLayoutGetLeft(node);
  }
  EXPECT_NE(box, node);
  EXPECT_EQ(1, left);
  YGNodeFreeRecursive(outer);
}

TEST_F(AbsoluteSearchTest, same_flag_set_again_forgets_nothing) {
  YGNodeSetAlwaysFormsContainingBlock(leaf, false);
  EXPECT_EQ(5, checkRemembered(resolveRef(root)));
}

// A box with a new layout flags the static nodes that come after it, whether
// the search goes into them or not
TEST_F(AbsoluteSearchTest, flag_of_a_node_after_a_box_with_a_new_layout) {
  YGNodeRef after = add(outer, newStatic());
  YGNodeStyleSetWidth(outer, 40);
  YGNodeStyleSetHeight(outer, 40);
  YGNodeRef box = add(inner, newAbsolute());
  YGNodeStyleSetWidthPercent(box, 50);
  YGNodeStyleSetWidth(root, 100);
  layout(root);
  for (YGNodeRef node : {outer, middle, inner, leaf, after, box}) {
    YGNodeSetHasNewLayout(node, false);
  }
  // The outer node answers from its cache, so only the search goes below it
  YGNodeStyleSetWidth(root, 80);
  EXPECT_EQ(3, layout(root));
  EXPECT_TRUE(YGNodeGetHasNewLayout(box));
  EXPECT_TRUE(YGNodeGetHasNewLayout(after));
  EXPECT_FALSE(YGNodeGetHasNewLayout(leaf));
}

// Swapping in a clean copy of a child leaves its owner clean, unless something
// below the copy changed, also what dirties nothing
TEST_F(AbsoluteSearchTest, copy_changed_below_before_it_is_swapped_in) {
  YGNodeSetAlwaysFormsContainingBlock(leaf, true);
  add(leaf, newAbsolute());
  ASSERT_EQ(4, layout(root));

  YGNodeRef innerCopy = YGNodeClone(inner);
  YGNodeRef leafCopy = YGNodeClone(leaf);
  YGNodeSwapChild(innerCopy, leafCopy, 0);
  YGNodeSetAlwaysFormsContainingBlock(leafCopy, false);
  YGNodeSwapChild(middle, innerCopy, 0);
  changeOther();
  EXPECT_EQ(1, layout(root));
  EXPECT_EQ(1, leftFrom(root, YGNodeGetChild(leafCopy, 0)));
  YGNodeFreeRecursive(inner);
}

// The tree a node was cloned from can dirty a child they still share, and the
// copy of that child is then dirty below clean nodes. A change in it, or below
// it, tells none of them
TEST_F(AbsoluteSearchTest, dirty_copy_below_clean_nodes) {
  YGNodeRef sibling = add(middle, newStatic());
  for (const bool isStatic : {true, false}) {
    YGNodeStyleSetPositionType(
        inner, isStatic ? YGPositionTypeStatic : YGPositionTypeRelative);
    layout(root);
    YGNodeRef copy = YGNodeClone(root);
    YGNodeRef outerCopy = YGNodeClone(outer);
    YGNodeRef middleCopy = YGNodeClone(middle);
    YGNodeRef siblingCopy = YGNodeClone(sibling);
    YGNodeRef otherCopy = YGNodeClone(other);
    YGNodeSwapChild(middleCopy, siblingCopy, 1);
    YGNodeSwapChild(outerCopy, middleCopy, 0);
    YGNodeSwapChild(copy, outerCopy, 0);
    YGNodeSwapChild(copy, otherCopy, 1);
    const auto layoutCopy = [&](float otherHeight) {
      YGNodeStyleSetHeight(otherCopy, otherHeight);
      YGNodeCalculateLayout(copy, 100, YGUndefined, YGDirectionLTR);
      checkRemembered(resolveRef(copy));
      EXPECT_FALSE(YGNodeIsDirty(middleCopy));
    };

    // The copy looks again below its middle node, which stays clean
    YGNodeSetAlwaysFormsContainingBlock(siblingCopy, true);
    YGNodeStyleSetFlexShrink(inner, isStatic ? 0.5f : 0.25f);
    layoutCopy(21);
    YGNodeRef innerCopy = YGNodeGetChild(middleCopy, 0);
    ASSERT_NE(inner, innerCopy);
    ASSERT_TRUE(YGNodeIsDirty(innerCopy));

    YGNodeRef replaced = YGNodeGetChild(innerCopy, 0);
    YGNodeRef leafCopy = YGNodeClone(leaf);
    YGNodeSwapChild(innerCopy, leafCopy, 0);
    if (replaced != leaf) {
      YGNodeFreeRecursive(replaced);
    }
    layoutCopy(22);
    YGNodeRef box = add(leafCopy, newAbsolute());
    YGNodeStyleSetPositionType(innerCopy, YGPositionTypeStatic);
    layoutCopy(23);
    EXPECT_EQ(1, leftFrom(copy, box));
    YGNodeFreeRecursive(copy);
  }
}

// A clone copies the nodes that a layout writes. The search wrote none of these
TEST_F(AbsoluteSearchTest, clean_nodes_of_a_clone_are_not_copied) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetCloneNodeFunc(config, countClone);
  YGNodeRef source = YGNodeNewWithConfig(config);
  YGNodeRef changed = YGNodeNewWithConfig(config);
  YGNodeRef clean = YGNodeNewWithConfig(config);
  YGNodeRef below = YGNodeNewWithConfig(config);
  for (YGNodeRef node : {changed, clean, below}) {
    YGNodeStyleSetPositionType(node, YGPositionTypeStatic);
  }
  add(source, changed);
  add(add(source, clean), below);
  layout(source);

  YGNodeRef copy = YGNodeClone(source);
  YGNodeRef changedCopy = YGNodeClone(changed);
  YGNodeStyleSetHeight(changedCopy, 7);
  YGNodeSwapChild(copy, changedCopy, 0);
  clones = 0;
  YGNodeCalculateLayout(copy, 100, YGUndefined, YGDirectionLTR);
  // `clean` moves, and `below` does not
  EXPECT_EQ(1, clones);
  EXPECT_NE(clean, YGNodeGetChild(copy, 1));
  EXPECT_EQ(below, YGNodeGetChild(YGNodeGetChild(copy, 1), 0));
  EXPECT_EQ(7, YGNodeLayoutGetTop(YGNodeGetChild(copy, 1)));

  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(source);
  YGConfigFree(config);
}

TEST(AbsoluteSearchRandomTest, edits_keep_what_a_direct_search_finds) {
  int remembered = 0;
  for (uint32_t seed = 1; seed <= 100; seed++) {
    std::mt19937 random(seed);
    const auto below = [&](size_t count) { return random() % count; };
    YGNodeRef root = newBox(YGPositionTypeRelative);
    std::vector<YGNodeRef> nodes{root};
    const auto style = [&](YGNodeRef node) {
      constexpr std::array types{
          YGPositionTypeStatic,
          YGPositionTypeStatic,
          YGPositionTypeStatic,
          YGPositionTypeRelative,
          YGPositionTypeAbsolute};
      constexpr std::array displays{
          YGDisplayFlex,
          YGDisplayFlex,
          YGDisplayFlex,
          YGDisplayNone,
          YGDisplayContents,
          YGDisplayGrid};
      switch (below(6)) {
        case 0:
          YGNodeStyleSetPositionType(node, types[below(types.size())]);
          break;
        case 1:
          YGNodeStyleSetDisplay(node, displays[below(displays.size())]);
          break;
        case 2:
          YGNodeSetAlwaysFormsContainingBlock(node, below(2) == 0);
          break;
        case 3:
          YGNodeStyleSetPosition(
              node,
              below(2) == 0 ? YGEdgeRight : YGEdgeTop,
              static_cast<float>(below(9)));
          break;
        case 4:
          YGNodeStyleSetFlexDirection(
              node, below(2) == 0 ? YGFlexDirectionRow : YGFlexDirectionColumn);
          break;
        default:
          YGNodeStyleSetHeight(node, static_cast<float>(5 + below(20)));
      }
    };
    const auto anyBelowRoot = [&] {
      return nodes[1 + below(nodes.size() - 1)];
    };
    for (int i = 0; i < 14; i++) {
      YGNodeRef node = newStatic();
      add(nodes[below(nodes.size())], node);
      nodes.push_back(node);
    }
    for (int i = 0; i < 40; i++) {
      if (below(4) == 0) {
        // Moved below a node that is not in its own subtree
        YGNodeRef node = anyBelowRoot();
        YGNodeRef owner = nodes[below(nodes.size())];
        YGNodeRef above = owner;
        while (above != nullptr && above != node) {
          above = YGNodeGetOwner(above);
        }
        if (above == nullptr) {
          YGNodeRemoveChild(YGNodeGetOwner(node), node);
          YGNodeInsertChild(owner, node, below(YGNodeGetChildCount(owner) + 1));
        }
      } else {
        style(anyBelowRoot());
      }
      if (below(8) == 0) {
        YGNodeCalculateLayout(anyBelowRoot(), 60, YGUndefined, YGDirectionLTR);
        checkRemembered(resolveRef(root));
      }
      if (below(2) == 0) {
        YGNodeCalculateLayout(
            root,
            static_cast<float>(90 + below(3)),
            YGUndefined,
            YGDirectionLTR);
        remembered += checkRemembered(resolveRef(root));
        ASSERT_FALSE(HasFailure()) << "seed " << seed << ", edit " << i;
      }
    }
    YGNodeFreeRecursive(root);
  }
  EXPECT_GT(remembered, 5000);
}

} // namespace
} // namespace facebook::yoga
