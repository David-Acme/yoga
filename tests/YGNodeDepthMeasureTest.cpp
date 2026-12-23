/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

#include "util/AllocationCounter.h"

// Depth limits and the 3D measure function. The rules and the case that
// decides each are in nacar/docs/decisions/draft-depth-limits.md.

namespace {

using facebook::yoga::test::countAllocations;

// A box with natural sizes. It shrinks evenly until every bounded axis fits,
// and takes an exact size as it is.
struct Model {
  float width{10};
  float height{10};
  float depth{80};

  // What it was last offered
  int calls{0};
  float offeredWidth{};
  float offeredHeight{};
  float offeredDepth{};
  YGMeasureMode widthMode{};
  YGMeasureMode heightMode{};
  YGMeasureMode depthMode{};
};

float ratio(float available, YGMeasureMode mode, float natural) {
  return mode == YGMeasureModeUndefined || natural <= 0.0f
      ? 1.0f
      : std::min(1.0f, available / natural);
}

YGSize3D fit(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  auto& model = *static_cast<Model*>(YGNodeGetContext(node));
  model.calls++;
  model.offeredWidth = width;
  model.offeredHeight = height;
  model.offeredDepth = depth;
  model.widthMode = widthMode;
  model.heightMode = heightMode;
  model.depthMode = depthMode;
  const float scale = std::min(
      {ratio(width, widthMode, model.width),
       ratio(height, heightMode, model.height),
       ratio(depth, depthMode, model.depth)});
  return {
      widthMode == YGMeasureModeExactly ? width : scale * model.width,
      heightMode == YGMeasureModeExactly ? height : scale * model.height,
      depthMode == YGMeasureModeExactly ? depth : scale * model.depth};
}

// Shrinks with the depth alone, as a model that cannot reflow does
YGSize3D rigid(
    YGNodeConstRef node,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/,
    float depth,
    YGMeasureMode depthMode) {
  return fit(
      node,
      0.0f,
      YGMeasureModeUndefined,
      0.0f,
      YGMeasureModeUndefined,
      depth,
      depthMode);
}

YGSize3D asDeepAsHigh(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode /*widthMode*/,
    float height,
    YGMeasureMode /*heightMode*/,
    float /*depth*/,
    YGMeasureMode /*depthMode*/) {
  return {width, height, height};
}

// Another function, for the tests that replace one
YGSize3D twiceAsDeep(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  YGSize3D size =
      fit(node, width, widthMode, height, heightMode, depth, depthMode);
  size.depth *= 2.0f;
  return size;
}

YGSize flat(
    YGNodeConstRef node,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  auto* const calls = static_cast<int*>(YGNodeGetContext(node));
  ++*calls;
  return {30.0f, 10.0f};
}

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
    const YGNodeRef child = YGNodeNew();
    YGNodeInsertChild(parent, child, YGNodeGetChildCount(parent));
    return child;
  }

  static YGNodeRef add(YGNodeRef parent, Model& model) {
    const YGNodeRef child = add(parent);
    YGNodeSetContext(child, &model);
    YGNodeSetMeasureFunc3D(child, fit);
    return child;
  }

  void layout(float depth = YGUndefined) const {
    YGNodeCalculateLayout3D(root, 200, 100, depth, YGDirectionLTR);
  }
};

#define EXPECT_OFFER(model, mode, depth)    \
  do {                                      \
    EXPECT_EQ((model).depthMode, mode);     \
    EXPECT_EQ((model).offeredDepth, depth); \
  } while (false)

#define EXPECT_NO_OFFER(model)                            \
  do {                                                    \
    EXPECT_EQ((model).depthMode, YGMeasureModeUndefined); \
    EXPECT_TRUE(std::isnan((model).offeredDepth));        \
  } while (false)

} // namespace

TEST(YogaTest, depth_limit_is_none_without_a_depth_around_the_leaf) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  tree.layout();
  EXPECT_NO_OFFER(model);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(tree.root), 80.0f);
}

TEST(YogaTest, depth_limit_reaches_every_child_less_padding) {
  Model first;
  Model second;
  Model cell;
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeBack, 10);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeFront, 10);
  const YGNodeRef one = Tree::add(tree.root, first);
  Tree::add(tree.root, second);
  const YGNodeRef grid = Tree::add(tree.root);
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  Tree::add(grid, cell);
  tree.layout(100);
  EXPECT_OFFER(first, YGMeasureModeAtMost, 80.0f);
  EXPECT_OFFER(second, YGMeasureModeAtMost, 80.0f);
  EXPECT_OFFER(cell, YGMeasureModeAtMost, 80.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(one), 80.0f);
  EXPECT_EQ(YGNodeLayoutGetZ(one), 10.0f);
}

// A model in a shallow window gets smaller, and the row around it adapts
TEST(YogaTest, depth_limit_shrinks_a_model_and_the_row_adapts) {
  Model model{100, 50, 80};
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(tree.root, YGAlignFlexStart);
  const YGNodeRef leaf = Tree::add(tree.root, model);
  const YGNodeRef rest = Tree::add(tree.root);
  YGNodeStyleSetFlexGrow(rest, 1);
  tree.layout(200);
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), 100.0f);
  EXPECT_EQ(YGNodeLayoutGetHeight(leaf), 50.0f);
  EXPECT_EQ(YGNodeLayoutGetWidth(rest), 100.0f);
  tree.layout(40);
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), 50.0f);
  EXPECT_EQ(YGNodeLayoutGetHeight(leaf), 25.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 40.0f);
  EXPECT_EQ(YGNodeLayoutGetWidth(rest), 150.0f);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), 100.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);
}

TEST(YogaTest, depth_limit_passes_a_node_sized_by_its_content_within_bounds) {
  Model model;
  Tree tree;
  const YGNodeRef box = Tree::add(tree.root);
  Tree::add(box, model);
  YGNodeStyleSetMaxDepth(box, 60);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 60.0f);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 60.0f);

  YGNodeStyleSetMaxDepth(box, YGUndefined);
  YGNodeStyleSetMinDepth(box, 150);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 150.0f);
  // A minimum caps nothing
  tree.layout();
  EXPECT_NO_OFFER(model);
}

TEST(YogaTest, depth_limit_minimum_wins_over_maximum_and_padding) {
  Model model{10, 10, 20};
  Tree tree;
  const YGNodeRef box = Tree::add(tree.root);
  const YGNodeRef leaf = Tree::add(box, model);
  YGNodeStyleSetMinDepth(leaf, 70);
  YGNodeStyleSetMaxDepth(leaf, 30);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 70.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 70.0f);

  YGNodeStyleSetMinDepth(leaf, 50);
  YGNodeStyleSetMaxDepth(leaf, YGUndefined);
  tree.layout();
  EXPECT_NO_OFFER(model);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 50.0f);

  YGNodeStyleSetMinDepth(leaf, YGUndefined);
  YGNodeStyleSetMaxDepth(box, 5);
  YGNodeStyleSetDepthPadding(box, YGDepthEdgeBack, 10);
  YGNodeStyleSetDepthPadding(box, YGDepthEdgeFront, 10);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 0.0f);
}

TEST(YogaTest, depth_limit_of_zero_and_of_no_number) {
  constexpr float kInfinity = std::numeric_limits<float>::infinity();
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  for (const float around : {0.0f, -0.0f, -5.0f, -kInfinity}) {
    tree.layout(around);
    if (std::isfinite(around)) {
      EXPECT_OFFER(model, YGMeasureModeAtMost, 0.0f);
      EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 0.0f);
    } else {
      EXPECT_NO_OFFER(model);
    }
  }
  tree.layout(kInfinity);
  EXPECT_NO_OFFER(model);

  YGNodeStyleSetMaxDepth(leaf, 0);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 0.0f);
  YGNodeStyleSetMaxDepth(leaf, -1);
  tree.layout();
  EXPECT_NO_OFFER(model);
}

TEST(YogaTest, depth_that_is_no_number_from_a_measure_function) {
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root);
  for (const float depth :
       {YGUndefined,
        -5.0f,
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::max()}) {
    static float returned;
    returned = depth;
    YGNodeSetMeasureFunc3D(leaf, nullptr);
    YGNodeSetMeasureFunc3D(
        leaf,
        [](YGNodeConstRef /*node*/,
           float /*width*/,
           YGMeasureMode /*widthMode*/,
           float /*height*/,
           YGMeasureMode /*heightMode*/,
           float /*depth*/,
           YGMeasureMode /*depthMode*/) -> YGSize3D {
          return {10.0f, 10.0f, returned};
        });
    for (const float around : {YGUndefined, 100.0f}) {
      tree.layout(around);
      EXPECT_TRUE(std::isfinite(YGNodeLayoutGetDepth(leaf))) << depth;
      EXPECT_GE(YGNodeLayoutGetDepth(leaf), 0.0f) << depth;
      EXPECT_TRUE(std::isfinite(YGNodeLayoutGetDepth(tree.root))) << depth;
      EXPECT_TRUE(std::isfinite(YGNodeLayoutGetZ(leaf))) << depth;
    }
  }
}

TEST(YogaTest, depth_that_is_no_number_is_logged) {
  static int warnings;
  static float returned;
  const YGConfigRef config = YGConfigNew();
  YGConfigSetLogger(
      config,
      [](YGConfigConstRef /*config*/,
         YGNodeConstRef /*node*/,
         YGLogLevel level,
         const char* /*format*/,
         va_list /*args*/) {
        warnings += level == YGLogLevelWarn ? 1 : 0;
        return 0;
      });
  for (const float depth : {10.0f, 0.0f, -5.0f, YGUndefined}) {
    returned = depth;
    warnings = 0;
    const YGNodeRef leaf = YGNodeNewWithConfig(config);
    YGNodeSetMeasureFunc3D(
        leaf,
        [](YGNodeConstRef /*node*/,
           float /*width*/,
           YGMeasureMode /*widthMode*/,
           float /*height*/,
           YGMeasureMode /*heightMode*/,
           float /*depth*/,
           YGMeasureMode /*depthMode*/) -> YGSize3D {
          return {10.0f, 10.0f, returned};
        });
    YGNodeCalculateLayout3D(leaf, 200, 100, YGUndefined, YGDirectionLTR);
    EXPECT_EQ(warnings, depth >= 0.0f ? 0 : 1) << depth;
    YGNodeFree(leaf);
  }
  YGConfigFree(config);
}

TEST(YogaTest, depth_limit_is_exact_where_the_depth_is_known) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  YGNodeStyleSetDepth(leaf, 40);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeExactly, 40.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 40.0f);

  YGNodeStyleSetDepthPadding(leaf, YGDepthEdgeBack, 5);
  YGNodeStyleSetDepthPadding(leaf, YGDepthEdgeFront, 5);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeExactly, 30.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 40.0f);

  YGNodeStyleSetDepthAuto(leaf);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 90.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 90.0f);
}

// Two exact sizes make the 2D layout measure nothing, so the pass after it asks
TEST(YogaTest, depth_of_a_leaf_of_fixed_width_and_height) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  YGNodeStyleSetWidth(leaf, 30);
  YGNodeStyleSetHeight(leaf, 20);
  YGNodeStyleSetDepth(leaf, 40);
  tree.layout(100);
  EXPECT_EQ(model.calls, 0);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 40.0f);

  YGNodeStyleSetDepthAuto(leaf);
  tree.layout(100);
  EXPECT_EQ(model.calls, 1);
  EXPECT_EQ(model.widthMode, YGMeasureModeExactly);
  EXPECT_EQ(model.heightMode, YGMeasureModeExactly);
  EXPECT_EQ(model.offeredWidth, 30.0f);
  EXPECT_EQ(model.offeredHeight, 20.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);

  // Nor is a depth asked for that is known from a percentage or from stretch
  YGNodeStyleSetDepthPercent(leaf, 50);
  tree.layout(100);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 50.0f);
  YGNodeStyleSetDepthAuto(leaf);
  YGNodeStyleSetDepthAlignSelf(leaf, YGDepthAlignStretch);
  tree.layout(100);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 100.0f);
  EXPECT_EQ(model.calls, 1);
}

TEST(YogaTest, depth_limit_from_a_percentage_needs_a_known_depth) {
  Model model;
  Tree tree;
  const YGNodeRef box = Tree::add(tree.root);
  const YGNodeRef leaf = Tree::add(box, model);
  YGNodeStyleSetMaxDepthPercent(leaf, 50);
  tree.layout();
  EXPECT_NO_OFFER(model);
  YGNodeStyleSetMaxDepth(leaf, YGUndefined);
  YGNodeStyleSetMinDepthPercent(leaf, 50);
  tree.layout();
  EXPECT_NO_OFFER(model);
  YGNodeStyleSetMinDepth(leaf, YGUndefined);
  YGNodeStyleSetDepthPercent(leaf, 50);
  tree.layout();
  EXPECT_NO_OFFER(model);

  // The box is sized by its content, so even its limit resolves nothing
  YGNodeStyleSetDepthPaddingPercent(leaf, YGDepthEdgeBack, 10);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 100.0f);

  YGNodeStyleSetDepth(box, 100);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeExactly, 40.0f);
  YGNodeStyleSetDepthAuto(leaf);
  YGNodeStyleSetMaxDepthPercent(leaf, 50);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 40.0f);
}

TEST(YogaTest, depth_limit_of_a_stretched_leaf) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  YGNodeStyleSetDepthAlignItems(tree.root, YGDepthAlignStretch);
  tree.layout(100);
  EXPECT_OFFER(model, YGMeasureModeExactly, 100.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 100.0f);
  // Stretched to a depth that the content gives, which is not known before
  tree.layout();
  EXPECT_NO_OFFER(model);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);
  YGNodeStyleSetMaxDepth(tree.root, 60);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 60.0f);
}

// A percentage of a stretched box sized by its content bounds the depth, but
// only after the 2D layout
TEST(YogaTest, depth_limit_of_a_percentage_of_a_stretched_box) {
  Model model;
  Tree tree;
  const YGNodeRef deep = Tree::add(tree.root);
  YGNodeStyleSetDepth(deep, 100);
  const YGNodeRef box = Tree::add(tree.root);
  YGNodeStyleSetDepthAlignSelf(box, YGDepthAlignStretch);
  const YGNodeRef leaf = Tree::add(box, model);
  YGNodeStyleSetMaxDepthPercent(leaf, 50);
  tree.layout();
  EXPECT_NO_OFFER(model);
  EXPECT_EQ(YGNodeLayoutGetDepth(box), 100.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 50.0f);
}

TEST(YogaTest, depth_limit_of_an_absolute_leaf) {
  Model model;
  Tree tree;
  YGNodeStyleSetDepth(tree.root, 100);
  YGNodeStyleSetDepthPadding(tree.root, YGDepthEdgeBack, 5);
  const YGNodeRef between = Tree::add(tree.root);
  YGNodeStyleSetPositionType(between, YGPositionTypeStatic);
  YGNodeStyleSetDepth(between, 1);
  const YGNodeRef leaf = Tree::add(between, model);
  YGNodeStyleSetPositionType(leaf, YGPositionTypeAbsolute);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 100.0f);
  YGNodeStyleSetDepthPosition(leaf, YGDepthEdgeBack, 10);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 90.0f);
  YGNodeStyleSetDepthPosition(leaf, YGDepthEdgeFront, 20);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeExactly, 70.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 70.0f);
  YGNodeStyleSetDepthPositionAuto(leaf, YGDepthEdgeFront);
  YGNodeStyleSetDepthPositionPercent(leaf, YGDepthEdgeBack, 10);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 90.0f);
  YGNodeStyleSetDepthPosition(leaf, YGDepthEdgeBack, 120);
  tree.layout();
  EXPECT_OFFER(model, YGMeasureModeAtMost, 0.0f);
}

TEST(YogaTest, depth_limit_of_an_absolute_leaf_in_a_box_sized_by_content) {
  Model model;
  Tree tree;
  const YGNodeRef box = Tree::add(tree.root);
  const YGNodeRef flatChild = Tree::add(box);
  YGNodeStyleSetDepth(flatChild, 50);
  const YGNodeRef leaf = Tree::add(box, model);
  YGNodeStyleSetPositionType(leaf, YGPositionTypeAbsolute);
  YGNodeStyleSetDepthPosition(leaf, YGDepthEdgeBack, 10);
  YGNodeStyleSetDepthPosition(leaf, YGDepthEdgeFront, 20);
  tree.layout(200);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 170.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 20.0f);
  // A percentage inset of a depth that is not known takes nothing off
  YGNodeStyleSetDepthPositionPercent(leaf, YGDepthEdgeBack, 10);
  tree.layout(200);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 180.0f);
  tree.layout();
  EXPECT_NO_OFFER(model);
}

TEST(YogaTest, depth_limit_under_display_none_and_contents) {
  Model hidden;
  Model inside;
  Tree tree;
  const YGNodeRef gone = Tree::add(tree.root);
  YGNodeStyleSetDisplay(gone, YGDisplayNone);
  Tree::add(gone, hidden);
  const YGNodeRef group = Tree::add(tree.root);
  YGNodeStyleSetDisplay(group, YGDisplayContents);
  YGNodeStyleSetDepth(group, 10);
  Tree::add(group, inside);
  tree.layout(100);
  EXPECT_EQ(hidden.calls, 0);
  EXPECT_OFFER(inside, YGMeasureModeAtMost, 100.0f);

  // A hidden leaf is offered nothing, so a new limit around it changes nothing,
  // not even above the tree being laid out
  const YGNodeRef below = Tree::add(tree.root);
  const YGNodeRef unseen = Tree::add(below, hidden);
  YGNodeStyleSetDisplay(unseen, YGDisplayNone);
  tree.layout(100);
  YGNodeCalculateLayout3D(below, 200, 100, 50, YGDirectionLTR);
  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  EXPECT_EQ(hidden.calls, 0);
}

// The min-content walk of the automatic minimum size still calls the measure
// function of a display: contents node, so what it is offered has to be that of
// a tree that never showed the node
TEST(YogaTest, depth_limit_of_a_leaf_that_turns_into_contents) {
  const auto width = [](bool shownBefore) {
    SCOPED_TRACE(shownBefore ? "shown before" : "never shown");
    // The automatic minimum size, off by default
    const std::unique_ptr<YGConfig, decltype(&YGConfigFree)> config{
        YGConfigNew(), &YGConfigFree};
    YGConfigSetErrata(config.get(), YGErrataNone);
    Model model{.width = 80, .depth = 80};
    Tree tree;
    YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(tree.root, 10);
    const YGNodeRef item = Tree::add(tree.root);
    YGNodeSetConfig(item, config.get());
    YGNodeSetConfig(tree.root, config.get());
    YGNodeStyleSetFlexBasis(item, 200);
    YGNodeStyleSetFlexShrink(item, 1);
    const YGNodeRef leaf = Tree::add(item, model);
    YGNodeSetMeasureFunc3D(leaf, rigid);
    if (shownBefore) {
      tree.layout(40);
      EXPECT_OFFER(model, YGMeasureModeAtMost, 40.0f);
    }
    YGNodeStyleSetDisplay(leaf, YGDisplayContents);
    model.calls = 0;
    tree.layout(40);
    EXPECT_GT(model.calls, 0);
    EXPECT_NO_OFFER(model);
    return YGNodeLayoutGetWidth(item);
  };
  EXPECT_EQ(width(false), 80.0f);
  EXPECT_EQ(width(true), 80.0f);
}

TEST(YogaTest, depth_limit_of_a_root_that_is_a_leaf) {
  Model model;
  Tree tree;
  YGNodeSetContext(tree.root, &model);
  YGNodeSetMeasureFunc3D(tree.root, fit);
  // Without a height, so that the 2D layout measures it
  YGNodeCalculateLayout3D(tree.root, 200, YGUndefined, 50, YGDirectionLTR);
  EXPECT_OFFER(model, YGMeasureModeExactly, 50.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(tree.root), 50.0f);
  YGNodeCalculateLayout3D(
      tree.root, 200, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_NO_OFFER(model);
  EXPECT_EQ(YGNodeLayoutGetDepth(tree.root), 80.0f);
  // The root is laid out whatever its display
  YGNodeStyleSetDisplay(tree.root, YGDisplayContents);
  YGNodeCalculateLayout3D(tree.root, 200, YGUndefined, 50, YGDirectionLTR);
  EXPECT_OFFER(model, YGMeasureModeExactly, 50.0f);
}

TEST(YogaTest, depth_limit_of_a_clone_leaves_the_original_alone) {
  Model model{10, 10, 200};
  Tree tree;
  const YGNodeRef box = Tree::add(tree.root);
  const YGNodeRef leaf = Tree::add(box, model);
  tree.layout(100);
  const float width = YGNodeLayoutGetWidth(leaf);

  const YGNodeRef clone = YGNodeClone(tree.root);
  YGNodeCalculateLayout3D(clone, 200, 100, 50, YGDirectionLTR);
  const YGNodeRef copy = YGNodeGetChild(YGNodeGetChild(clone, 0), 0);
  EXPECT_NE(copy, leaf);
  EXPECT_EQ(YGNodeLayoutGetDepth(copy), 50.0f);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 100.0f);
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), width);
  EXPECT_FALSE(YGNodeIsDirty(leaf));
  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  const int calls = model.calls;
  tree.layout(100);
  EXPECT_EQ(model.calls, calls);
  YGNodeFreeRecursive(clone);

  const YGNodeRef alone = YGNodeClone(leaf);
  EXPECT_TRUE(YGNodeHasMeasureFunc(alone));
  YGNodeCalculateLayout3D(alone, 200, 100, 60, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetDepth(alone), 60.0f);
  YGNodeFree(alone);
}

TEST(YogaTest, depth_limit_that_changes_dirties_only_its_leaf) {
  Model model;
  int textCalls = 0;
  static int dirtied;
  dirtied = 0;
  const auto count = [](YGNodeConstRef /*node*/) { dirtied++; };
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  const YGNodeRef text = Tree::add(tree.root);
  YGNodeSetContext(text, &textCalls);
  YGNodeSetMeasureFunc(text, flat);
  YGNodeSetDirtiedFunc(tree.root, count);
  YGNodeSetDirtiedFunc(leaf, count);
  tree.layout(100);
  int calls = model.calls;
  const int texts = textCalls;
  dirtied = 0;

  tree.layout(100);
  EXPECT_EQ(model.calls, calls) << "a clean tree measures nothing";
  EXPECT_EQ(textCalls, texts);

  tree.layout(50);
  EXPECT_GT(model.calls, calls);
  EXPECT_EQ(textCalls, texts);
  EXPECT_EQ(dirtied, 0);
  EXPECT_FALSE(YGNodeIsDirty(leaf));
  EXPECT_FALSE(YGNodeIsDirty(tree.root));
  calls = model.calls;

  // A depth style leaves the 2D tree clean, and the limit still arrives
  YGNodeStyleSetMaxDepth(leaf, 10);
  EXPECT_FALSE(YGNodeIsDirty(leaf));
  tree.layout(50);
  EXPECT_GT(model.calls, calls);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 10.0f);
  EXPECT_EQ(dirtied, 0);
  // The callbacks are still there
  YGNodeMarkDirty(leaf);
  EXPECT_EQ(dirtied, 2);
}

TEST(YogaTest, depth_limit_in_a_subtree_marks_the_nodes_above_it) {
  Model model;
  Tree tree;
  const YGNodeRef sub = Tree::add(tree.root);
  Tree::add(sub, model);
  tree.layout(100);
  YGNodeCalculateLayout3D(sub, 200, 100, 50, YGDirectionLTR);
  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  EXPECT_FALSE(YGNodeIsDirty(sub));
}

TEST(YogaTest, depth_limit_of_a_2d_layout_is_that_of_the_last_3d_one) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
  EXPECT_NO_OFFER(model);
  tree.layout(40);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 40.0f);
  const int calls = model.calls;
  YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
  EXPECT_EQ(model.calls, calls);
  YGNodeMarkDirty(leaf);
  YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
  EXPECT_GT(model.calls, calls);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 40.0f);
}

// The limit is what a 2D layout offers until the next 3D one, so a new 3D
// function inherits it. A leaf that was not 3D has none to give
TEST(YogaTest, depth_limit_is_kept_by_a_change_of_3d_function) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  tree.layout(40);
  YGNodeSetMeasureFunc3D(leaf, rigid);
  YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
  EXPECT_OFFER(model, YGMeasureModeAtMost, 40.0f);

  for (const YGMeasureFunc between : {YGMeasureFunc{flat}, YGMeasureFunc{}}) {
    tree.layout(40);
    YGNodeSetMeasureFunc(leaf, between);
    YGNodeSetMeasureFunc3D(leaf, fit);
    YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
    EXPECT_NO_OFFER(model);
  }
}

// The function is asked after the 2D layout, with the content box of the node
// as laid out, which the host draws. The unrounded size that 2D keeps can
// depend on the layouts before it.
TEST(YogaTest, depth_is_asked_at_the_content_box_as_laid_out) {
  Model models[3];
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(tree.root, 100);
  YGNodeRef leaves[3];
  for (size_t i = 0; i < 3; i++) {
    leaves[i] = Tree::add(tree.root, models[i]);
    YGNodeStyleSetFlexGrow(leaves[i], 1);
    YGNodeStyleSetFlexBasis(leaves[i], 0);
    YGNodeStyleSetPadding(leaves[i], YGEdgeHorizontal, 1);
  }
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetWidth(leaves[1]), 34.0f);
  for (size_t i = 0; i < 3; i++) {
    EXPECT_EQ(models[i].widthMode, YGMeasureModeExactly);
    EXPECT_EQ(models[i].heightMode, YGMeasureModeExactly);
    EXPECT_EQ(models[i].offeredWidth, YGNodeLayoutGetWidth(leaves[i]) - 2);
    EXPECT_EQ(models[i].offeredHeight, 100.0f);
  }
}

TEST(YogaTest, depth_of_a_leaf_is_kept_until_the_node_is_marked_dirty) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  YGNodeStyleSetWidth(leaf, 30);
  YGNodeStyleSetHeight(leaf, 20);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);

  model.depth = 60;
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);
  EXPECT_EQ(model.calls, 1);
  YGNodeMarkDirty(leaf);
  // Also where a 2D layout cleans the node before the next 3D one
  YGNodeCalculateLayout(tree.root, 200, 100, YGDirectionLTR);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 60.0f);
  EXPECT_EQ(model.calls, 2);

  YGNodeStyleSetWidth(leaf, 31);
  tree.layout();
  EXPECT_EQ(model.calls, 3);
  YGNodeStyleSetHeight(leaf, 21);
  tree.layout();
  EXPECT_EQ(model.calls, 4);
  YGNodeCalculateLayout3D(tree.root, 200, 100, YGUndefined, YGDirectionRTL);
  EXPECT_EQ(model.calls, 5);
}

// A box can change around a leaf that stays clean
TEST(YogaTest, depth_of_a_leaf_follows_a_box_that_stretches) {
  Tree tree;
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetHeight(tree.root, 40);
  const YGNodeRef leaf = Tree::add(tree.root);
  YGNodeStyleSetWidth(leaf, 30);
  YGNodeSetMeasureFunc3D(leaf, asDeepAsHigh);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 40.0f);

  YGNodeStyleSetHeight(tree.root, 70);
  EXPECT_FALSE(YGNodeIsDirty(leaf));
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 70.0f);
}

// A node taken out of its parent is dirty already, and YGNodeMarkDirty is then
// the only word that its content changed
TEST(YogaTest, depth_of_a_leaf_marked_dirty_while_out_of_the_tree) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 80.0f);

  YGNodeRemoveChild(tree.root, leaf);
  EXPECT_TRUE(YGNodeIsDirty(leaf));
  model.depth = 60;
  YGNodeMarkDirty(leaf);
  YGNodeInsertChild(tree.root, leaf, 0);
  tree.layout();
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 60.0f);
}

// With FlexBasisKeptBetweenPasses a basis measured from content outlives its
// layout, so marking a leaf whose limit changed has to drop it
TEST(YogaTest, depth_limit_that_changes_drops_a_kept_flex_basis) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataFlexBasisKeptBetweenPasses);
  Model model;
  model.width = 100;
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  const YGNodeRef leaf = YGNodeNewWithConfig(config);
  const YGNodeRef other = YGNodeNewWithConfig(config);
  for (const YGNodeRef child : {leaf, other}) {
    YGNodeStyleSetFlexBasis(child, 0);
    YGNodeStyleSetFlexGrow(child, 1);
    YGNodeInsertChild(root, child, YGNodeGetChildCount(root));
  }
  YGNodeSetContext(leaf, &model);
  YGNodeSetMeasureFunc3D(leaf, fit);

  YGNodeCalculateLayout3D(root, YGUndefined, 100, 40, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), 50.0f);
  YGNodeCalculateLayout3D(root, 300, 100, 80, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), 150.0f);
  EXPECT_EQ(YGNodeLayoutGetWidth(other), 150.0f);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(YogaTest, depth_of_a_leaf_follows_its_config) {
  Model model;
  const YGConfigRef config = YGConfigNew();
  const YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 30);
  YGNodeStyleSetHeight(root, 20);
  YGNodeSetContext(root, &model);
  YGNodeSetMeasureFunc3D(root, fit);
  YGNodeCalculateLayout3D(root, 200, 100, YGUndefined, YGDirectionLTR);
  YGConfigSetPointScaleFactor(config, 3.0f);
  model.depth = 60;
  YGNodeCalculateLayout3D(root, 200, 100, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetDepth(root), 60.0f);
  YGNodeFree(root);
  YGConfigFree(config);
}

TEST(YogaTest, depth_measure_function_is_the_one_measure_function) {
  Model model;
  int textCalls = 0;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root);
  YGNodeSetContext(leaf, &textCalls);
  YGNodeSetMeasureFunc(leaf, flat);
  tree.layout();
  YGNodeSetContext(leaf, &model);
  YGNodeSetMeasureFunc3D(leaf, fit);
  EXPECT_TRUE(YGNodeIsDirty(leaf));
  EXPECT_TRUE(YGNodeHasMeasureFunc(leaf));
  EXPECT_EQ(YGNodeGetNodeType(leaf), YGNodeTypeText);
  tree.layout(50);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 50.0f);

  YGNodeSetMeasureFunc3D(leaf, fit);
  EXPECT_FALSE(YGNodeIsDirty(leaf));
  YGNodeSetMeasureFunc3D(leaf, twiceAsDeep);
  EXPECT_TRUE(YGNodeIsDirty(leaf));
  tree.layout(50);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 100.0f);

  // The 2D function replaces it, and the depth goes with it
  const int calls = model.calls;
  YGNodeSetContext(leaf, &textCalls);
  YGNodeSetMeasureFunc(leaf, flat);
  YGNodeMarkDirty(leaf);
  tree.layout(50);
  EXPECT_EQ(model.calls, calls);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 0.0f);

  for (const bool through3D : {false, true}) {
    YGNodeSetContext(leaf, &model);
    YGNodeSetMeasureFunc3D(leaf, fit);
    tree.layout(50);
    if (through3D) {
      YGNodeSetMeasureFunc3D(leaf, nullptr);
    } else {
      YGNodeSetMeasureFunc(leaf, nullptr);
      YGNodeSetMeasureFunc3D(leaf, nullptr);
    }
    EXPECT_FALSE(YGNodeHasMeasureFunc(leaf)) << through3D;
    EXPECT_EQ(YGNodeGetNodeType(leaf), YGNodeTypeDefault) << through3D;
  }
  EXPECT_TRUE(YGNodeIsDirty(leaf));
}

TEST(YogaTest, depth_measure_function_and_the_other_tree_calls) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);

  const YGNodeRef styled = YGNodeNew();
  YGNodeCopyStyle(styled, leaf);
  EXPECT_FALSE(YGNodeHasMeasureFunc(styled));
  YGNodeFree(styled);

  const YGNodeRef child = YGNodeNew();
  EXPECT_THROW(YGNodeInsertChild(leaf, child, 0), std::logic_error);
  YGNodeFree(child);
  EXPECT_THROW(YGNodeSetMeasureFunc3D(tree.root, fit), std::logic_error);

  YGNodeRemoveChild(tree.root, leaf);
  YGNodeReset(leaf);
  EXPECT_FALSE(YGNodeHasMeasureFunc(leaf));
  YGNodeInsertChild(tree.root, leaf, 0);
  tree.layout(50);
  EXPECT_EQ(model.calls, 0);
  EXPECT_EQ(YGNodeLayoutGetDepth(leaf), 0.0f);
}

// A clone that got another function does not lay out as the node it replaces
TEST(YogaTest, depth_measure_function_of_a_clone_swapped_in) {
  Model model;
  Tree tree;
  const YGNodeRef leaf = Tree::add(tree.root, model);
  tree.layout(50);
  const YGNodeRef copy = YGNodeClone(leaf);
  YGNodeSetMeasureFunc3D(copy, twiceAsDeep);
  YGNodeSwapChild(tree.root, copy, 0);
  EXPECT_TRUE(YGNodeIsDirty(tree.root));
  tree.layout(50);
  EXPECT_EQ(YGNodeLayoutGetDepth(copy), 100.0f);
  YGNodeFree(leaf);
}

TEST(YogaTest, depth_limits_allocate_nothing) {
  Model model;
  Tree tree;
  const YGNodeRef box = Tree::add(tree.root);
  Tree::add(box, model);
  Tree::add(box, model);
  tree.layout(100);
  const auto count = countAllocations([&] {
    tree.layout(50);
    tree.layout(50);
    tree.layout();
    tree.layout(100);
  });
  EXPECT_EQ(count.allocations, 0u);
}

namespace {

// Text that wraps, as a 2D function and as a 3D one that ignores the depth
YGSize text(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float wanted =
      widthMode == YGMeasureModeUndefined ? 97.0f : std::min(97.0f, width);
  const float lines = std::ceil(97.0f / std::max(wanted, 1.0f));
  return {
      widthMode == YGMeasureModeExactly ? width : wanted,
      heightMode == YGMeasureModeExactly ? height : 9.0f * lines};
}

YGSize3D textWithDepth(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float /*depth*/,
    YGMeasureMode /*depthMode*/) {
  const YGSize size = text(node, width, widthMode, height, heightMode);
  return {size.width, size.height, 3.0f};
}

std::vector<uint32_t> boxes(YGNodeRef node) {
  std::vector<uint32_t> result;
  for (const float value :
       {YGNodeLayoutGetLeft(node),
        YGNodeLayoutGetTop(node),
        YGNodeLayoutGetRight(node),
        YGNodeLayoutGetBottom(node),
        YGNodeLayoutGetWidth(node),
        YGNodeLayoutGetHeight(node)}) {
    result.push_back(std::bit_cast<uint32_t>(value));
  }
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    const auto child = boxes(YGNodeGetChild(node, i));
    result.insert(result.end(), child.begin(), child.end());
  }
  return result;
}

void buildTexts(Tree& tree, bool solid) {
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(tree.root, YGWrapWrap);
  for (int i = 0; i < 6; i++) {
    const YGNodeRef box = Tree::add(tree.root);
    YGNodeStyleSetPadding(box, YGEdgeAll, 1.3f * static_cast<float>(i % 3));
    if (i % 2 == 0) {
      YGNodeStyleSetFlexDirection(box, YGFlexDirectionRow);
    } else {
      YGNodeStyleSetMaxWidth(box, 41.7f);
    }
    for (int j = 0; j <= i % 3; j++) {
      const YGNodeRef leaf = Tree::add(box);
      YGNodeStyleSetFlexShrink(leaf, static_cast<float>(j % 2));
      if (j == 2) {
        YGNodeStyleSetPositionType(leaf, YGPositionTypeAbsolute);
      }
      if (solid) {
        YGNodeSetMeasureFunc3D(leaf, textWithDepth);
      } else {
        YGNodeSetMeasureFunc(leaf, text);
      }
    }
  }
}

} // namespace

TEST(YogaTest, depth_measure_function_that_ignores_depth_lays_out_as_2d) {
  for (const float width : {300.0f, 133.3f, 61.5f}) {
    for (const float depth : {YGUndefined, 50.0f, 0.0f}) {
      Tree twoD;
      Tree threeD;
      buildTexts(twoD, false);
      buildTexts(threeD, true);
      YGNodeCalculateLayout(twoD.root, width, YGUndefined, YGDirectionLTR);
      YGNodeCalculateLayout3D(
          threeD.root, width, YGUndefined, depth, YGDirectionLTR);
      EXPECT_EQ(boxes(threeD.root), boxes(twoD.root)) << width << " " << depth;
    }
  }
}
