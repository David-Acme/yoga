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
#include <yoga/Yoga.h>
#include <yoga/YGNodeDepth.h>
#include <yoga/node/Node.h>

// A clone shares its children, and a change to the display of one recounts the
// display: contents children of its owner only. The clone has to count again
// when it lays out.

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
  const YGNodeRef root = sized(100, 100);
  const YGNodeRef x = YGNodeNew();
  append(root, x);
  append(x, sized(40, 10));
  const YGNodeRef taker = YGNodeNew();
  YGNodeSetChildren(taker, &x, 1);
  YGNodeStyleSetDisplay(x, YGDisplayContents);

  const YGNodeRef fresh = sized(100, 100);
  const YGNodeRef freshX = YGNodeNew();
  YGNodeStyleSetDisplay(freshX, YGDisplayContents);
  append(fresh, freshX);
  append(freshX, sized(40, 10));
  layOut(root, 100);
  layOut(fresh, 100);
  expectSameLayout(root, fresh);

  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(taker);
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

// The walk of layout children flattens by the style of each child, so it holds
// on a node that has not counted again yet
TEST(CloneContents, layout_children_of_a_node_that_has_not_counted) {
  const YGNodeRef root = YGNodeNew();
  const YGNodeRef g = YGNodeNew();
  const YGNodeRef h = YGNodeNew();
  append(root, g);
  append(g, h);
  const YGNodeRef copy = YGNodeClone(root);
  YGNodeStyleSetDisplay(g, YGDisplayContents);

  const auto* const node = facebook::yoga::resolveRef(copy);
  EXPECT_FALSE(node->hasContentsChildren());
  std::vector<const facebook::yoga::Node*> walked;
  for (const auto* child : node->getLayoutChildren()) {
    walked.push_back(child);
  }
  EXPECT_EQ(
      walked,
      std::vector<const facebook::yoga::Node*>{
          facebook::yoga::resolveRef(h)});

  YGNodeFree(copy);
  YGNodeFreeRecursive(root);
}

// A baseline walk can reach a node the clone answers from its cache, which has
// not counted again. It walks the children that the cached positions are for,
// so the node keeps its baseline, as the rule for a clone says
TEST(CloneContents, cached_node_keeps_its_baseline) {
  const auto make = [] {
    const YGNodeRef root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(root, YGAlignBaseline);
    append(root, sized(20, 30));
    const YGNodeRef c = sized(50, 40);
    const YGNodeRef g = YGNodeNew();
    YGNodeStyleSetPadding(g, YGEdgeTop, 7);
    append(root, c);
    append(c, g);
    append(g, sized(10, 10));
    return root;
  };
  const YGNodeRef root = make();
  YGNodeCalculateLayout(root, 200, 100, YGDirectionLTR);
  const YGNodeRef copy = YGNodeClone(root);
  // The copy takes its own c, which answers from the cache and still shares g
  YGNodeCalculateLayout(copy, 205, 100, YGDirectionLTR);
  ASSERT_EQ(YGNodeGetOwner(at(copy, {1})), copy);
  ASSERT_NE(YGNodeGetOwner(at(copy, {1, 0})), at(copy, {1}));
  YGNodeStyleSetDisplay(at(root, {1, 0}), YGDisplayContents);
  YGNodeCalculateLayout(copy, 210, 100, YGDirectionLTR);

  const YGNodeRef unchanged = make();
  YGNodeCalculateLayout(unchanged, 210, 100, YGDirectionLTR);
  expectSameLayout(copy, unchanged);
  EXPECT_FALSE(
      facebook::yoga::resolveRef(at(copy, {1}))->hasContentsChildren());

  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(unchanged);
}
