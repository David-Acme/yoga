/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <cmath>
#include <limits>
#include <vector>

#include "util/AllocationCounter.h"

// Depth size, padding, insets and alignment. Depth runs along z, and z is the
// distance from the parent's back face to the node's back face, towards the
// viewer.

namespace {

using facebook::yoga::test::countAllocations;

// A tree that frees itself. `add` appends a child to `parent`.
class Tree {
 public:
  YGNodeRef root = YGNodeNew();

  Tree() = default;
  Tree(const Tree&) = delete;
  Tree& operator=(const Tree&) = delete;
  ~Tree() {
    YGNodeFreeRecursive(root);
  }

  static YGNodeRef add(YGNodeRef parent) {
    YGNodeRef child = YGNodeNew();
    YGNodeInsertChild(parent, child, YGNodeGetChildCount(parent));
    return child;
  }

  void layout(float depth = YGUndefined) const {
    YGNodeCalculateLayout3D(root, 200, 100, depth, YGDirectionLTR);
  }
};

#define EXPECT_DEPTH(node, depth, z)              \
  do {                                            \
    EXPECT_EQ(YGNodeLayoutGetDepth(node), depth); \
    EXPECT_EQ(YGNodeLayoutGetZ(node), z);         \
  } while (false)

} // namespace

TEST(YogaTest, depth_of_a_tree_that_sets_none_is_zero) {
  Tree tree;
  YGNodeRef child = Tree::add(tree.root);
  YGNodeRef leaf = Tree::add(child);
  tree.layout(500);
  EXPECT_DEPTH(tree.root, 0, 0);
  EXPECT_DEPTH(child, 0, 0);
  EXPECT_DEPTH(leaf, 0, 0);
}

TEST(YogaTest, depth_root_takes_the_depth_around_it) {
  Tree tree;
  YGNodeRef child = Tree::add(tree.root);
  YGNodeStyleSetDepth(child, 20);
  tree.layout(100);
  EXPECT_DEPTH(tree.root, 100, 0);
  EXPECT_DEPTH(child, 20, 0);
}

TEST(YogaTest, depth_of_a_container_is_its_deepest_child_plus_padding) {
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeBack, 2);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeFront, 3);
  YGNodeRef group = Tree::add(tree.root);
  YGNodeRef shallow = Tree::add(group);
  YGNodeRef deep = Tree::add(group);
  YGNodeRef flat = Tree::add(tree.root);
  YGNodeStyleSetDepth(shallow, 10);
  YGNodeStyleSetDepth(deep, 30);
  tree.layout();
  EXPECT_DEPTH(tree.root, 35, 0);
  EXPECT_DEPTH(group, 30, 2);
  EXPECT_DEPTH(shallow, 10, 0);
  EXPECT_DEPTH(deep, 30, 0);
  EXPECT_DEPTH(flat, 0, 2);
}

TEST(YogaTest, depth_alignment) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeBack, 10);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeFront, 6);
  YGNodeRef inherits = Tree::add(tree.root);
  YGNodeRef back = Tree::add(tree.root);
  YGNodeRef center = Tree::add(tree.root);
  YGNodeRef front = Tree::add(tree.root);
  YGNodeRef stretch = Tree::add(tree.root);
  YGNodeRef sized = Tree::add(tree.root);
  YGNodeRef deeper = Tree::add(tree.root);
  YGNodeRef flat = Tree::add(tree.root);
  for (const auto node : {inherits, back, center, front, sized}) {
    YGNodeStyleSetDepth(node, 20);
  }
  YGNodeStyleSetDepth(deeper, 104);
  YGNodeStyleSetDepthAlignSelf(back, YGDepthAlignBack);
  YGNodeStyleSetDepthAlignSelf(center, YGDepthAlignCenter);
  YGNodeStyleSetDepthAlignSelf(front, YGDepthAlignFront);
  YGNodeStyleSetDepthAlignSelf(stretch, YGDepthAlignStretch);
  YGNodeStyleSetDepthAlignSelf(sized, YGDepthAlignStretch);
  YGNodeStyleSetDepthAlignSelf(deeper, YGDepthAlignCenter);

  tree.layout();
  EXPECT_DEPTH(inherits, 20, 10);
  EXPECT_DEPTH(back, 20, 10);
  EXPECT_DEPTH(center, 20, 42);
  EXPECT_DEPTH(front, 20, 74);
  EXPECT_DEPTH(stretch, 84, 10);
  EXPECT_DEPTH(sized, 20, 10);
  EXPECT_DEPTH(deeper, 104, 0);
  EXPECT_DEPTH(flat, 0, 10);

  YGNodeStyleSetDepthAlignItems(tree.root, YGDepthAlignStretch);
  tree.layout();
  EXPECT_DEPTH(inherits, 20, 10);
  EXPECT_DEPTH(back, 20, 10);
  EXPECT_DEPTH(flat, 84, 10);

  YGNodeStyleSetDepthAlignItems(tree.root, YGDepthAlignFront);
  tree.layout();
  EXPECT_DEPTH(inherits, 20, 74);
  EXPECT_DEPTH(flat, 0, 94);
}

TEST(YogaTest, depth_percentages_resolve_against_a_definite_depth) {
  Tree tree;
  YGNodeRef group = Tree::add(tree.root);
  YGNodeRef half = Tree::add(group);
  YGNodeRef inside = Tree::add(half);
  YGNodeStyleSetDepthPercent(half, 50);
  YGNodeStyleSetDepth(inside, 8);

  // The group takes its depth from its content, so the percentage is auto
  tree.layout();
  EXPECT_DEPTH(group, 8, 0);
  EXPECT_DEPTH(half, 8, 0);

  YGNodeStyleSetDepth(group, 60);
  tree.layout();
  EXPECT_DEPTH(half, 30, 0);
  EXPECT_DEPTH(inside, 8, 0);

  // A stretched depth is definite
  YGNodeStyleSetDepthAuto(group);
  YGNodeStyleSetDepthAlignSelf(group, YGDepthAlignStretch);
  tree.layout(200);
  EXPECT_DEPTH(group, 200, 0);
  EXPECT_DEPTH(half, 100, 0);
}

TEST(YogaTest, depth_percent_padding_resolves_against_the_unrounded_width) {
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeRef group = nullptr;
  for (int i = 0; i < 3; i++) {
    YGNodeRef child = Tree::add(tree.root);
    YGNodeStyleSetFlexGrow(child, 1);
    group = child;
  }
  YGNodeRef inner = Tree::add(group);
  YGNodeStyleSetDepthPaddingPercent(inner, YGDepthEdgeBack, 50);
  tree.layout();
  const float width = YGNodeLayoutGetRawWidth(group);
  EXPECT_NE(width, YGNodeLayoutGetWidth(group));
  EXPECT_DEPTH(inner, 50 * width * 0.01f, 0);

  // The root resolves them against the width around it
  YGNodeStyleSetDepthPaddingPercent(tree.root, YGDepthEdgeBack, 10);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetZ(group), 20);
}

TEST(YogaTest, depth_minimum_and_maximum) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeRef raised = Tree::add(tree.root);
  YGNodeRef lowered = Tree::add(tree.root);
  YGNodeRef both = Tree::add(tree.root);
  YGNodeRef padded = Tree::add(tree.root);
  YGNodeStyleSetDepth(raised, 5);
  YGNodeStyleSetMinDepthPercent(raised, 30);
  YGNodeStyleSetDepthAlignSelf(lowered, YGDepthAlignStretch);
  YGNodeStyleSetMaxDepth(lowered, 40);
  YGNodeStyleSetDepth(both, 50);
  YGNodeStyleSetMinDepth(both, 70);
  YGNodeStyleSetMaxDepth(both, 60);
  YGNodeStyleSetDepth(padded, 1);
  YGNodeStyleSetDepthPadding(padded, YGDepthEdgeBack, 4);
  YGNodeStyleSetDepthPadding(padded, YGDepthEdgeFront, 3);
  tree.layout();
  EXPECT_DEPTH(raised, 30, 0);
  EXPECT_DEPTH(lowered, 40, 0);
  EXPECT_DEPTH(both, 70, 0);
  EXPECT_DEPTH(padded, 7, 0);

  // A content depth is bounded by points, as CSS bounds an intrinsic size
  YGNodeStyleSetDepthAuto(tree.root);
  YGNodeStyleSetMaxDepth(tree.root, 45);
  tree.layout();
  EXPECT_DEPTH(tree.root, 45, 0);
  // and a root with a maximum fits its content within it, as for its height
  tree.layout(500);
  EXPECT_DEPTH(tree.root, 45, 0);
}

TEST(YogaTest, depth_relative_insets_move_and_static_ones_do_not) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeRef back = Tree::add(tree.root);
  YGNodeRef front = Tree::add(tree.root);
  YGNodeRef still = Tree::add(tree.root);
  for (const auto node : {back, front, still}) {
    YGNodeStyleSetDepth(node, 10);
    YGNodeStyleSetDepthAlignSelf(node, YGDepthAlignCenter);
  }
  YGNodeStyleSetDepthPosition(back, YGDepthEdgeBack, 5);
  YGNodeStyleSetDepthPosition(back, YGDepthEdgeFront, 9);
  YGNodeStyleSetDepthPositionPercent(front, YGDepthEdgeFront, 20);
  YGNodeStyleSetDepthPosition(still, YGDepthEdgeBack, 5);
  YGNodeStyleSetPositionType(still, YGPositionTypeStatic);
  tree.layout();
  EXPECT_DEPTH(back, 10, 50);
  EXPECT_DEPTH(front, 10, 25);
  EXPECT_DEPTH(still, 10, 45);
}

TEST(YogaTest, depth_of_absolute_nodes) {
  Tree tree;
  YGNodeRef row = Tree::add(tree.root);
  YGNodeStyleSetDepthPadding(row, YGDepthEdgeBack, 5);
  YGNodeRef item = Tree::add(row);
  YGNodeStyleSetDepth(item, 30);
  YGNodeRef inset = Tree::add(row);
  YGNodeRef front = Tree::add(row);
  YGNodeRef half = Tree::add(row);
  YGNodeRef placed = Tree::add(row);
  for (const auto node : {inset, front, half, placed}) {
    YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
  }
  YGNodeStyleSetDepthPosition(inset, YGDepthEdgeBack, 4);
  YGNodeStyleSetDepthPosition(inset, YGDepthEdgeFront, 6);
  YGNodeStyleSetDepth(front, 100);
  YGNodeStyleSetDepthPosition(front, YGDepthEdgeFront, 1);
  YGNodeStyleSetDepthPercent(half, 50);
  YGNodeStyleSetDepth(placed, 7);
  YGNodeStyleSetDepthAlignSelf(placed, YGDepthAlignFront);
  tree.layout();
  // Absolute nodes take no part in the depth of their parent
  EXPECT_DEPTH(row, 35, 0);
  EXPECT_DEPTH(inset, 25, 4);
  EXPECT_DEPTH(front, 100, -66);
  // Their percentages resolve against a containing block of any depth
  EXPECT_DEPTH(half, 17.5f, 5);
  EXPECT_DEPTH(placed, 7, 28);
}

TEST(YogaTest, depth_insets_of_an_absolute_node_are_from_its_containing_block) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeRef parent = Tree::add(tree.root);
  YGNodeStyleSetPositionType(parent, YGPositionTypeStatic);
  YGNodeStyleSetDepth(parent, 40);
  YGNodeStyleSetDepthAlignSelf(parent, YGDepthAlignFront);
  YGNodeRef back = Tree::add(parent);
  YGNodeRef stretched = Tree::add(parent);
  YGNodeRef aligned = Tree::add(parent);
  for (const auto node : {back, stretched, aligned}) {
    YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
  }
  YGNodeStyleSetDepthPosition(back, YGDepthEdgeBack, 10);
  YGNodeStyleSetDepthPercent(back, 10);
  YGNodeStyleSetDepthPosition(stretched, YGDepthEdgeBack, 0);
  YGNodeStyleSetDepthPosition(stretched, YGDepthEdgeFront, 0);
  YGNodeStyleSetDepth(aligned, 10);
  tree.layout();
  EXPECT_DEPTH(parent, 40, 60);
  // z is from the parent's back face, which is 60 in front of the root's
  EXPECT_DEPTH(back, 10, -50);
  EXPECT_DEPTH(stretched, 100, -60);
  EXPECT_DEPTH(aligned, 10, 0);

  YGNodeSetAlwaysFormsContainingBlock(parent, true);
  tree.layout();
  EXPECT_DEPTH(back, 4, 10);
  EXPECT_DEPTH(stretched, 40, 0);
}

TEST(YogaTest, depth_of_display_none_and_contents) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeStyleSetDepthAlignItems(tree.root, YGDepthAlignFront);
  YGNodeRef contents = Tree::add(tree.root);
  YGNodeRef through = Tree::add(contents);
  YGNodeRef flatThrough = Tree::add(contents);
  YGNodeRef hidden = Tree::add(tree.root);
  YGNodeRef below = Tree::add(hidden);
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeStyleSetDepth(contents, 55);
  YGNodeStyleSetDepth(through, 10);
  YGNodeStyleSetDepth(below, 10);
  tree.layout();
  EXPECT_DEPTH(contents, 0, 0);
  EXPECT_DEPTH(through, 10, 90);
  EXPECT_DEPTH(flatThrough, 0, 100);
  EXPECT_DEPTH(below, 10, 0);

  YGNodeStyleSetDisplay(hidden, YGDisplayNone);
  tree.layout();
  EXPECT_DEPTH(hidden, 0, 0);
  EXPECT_DEPTH(below, 0, 0);
}

TEST(YogaTest, depth_follows_edits_and_removal) {
  Tree tree;
  YGNodeRef group = Tree::add(tree.root);
  YGNodeRef leaf = Tree::add(group);
  YGNodeRef flat = Tree::add(group);
  YGNodeStyleSetDepth(leaf, 10);
  YGNodeStyleSetDepthAlignItems(group, YGDepthAlignFront);
  tree.layout();
  EXPECT_DEPTH(flat, 0, 10);

  YGNodeStyleSetDepth(leaf, 30);
  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  // Only a 3D layout changes depth
  YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
  EXPECT_DEPTH(leaf, 10, 0);
  tree.layout();
  EXPECT_DEPTH(leaf, 30, 0);
  EXPECT_DEPTH(flat, 0, 30);

  // With its last depth style gone, the tree is flat again
  YGNodeStyleSetDepthAuto(leaf);
  YGNodeStyleSetDepthAlignItems(group, YGDepthAlignBack);
  tree.layout(100);
  EXPECT_DEPTH(tree.root, 0, 0);
  EXPECT_DEPTH(flat, 0, 0);

  YGNodeStyleSetDepth(leaf, 30);
  tree.layout();
  YGNodeRemoveChild(group, leaf);
  EXPECT_DEPTH(leaf, 0, 0);
  YGNodeFree(leaf);
}

TEST(YogaTest, depth_of_a_cloned_tree_leaves_the_original_alone) {
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeRef group = Tree::add(tree.root);
  YGNodeRef leaf = Tree::add(group);
  YGNodeRef flat = Tree::add(tree.root);
  YGNodeStyleSetDepth(leaf, 10);
  tree.layout();

  YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeStyleSetDepthAlignItems(clone, YGDepthAlignFront);
  YGNodeCalculateLayout3D(clone, 200, 100, YGUndefined, YGDirectionLTR);
  EXPECT_DEPTH(YGNodeGetChild(clone, 0), 10, 90);
  EXPECT_DEPTH(YGNodeGetChild(clone, 1), 0, 100);
  EXPECT_DEPTH(group, 10, 0);
  EXPECT_DEPTH(leaf, 10, 0);
  EXPECT_DEPTH(flat, 0, 0);
  YGNodeFreeRecursive(clone);
}

TEST(YogaTest, depth_stays_a_number) {
  constexpr float kInfinity = std::numeric_limits<float>::infinity();
  constexpr float kHuge = std::numeric_limits<float>::max();
  for (const float value :
       {0.0f,
        -0.0f,
        -5.0f,
        -kHuge,
        kHuge,
        kInfinity,
        -kInfinity,
        YGUndefined}) {
    for (const float around : {0.0f, -1.0f, kHuge, kInfinity, YGUndefined}) {
      Tree tree;
      std::vector<YGNodeRef> nodes{tree.root};
      nodes.push_back(Tree::add(tree.root));
      nodes.push_back(Tree::add(nodes[1]));
      nodes.push_back(Tree::add(nodes[1]));
      nodes.push_back(Tree::add(nodes[2]));
      YGNodeStyleSetPositionType(nodes[3], YGPositionTypeAbsolute);
      for (size_t i = 0; i < nodes.size(); i++) {
        const auto node = nodes[i];
        if (i % 2 == 0) {
          YGNodeStyleSetDepth(node, value);
          YGNodeStyleSetMinDepthPercent(node, value);
        } else {
          YGNodeStyleSetDepthPercent(node, value);
          YGNodeStyleSetMaxDepth(node, value);
        }
        YGNodeStyleSetDepthPadding(node, YGDepthEdgeBack, value);
        YGNodeStyleSetDepthPaddingPercent(node, YGDepthEdgeFront, value);
        YGNodeStyleSetDepthPosition(node, YGDepthEdgeBack, value);
        YGNodeStyleSetDepthPositionPercent(node, YGDepthEdgeFront, value);
        YGNodeStyleSetDepthAlignItems(node, YGDepthAlignCenter);
      }
      for (const auto align : {YGDepthAlignStretch, YGDepthAlignFront}) {
        YGNodeStyleSetDepthAlignSelf(nodes[3], align);
        tree.layout(around);
        YGNodeCalculateLayout3D(
            tree.root, value, value, around, YGDirectionLTR);
        for (const auto node : nodes) {
          EXPECT_TRUE(std::isfinite(YGNodeLayoutGetDepth(node)))
              << value << " in " << around;
          EXPECT_GE(YGNodeLayoutGetDepth(node), 0) << value << " in " << around;
          EXPECT_TRUE(std::isfinite(YGNodeLayoutGetZ(node)))
              << value << " in " << around;
        }
      }
    }
  }
}

TEST(YogaTest, depth_layout_allocates_nothing) {
  const auto build = [](Tree& tree) {
    YGNodeRef group = Tree::add(tree.root);
    for (int i = 0; i < 4; i++) {
      YGNodeRef leaf = Tree::add(group);
      YGNodeStyleSetHeight(leaf, 10);
      YGNodeStyleSetDepth(leaf, 5.0f + i);
    }
    Tree::add(group);
    YGNodeStyleSetDepthAlignItems(group, YGDepthAlignCenter);
  };
  Tree two;
  Tree three;
  build(two);
  build(three);
  for (const float width : {200.0f, 120.0f, 120.0f}) {
    const auto withoutDepth = countAllocations(
        [&] { YGNodeCalculateLayout(two.root, width, 100, YGDirectionLTR); });
    const auto withDepth = countAllocations([&] {
      YGNodeCalculateLayout3D(three.root, width, 100, 50, YGDirectionLTR);
    });
    EXPECT_EQ(withDepth.allocations, withoutDepth.allocations) << width;
  }
  const auto clean = countAllocations([&] {
    YGNodeStyleSetDepth(YGNodeGetChild(YGNodeGetChild(three.root, 0), 0), 40);
    YGNodeCalculateLayout3D(three.root, 120, 100, 50, YGDirectionLTR);
  });
  EXPECT_EQ(clean.allocations, 0u);
}

// The two depth examples of WWDC25 session 273, "Meet SwiftUI spatial layout",
// written by hand. The session gives no depths, so the sizes are these tests'.

// A column that aligns depth to the front, so that the flat name card sits in
// front of the model above it
TEST(YogaTest, depth_of_a_name_card_under_a_model) {
  Tree tree;
  YGNodeStyleSetAlignItems(tree.root, YGAlignFlexStart);
  YGNodeRef profile = Tree::add(tree.root);
  YGNodeStyleSetWidth(profile, 120);
  YGNodeStyleSetDepthAlignItems(profile, YGDepthAlignFront);
  YGNodeRef model = Tree::add(profile);
  YGNodeStyleSetHeight(model, 60);
  YGNodeStyleSetDepth(model, 80);
  YGNodeRef card = Tree::add(profile);
  YGNodeStyleSetHeight(card, 20);
  tree.layout();
  EXPECT_DEPTH(profile, 80, 0);
  EXPECT_DEPTH(model, 80, 0);
  EXPECT_DEPTH(card, 0, 80);
}

// Three of those profiles in a row, the favourite in the middle and nearest to
// the viewer. The session's custom alignment meets the front of the left one,
// the back of the middle one and the centre of the right one on one plane: in a
// row twice as deep as a profile, that is back, front and centre.
TEST(YogaTest, depth_of_a_podium) {
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetDepth(tree.root, 160);
  std::vector<YGNodeRef> profiles;
  for (const auto align :
       {YGDepthAlignBack, YGDepthAlignFront, YGDepthAlignCenter}) {
    YGNodeRef profile = Tree::add(tree.root);
    YGNodeStyleSetWidth(profile, 60);
    YGNodeStyleSetDepthAlignSelf(profile, align);
    YGNodeStyleSetDepthAlignItems(profile, YGDepthAlignFront);
    YGNodeStyleSetDepth(Tree::add(profile), 80);
    Tree::add(profile);
    profiles.push_back(profile);
  }
  tree.layout();
  EXPECT_DEPTH(profiles[0], 80, 0);
  EXPECT_DEPTH(profiles[1], 80, 80);
  EXPECT_DEPTH(profiles[2], 80, 40);
  for (const auto profile : profiles) {
    EXPECT_DEPTH(YGNodeGetChild(profile, 1), 0, 80);
  }
}
