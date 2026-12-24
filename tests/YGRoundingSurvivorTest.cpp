/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

namespace {

struct Config {
  YGConfigRef ref = YGConfigNew();

  Config(float pointScaleFactor, bool earlierRounding = false) {
    YGConfigSetPointScaleFactor(ref, pointScaleFactor);
    if (earlierRounding) {
      YGConfigSetErrata(ref, YGErrataPixelGridRoundingFeedsLayout);
    }
  }
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;
  ~Config() {
    YGConfigFree(ref);
  }
};

YGNodeRef addChild(YGNodeRef parent, const Config& config) {
  YGNodeRef node = YGNodeNewWithConfig(config.ref);
  YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
  return node;
}

void layout(YGNodeRef root, float ownerWidth = YGUndefined) {
  YGNodeCalculateLayout(root, ownerWidth, YGUndefined, YGDirectionLTR);
}

// A Text node whose left edge is a third of a pixel grid step that float
// stores just below it, so that rounding it a second time floors it again.
constexpr float FAR_TEXT_LEFT = 2000.7F;
constexpr float FAR_TEXT_PUBLIC_LEFT = 6002.0F / 3.0F;

YGNodeRef addFarText(YGNodeRef parent, const Config& config) {
  YGNodeRef text = addChild(parent, config);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetMargin(text, YGEdgeLeft, FAR_TEXT_LEFT);
  YGNodeStyleSetWidth(text, 10);
  YGNodeStyleSetHeight(text, 10);
  return text;
}

// Root, a static box, a static box at a fractional position, an absolute box
// placed by the root, and a sibling whose change lays the root out again while
// the static boxes are answered from their cache.
struct ContainingBlock {
  YGNodeRef root;
  YGNodeRef inner;
  YGNodeRef absolute;
  YGNodeRef sibling;

  ContainingBlock(const Config& config, float innerLeft) {
    root = YGNodeNewWithConfig(config.ref);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef outer = addChild(root, config);
    YGNodeStyleSetPositionType(outer, YGPositionTypeStatic);
    YGNodeStyleSetHeight(outer, 20);
    inner = addChild(outer, config);
    YGNodeStyleSetPositionType(inner, YGPositionTypeStatic);
    YGNodeStyleSetMargin(inner, YGEdgeLeft, innerLeft);
    YGNodeStyleSetHeight(inner, 10);
    absolute = addChild(inner, config);
    YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(absolute, YGEdgeLeft, 10.2F);
    YGNodeStyleSetWidth(absolute, 5);
    YGNodeStyleSetHeight(absolute, 5);
    sibling = addChild(root, config);
    YGNodeStyleSetHeight(sibling, 10);
  }
  ContainingBlock(const ContainingBlock&) = delete;
  ContainingBlock& operator=(const ContainingBlock&) = delete;
  ~ContainingBlock() {
    YGNodeFreeRecursive(root);
  }
};

} // namespace

TEST(YogaTest, rounding_cached_root_rounds_its_child_when_it_moves_sideways) {
  const Config config{1};
  YGNodeRef root = YGNodeNewWithConfig(config.ref);
  YGNodeStyleSetWidth(root, 50);
  YGNodeStyleSetPositionPercent(root, YGEdgeLeft, 1);
  YGNodeRef child = addChild(root, config);
  YGNodeStyleSetMargin(child, YGEdgeLeft, 0.2F);
  YGNodeStyleSetWidth(child, 10);
  YGNodeStyleSetHeight(child, 10);

  layout(root, 100);
  EXPECT_EQ(YGNodeLayoutGetLeft(child), 0);
  layout(root, 140);
  EXPECT_EQ(YGNodeLayoutGetLeft(child), 1);

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_text_size_within_tolerance_of_a_pixel_is_whole) {
  const Config config{1};
  YGNodeRef root = YGNodeNewWithConfig(config.ref);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef text = addChild(root, config);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetMargin(text, YGEdgeLeft, 0.5F);
  YGNodeStyleSetMargin(text, YGEdgeTop, 0.5F);
  YGNodeStyleSetWidth(text, 10.00002F);
  YGNodeStyleSetHeight(text, 10.00002F);

  layout(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(text), 10);
  EXPECT_EQ(YGNodeLayoutGetHeight(text), 10);

  YGNodeFreeRecursive(root);
}

// 128.03 is 12803 pixels at a scale of 100, but its nearest float is further
// than the 0.0001 snap tolerance from that once scaled.
TEST(YogaTest, rounding_text_size_nearest_to_a_whole_pixel_is_whole) {
  const Config config{100};
  YGNodeRef root = YGNodeNewWithConfig(config.ref);
  YGNodeStyleSetWidth(root, 200);
  YGNodeRef text = addChild(root, config);
  YGNodeSetNodeType(text, YGNodeTypeText);
  YGNodeStyleSetMargin(text, YGEdgeLeft, 0.005F);
  YGNodeStyleSetMargin(text, YGEdgeTop, 0.005F);
  YGNodeStyleSetWidth(text, 128.03F);
  YGNodeStyleSetHeight(text, 128.03F);

  layout(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(text), 128.03F);
  EXPECT_EQ(YGNodeLayoutGetHeight(text), 128.03F);

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_text_box_runs_from_floored_to_ceiled_edges) {
  for (const bool earlierRounding : {false, true}) {
    const Config config{1, earlierRounding};
    YGNodeRef root = YGNodeNewWithConfig(config.ref);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef text = addChild(root, config);
    YGNodeSetNodeType(text, YGNodeTypeText);
    YGNodeStyleSetMargin(text, YGEdgeLeft, 0.7F);
    YGNodeStyleSetMargin(text, YGEdgeTop, 0.7F);
    YGNodeStyleSetWidth(text, 10.5F);
    YGNodeStyleSetHeight(text, 10.5F);

    layout(root);
    EXPECT_EQ(YGNodeLayoutGetLeft(text), 0) << earlierRounding;
    EXPECT_EQ(YGNodeLayoutGetTop(text), 0) << earlierRounding;
    EXPECT_EQ(YGNodeLayoutGetWidth(text), 12) << earlierRounding;
    EXPECT_EQ(YGNodeLayoutGetHeight(text), 12) << earlierRounding;

    YGNodeFreeRecursive(root);
  }
}

TEST(YogaTest, rounding_cached_subtree_that_moves_rounds_its_unrounded_width) {
  const Config config{1};
  YGNodeRef root = YGNodeNewWithConfig(config.ref);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 100);
  YGNodeRef spacer = addChild(root, config);
  YGNodeRef box = addChild(root, config);
  YGNodeStyleSetWidth(box, 20);
  YGNodeStyleSetHeight(box, 10);
  YGNodeRef child = addChild(box, config);
  YGNodeStyleSetWidth(child, 10.4F);

  layout(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(child), 10);
  YGNodeStyleSetWidth(spacer, 0.3F);
  layout(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(child), 11);

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_absolute_child_of_a_cached_static_box_stays_put) {
  const Config config{1};
  const ContainingBlock tree{config, 0.4F};

  layout(tree.root);
  EXPECT_EQ(YGNodeLayoutGetLeft(tree.absolute), 10);
  YGNodeStyleSetHeight(tree.sibling, 12);
  layout(tree.root);
  EXPECT_EQ(YGNodeLayoutGetLeft(tree.absolute), 10);
}

TEST(YogaTest, rounding_errata_layout_reads_the_rounded_position) {
  const Config config{1, true};
  const ContainingBlock tree{config, 0.6F};

  layout(tree.root);
  EXPECT_EQ(YGNodeLayoutGetLeft(tree.inner), 1);
  EXPECT_EQ(YGNodeLayoutGetLeft(tree.absolute), 10);
  YGNodeStyleSetHeight(tree.sibling, 12);
  layout(tree.root);
  EXPECT_EQ(YGNodeLayoutGetLeft(tree.absolute), 9);
}

TEST(YogaTest, rounding_errata_leaves_the_subtree_of_a_moved_cached_root) {
  const Config config{3, true};
  YGNodeRef root = YGNodeNewWithConfig(config.ref);
  YGNodeStyleSetWidth(root, 3000);
  YGNodeStyleSetPositionPercent(root, YGEdgeLeft, 1);
  YGNodeRef text = addFarText(root, config);

  layout(root, 100);
  EXPECT_EQ(YGNodeLayoutGetLeft(text), FAR_TEXT_PUBLIC_LEFT);
  layout(root, 140);
  EXPECT_EQ(YGNodeLayoutGetLeft(text), FAR_TEXT_PUBLIC_LEFT);

  YGNodeFreeRecursive(root);
}

TEST(YogaTest, rounding_errata_does_not_write_a_shared_node) {
  const Config config{3, true};
  YGNodeRef root = YGNodeNewWithConfig(config.ref);
  YGNodeStyleSetWidth(root, 3000);
  YGNodeRef box = addChild(addChild(root, config), config);
  YGNodeRef text = addFarText(box, config);
  layout(root);

  YGNodeRef clone = YGNodeClone(root);
  // Only the clone root is laid out again: the text stays shared.
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 5);
  layout(clone);
  EXPECT_EQ(YGNodeLayoutGetLeft(text), FAR_TEXT_PUBLIC_LEFT);

  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(root);
}
