/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <array>
#include <functional>
#include <vector>

#include <gtest/gtest.h>
#include <yoga/YGNodeDepth.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

// A clone shares its children, and a change to the display of one counts the
// display: contents children again for its owner only. The clone may not trust
// its own count while it holds a child it does not own.

namespace {

YGNodeRef sized(float width, float height) {
  const YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, width);
  YGNodeStyleSetHeight(node, height);
  return node;
}

void append(YGNodeRef owner, YGNodeRef child) {
  YGNodeInsertChild(owner, child, YGNodeGetChildCount(owner));
}

// The child of `root` at the end of `path`, which a later layout may replace
YGNodeRef at(YGNodeRef root, std::initializer_list<size_t> path) {
  for (const size_t index : path) {
    root = YGNodeGetChild(root, index);
  }
  return root;
}

void layOut(YGNodeRef root, float width) {
  YGNodeCalculateLayout3D(root, width, 100, 50, YGDirectionLTR);
}

void expectSameLayout(YGNodeRef actual, YGNodeRef expected) {
  EXPECT_EQ(YGNodeLayoutGetLeft(actual), YGNodeLayoutGetLeft(expected));
  EXPECT_EQ(YGNodeLayoutGetTop(actual), YGNodeLayoutGetTop(expected));
  EXPECT_EQ(YGNodeLayoutGetWidth(actual), YGNodeLayoutGetWidth(expected));
  EXPECT_EQ(YGNodeLayoutGetHeight(actual), YGNodeLayoutGetHeight(expected));
  EXPECT_EQ(YGNodeLayoutGetDepth(actual), YGNodeLayoutGetDepth(expected));
  EXPECT_EQ(YGNodeLayoutGetZ(actual), YGNodeLayoutGetZ(expected));
  ASSERT_EQ(YGNodeGetChildCount(actual), YGNodeGetChildCount(expected));
  for (size_t i = 0; i < YGNodeGetChildCount(actual); i++) {
    SCOPED_TRACE(testing::Message() << "child " << i);
    expectSameLayout(YGNodeGetChild(actual, i), YGNodeGetChild(expected, i));
  }
}

enum class Shape { Flex, Grid, Depth, NestedContents };

// root > x > {y > z, w}. `toggled` is the path of the node whose display
// changes
YGNodeRef build(Shape shape) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef x = YGNodeNew();
  const YGNodeRef y = YGNodeNew();
  const YGNodeRef z = sized(15, 5);
  const YGNodeRef w = sized(25, 10);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexGrow(x, 1);
  YGNodeStyleSetFlexShrink(x, 1);
  YGNodeStyleSetWidth(y, 40);
  append(root, x);
  append(x, y);
  append(y, z);
  append(x, w);
  switch (shape) {
    case Shape::Flex:
      break;
    case Shape::Grid:
      YGNodeStyleSetDisplay(root, YGDisplayGrid);
      YGNodeStyleSetGridTemplateColumnsCount(root, 2);
      YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 60);
      YGNodeStyleSetGridTemplateColumn(root, 1, YGGridTrackTypePoints, 70);
      break;
    case Shape::Depth:
      YGNodeStyleSetDepth(root, 30);
      YGNodeStyleSetDepthPadding(x, YGDepthEdgeBack, 3);
      YGNodeStyleSetDepth(z, 7);
      break;
    case Shape::NestedContents:
      YGNodeStyleSetDisplay(x, YGDisplayContents);
      break;
  }
  return root;
}

YGNodeRef toggled(YGNodeRef root, Shape shape) {
  return shape == Shape::NestedContents ? at(root, {0, 0}) : at(root, {0});
}

enum class Setter { Display, CopyStyle };

// Changes the display of `node` when called. The style to copy is made before,
// so that only the change itself can make a count old
std::function<void()>
displayChange(YGNodeRef node, YGDisplay display, Setter setter) {
  if (setter == Setter::Display) {
    return [=] { YGNodeStyleSetDisplay(node, display); };
  }
  const YGNodeRef source = YGNodeNew();
  YGNodeCopyStyle(source, node);
  YGNodeStyleSetDisplay(source, display);
  return [=] {
    YGNodeCopyStyle(node, source);
    YGNodeFree(source);
  };
}

} // namespace

TEST(CloneContents, clone_lays_out_as_a_fresh_tree) {
  for (const Shape shape :
       {Shape::Flex, Shape::Grid, Shape::Depth, Shape::NestedContents}) {
    for (const auto [before, after] :
         {std::pair{YGDisplayFlex, YGDisplayContents},
          std::pair{YGDisplayContents, YGDisplayFlex}}) {
      for (const bool laidOutFirst : {false, true}) {
        for (const int clones : {1, 2}) {
          for (const Setter setter : {Setter::Display, Setter::CopyStyle}) {
            SCOPED_TRACE(
                testing::Message()
                << "shape " << static_cast<int>(shape) << " before " << before
                << " laid out first " << laidOutFirst << " clones " << clones
                << " setter " << static_cast<int>(setter));
            const YGNodeRef root = build(shape);
            YGNodeStyleSetDisplay(toggled(root, shape), before);
            const auto change =
                displayChange(toggled(root, shape), after, setter);
            if (laidOutFirst) {
              layOut(root, 200);
            }
            std::array<YGNodeRef, 2> copies{};
            copies[0] = YGNodeClone(root);
            if (clones == 2) {
              copies[1] = YGNodeClone(copies[0]);
            }
            change();

            const YGNodeRef fresh = build(shape);
            YGNodeStyleSetDisplay(toggled(fresh, shape), after);
            // Another width than the first, so that no layout is cached
            for (int i = clones; i-- > 0;) {
              layOut(copies[i], 210);
              layOut(fresh, 210);
              expectSameLayout(copies[i], fresh);
              // A count too high gives the same layout through a longer walk
              const YGNodeRef holder = shape == Shape::NestedContents
                  ? at(copies[i], {0})
                  : copies[i];
              EXPECT_EQ(
                  facebook::yoga::resolveRef(holder)->hasContentsChildren(),
                  after == YGDisplayContents);
            }
            layOut(root, 220);
            layOut(fresh, 220);
            expectSameLayout(root, fresh);

            for (int i = clones; i-- > 0;) {
              YGNodeFreeRecursive(copies[i]);
            }
            YGNodeFreeRecursive(root);
            YGNodeFreeRecursive(fresh);
          }
        }
      }
    }
  }
}

// The holder of the changed child is a display: contents node copied before the
// change, which only the walk of the contents nodes visits
TEST(CloneContents, contents_node_cloned_before_the_change) {
  const auto make = [] {
    const YGNodeRef root = sized(100, 100);
    const YGNodeRef c = YGNodeNew();
    const YGNodeRef g = sized(50, 50);
    YGNodeStyleSetDisplay(c, YGDisplayContents);
    append(root, c);
    append(c, g);
    append(g, sized(40, 10));
    return root;
  };
  const YGNodeRef root = make();
  const YGNodeRef original = at(root, {0});
  const YGNodeRef copy = YGNodeClone(original);
  YGNodeRemoveChild(root, original);
  append(root, copy);
  YGNodeStyleSetDisplay(at(original, {0}), YGDisplayContents);

  const YGNodeRef fresh = make();
  YGNodeStyleSetDisplay(at(fresh, {0, 0}), YGDisplayContents);
  layOut(root, 100);
  layOut(fresh, 100);
  expectSameLayout(root, fresh);

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(original);
  YGNodeFreeRecursive(fresh);
}

// A layout under display: none copies the children it zeroes one at a time
TEST(CloneContents, hidden_subtree_copied_child_by_child) {
  // The root takes the width it is given, so that each layout visits its child
  const auto make = [] {
    const YGNodeRef root = YGNodeNew();
    const YGNodeRef n = YGNodeNew();
    const YGNodeRef x = YGNodeNew();
    append(root, n);
    append(n, x);
    append(x, sized(40, 10));
    YGNodeStyleSetDisplay(n, YGDisplayNone);
    return root;
  };
  const YGNodeRef root = make();
  layOut(root, 100);
  const YGNodeRef copy = YGNodeClone(root);
  // The copy takes its own n, and keeps sharing the child still zeroed out
  layOut(copy, 110);
  ASSERT_EQ(YGNodeGetOwner(at(copy, {0})), copy);
  ASSERT_NE(YGNodeGetOwner(at(copy, {0, 0})), at(copy, {0}));
  YGNodeStyleSetDisplay(at(root, {0, 0}), YGDisplayContents);
  layOut(copy, 115);
  ASSERT_EQ(YGNodeGetOwner(at(copy, {0, 0})), at(copy, {0}));
  YGNodeStyleSetDisplay(at(copy, {0}), YGDisplayFlex);

  const YGNodeRef fresh = make();
  YGNodeStyleSetDisplay(at(fresh, {0, 0}), YGDisplayContents);
  YGNodeStyleSetDisplay(at(fresh, {0}), YGDisplayFlex);
  layOut(copy, 120);
  layOut(fresh, 120);
  expectSameLayout(copy, fresh);

  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(fresh);
}

// Removing or taking over the changed child leaves the clone without the child
// whose copy would have made it count again
TEST(CloneContents, changed_child_leaves_or_is_taken_before_the_next_layout) {
  for (const bool takeOver : {false, true}) {
    SCOPED_TRACE(testing::Message() << "take over " << takeOver);
    const YGNodeRef root = sized(100, 100);
    const YGNodeRef x = YGNodeNew();
    append(root, x);
    append(x, sized(40, 10));
    const YGNodeRef copy = YGNodeClone(root);
    YGNodeStyleSetDisplay(x, YGDisplayContents);

    const YGNodeRef fresh = sized(100, 100);
    if (takeOver) {
      YGNodeSwapChild(copy, x, 0);
      const YGNodeRef freshX = YGNodeNew();
      YGNodeStyleSetDisplay(freshX, YGDisplayContents);
      append(fresh, freshX);
      append(freshX, sized(40, 10));
    } else {
      YGNodeRemoveChild(copy, x);
      const YGNodeRef added = YGNodeNew();
      YGNodeStyleSetDisplay(added, YGDisplayContents);
      append(added, sized(30, 10));
      append(copy, added);
      const YGNodeRef freshAdded = YGNodeNew();
      YGNodeStyleSetDisplay(freshAdded, YGDisplayContents);
      append(fresh, freshAdded);
      append(freshAdded, sized(30, 10));
    }
    layOut(copy, 100);
    layOut(fresh, 100);
    expectSameLayout(copy, fresh);

    // The original still holds a taken child, so it lets go before the copy
    // frees it
    if (takeOver) {
      YGNodeRemoveAllChildren(root);
    }
    YGNodeFreeRecursive(copy);
    YGNodeFreeRecursive(root);
    YGNodeFreeRecursive(fresh);
  }
}

TEST(CloneContents, tree_whose_child_another_tree_took) {
  for (const bool swap : {false, true}) {
    SCOPED_TRACE(testing::Message() << "swap " << swap);
    const YGNodeRef root = sized(100, 100);
    const YGNodeRef x = YGNodeNew();
    append(root, x);
    append(x, sized(40, 10));
    const YGNodeRef taker = YGNodeNew();
    if (swap) {
      append(taker, YGNodeNew());
      const YGNodeRef replaced = at(taker, {0});
      YGNodeSwapChild(taker, x, 0);
      YGNodeFree(replaced);
    } else {
      YGNodeSetChildren(taker, &x, 1);
    }
    YGNodeStyleSetDisplay(x, YGDisplayContents);

    const YGNodeRef fresh = sized(100, 100);
    const YGNodeRef freshX = YGNodeNew();
    YGNodeStyleSetDisplay(freshX, YGDisplayContents);
    append(fresh, freshX);
    append(freshX, sized(40, 10));
    layOut(root, 100);
    layOut(fresh, 100);
    expectSameLayout(root, fresh);

    // The layout gave the original its own copy, so each tree frees its own
    YGNodeFreeRecursive(root);
    YGNodeFreeRecursive(taker);
    YGNodeFreeRecursive(fresh);
  }
}

// YGNodeSetChildren on a clone clears the owner of the children it drops, so
// no change of their display finds the original
TEST(CloneContents, original_whose_child_a_clone_let_go) {
  for (const size_t count : {0, 1}) {
    SCOPED_TRACE(testing::Message() << "new children " << count);
    const YGNodeRef root = YGNodeNew();
    const YGNodeRef x = YGNodeNew();
    append(root, x);
    append(x, sized(40, 10));
    const YGNodeRef copy = YGNodeClone(root);
    const YGNodeRef added = sized(30, 10);
    YGNodeSetChildren(copy, &added, count);
    // All its own now, so the clone takes its children as they are
    EXPECT_FALSE(facebook::yoga::resolveRef(copy)->hasContentsChildren());
    YGNodeStyleSetDisplay(x, YGDisplayContents);

    const YGNodeRef fresh = YGNodeNew();
    const YGNodeRef freshX = YGNodeNew();
    YGNodeStyleSetDisplay(freshX, YGDisplayContents);
    append(fresh, freshX);
    append(freshX, sized(40, 10));
    layOut(root, 100);
    layOut(fresh, 100);
    expectSameLayout(root, fresh);

    if (count == 0) {
      YGNodeFree(added);
    }
    // No tree owns x now: the original copied it
    YGNodeFreeRecursive(x);
    YGNodeFreeRecursive(copy);
    YGNodeFreeRecursive(root);
    YGNodeFreeRecursive(fresh);
  }
}

// A count made while the clone still shares a child is not the last one
TEST(CloneContents, clone_that_counted_still_shares_a_child) {
  const auto make = [] {
    const YGNodeRef root = YGNodeNew();
    const YGNodeRef x = YGNodeNew();
    append(root, x);
    append(x, sized(40, 10));
    return root;
  };
  const YGNodeRef root = make();
  const YGNodeRef copy = YGNodeClone(root);
  const YGNodeRef added = sized(30, 10);
  append(copy, added);
  YGNodeStyleSetDisplay(added, YGDisplayContents);
  YGNodeStyleSetDisplay(added, YGDisplayFlex);
  YGNodeStyleSetDisplay(at(root, {0}), YGDisplayContents);

  const YGNodeRef fresh = make();
  YGNodeStyleSetDisplay(at(fresh, {0}), YGDisplayContents);
  append(fresh, sized(30, 10));
  layOut(copy, 100);
  layOut(fresh, 100);
  expectSameLayout(copy, fresh);
  EXPECT_TRUE(facebook::yoga::resolveRef(copy)->hasContentsChildren());

  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(fresh);
}

// The rule of reference/layout-algorithm.md: nothing done to a shared child
// dirties a clone, and a copy of the child put in its place does
// 2D only: the depth pass of a 3D layout copies shared children
TEST(CloneContents, clone_learns_of_a_change_when_it_lays_the_node_out) {
  const YGNodeRef root = sized(100, 100);
  const YGNodeRef x = sized(30, 10);
  append(root, x);
  YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);
  const YGNodeRef copy = YGNodeClone(root);
  YGNodeStyleSetHeight(x, 50);
  EXPECT_FALSE(YGNodeIsDirty(copy));
  YGNodeCalculateLayout(copy, 100, 100, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetHeight(at(copy, {0})), 10);

  const YGNodeRef replacement = YGNodeClone(x);
  YGNodeStyleSetHeight(replacement, 60);
  YGNodeSwapChild(copy, replacement, 0);
  EXPECT_TRUE(YGNodeIsDirty(copy));
  YGNodeCalculateLayout(copy, 100, 100, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetHeight(at(copy, {0})), 60);

  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(root);
}

// Node::setStyle is how C++ users replace a style
TEST(CloneContents, set_style_counts_again_for_the_owner_and_a_clone) {
  // No size of its own, so that each width lays the root out again
  const auto make = [] {
    const YGNodeRef root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    const YGNodeRef x = YGNodeNew();
    append(root, x);
    append(x, sized(40, 10));
    append(x, sized(20, 10));
    return root;
  };
  const YGNodeRef root = make();
  layOut(root, 100);
  const YGNodeRef copy = YGNodeClone(root);

  auto* const x = facebook::yoga::resolveRef(at(root, {0}));
  facebook::yoga::Style style = x->style();
  style.setDisplay(facebook::yoga::Display::Contents);
  x->setStyle(style);
  x->markDirtyAndPropagate();
  EXPECT_TRUE(facebook::yoga::resolveRef(root)->hasContentsChildren());

  const YGNodeRef fresh = make();
  YGNodeStyleSetDisplay(at(fresh, {0}), YGDisplayContents);
  layOut(copy, 110);
  layOut(fresh, 110);
  expectSameLayout(copy, fresh);
  layOut(root, 120);
  layOut(fresh, 120);
  expectSameLayout(root, fresh);

  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(fresh);
}

// A row with a display: contents child is sized from its flex bases, and one
// without takes its items' contributions. A node that no longer shares a child
// must not be taken for the first kind
TEST(CloneContents, row_without_shared_children_left_takes_contributions) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  const auto item = [config] {
    const YGNodeRef node = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexBasis(node, 0);
    YGNodeStyleSetFlexGrow(node, 1);
    YGNodeStyleSetWidth(node, 60);
    YGNodeStyleSetHeight(node, 10);
    return node;
  };
  // Cloned while empty and then filled, or cloned with a child that a swap
  // replaces: no layout has a child to copy
  for (const bool swap : {false, true}) {
    SCOPED_TRACE(testing::Message() << "swap " << swap);
    const YGNodeRef row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetMaxWidth(row, 200);
    const YGNodeRef replaced = item();
    if (swap) {
      append(row, replaced);
    }
    const YGNodeRef copy = YGNodeClone(row);
    if (swap) {
      YGNodeSwapChild(copy, item(), 0);
    } else {
      append(copy, item());
    }
    YGNodeCalculateLayout(copy, YGUndefined, YGUndefined, YGDirectionLTR);
    EXPECT_EQ(YGNodeLayoutGetWidth(copy), 60);

    YGNodeFreeRecursive(copy);
    YGNodeFreeRecursive(row);
    if (!swap) {
      YGNodeFree(replaced);
    }
  }
  YGConfigFree(config);
}
