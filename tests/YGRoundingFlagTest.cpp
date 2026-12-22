/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// An embedder starts at the root and copies public values only through nodes
// that have the new layout flag, so rounding must flag what it changes and the
// way to it. A layout answered from the cache must not change public values.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <vector>

namespace {

using Box = std::array<uint32_t, 4>;
// Keyed by the position in the tree, so that it also serves a clone of the tree
using View = std::map<std::vector<size_t>, Box>;

Box boxOf(YGNodeConstRef node) {
  return {
      std::bit_cast<uint32_t>(YGNodeLayoutGetLeft(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetTop(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetWidth(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetHeight(node))};
}

// What an embedder does after a layout
void read(YGNodeRef node, View& view, std::vector<size_t> at = {}) {
  if (!YGNodeGetHasNewLayout(node)) {
    return;
  }
  YGNodeSetHasNewLayout(node, false);
  view[at] = boxOf(node);
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    at.push_back(i);
    read(YGNodeGetChild(node, i), view, at);
    at.pop_back();
  }
}

// The nodes whose public values the embedder's copy does not have
int stale(YGNodeRef node, const View& view, std::vector<size_t> at = {}) {
  const auto seen = view.find(at);
  int count = seen == view.end() || seen->second != boxOf(node) ? 1 : 0;
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    at.push_back(i);
    count += stale(YGNodeGetChild(node, i), view, at);
    at.pop_back();
  }
  return count;
}

void layout(YGNodeRef root, float width = YGUndefined) {
  YGNodeCalculateLayout(root, width, YGUndefined, YGDirectionLTR);
}

YGNodeRef
addBox(YGNodeRef parent, float width, float height, YGConfigRef config) {
  YGNodeRef node = YGNodeNewWithConfig(config);
  if (!YGFloatIsUndefined(width)) {
    YGNodeStyleSetWidth(node, width);
  }
  if (!YGFloatIsUndefined(height)) {
    YGNodeStyleSetHeight(node, height);
  }
  YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
  return node;
}

// A row of a spacer and a column that holds a box with one child, so that the
// spacer's width moves a subtree that is answered from its cache
struct Moved {
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeRef spacer;
  YGNodeRef column;
  YGNodeRef box;
  YGNodeRef inside;

  explicit Moved(bool throughContents = false) {
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, 200);
    YGNodeStyleSetHeight(root, 50);
    spacer = addBox(root, 10, YGUndefined, config);
    column = addBox(root, 50.5F, YGUndefined, config);
    YGNodeRef holder = column;
    if (throughContents) {
      holder = addBox(column, YGUndefined, YGUndefined, config);
      YGNodeStyleSetDisplay(holder, YGDisplayContents);
    }
    box = addBox(holder, 20.3F, 10, config);
    YGNodeStyleSetMargin(box, YGEdgeLeft, 1.2F);
    inside = addBox(box, 7.4F, 5, config);
  }
  Moved(const Moved&) = delete;
  Moved& operator=(const Moved&) = delete;
  ~Moved() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  void moveBy(float part, View& view) {
    layout(root);
    read(root, view);
    YGNodeStyleSetWidth(spacer, 10 + part);
    layout(root);
  }
};

TEST(YogaTest, rounding_flags_what_it_changes_below_a_cached_subtree) {
  Moved tree;
  View view;
  tree.moveBy(0.3F, view);
  EXPECT_TRUE(YGNodeGetHasNewLayout(tree.box));
  EXPECT_TRUE(YGNodeGetHasNewLayout(tree.inside));
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
}

TEST(YogaTest, rounding_flags_a_display_contents_node_on_the_way) {
  Moved tree{true};
  View view;
  tree.moveBy(0.3F, view);
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
}

// Flags left set below a display: contents node without one say nothing about
// the way to it
TEST(YogaTest, rounding_flags_a_display_contents_node_above_flagged_boxes) {
  Moved tree{true};
  View view;
  layout(tree.root);
  read(tree.root, view);
  YGNodeSetHasNewLayout(tree.box, true);
  YGNodeSetHasNewLayout(tree.inside, true);
  YGNodeStyleSetWidth(tree.spacer, 10.3F);
  layout(tree.root);
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
}

TEST(YogaTest, rounding_leaves_the_flag_of_a_box_it_does_not_change) {
  Moved tree;
  View view;
  // By a whole pixel the box keeps its values, and so does what it holds
  tree.moveBy(1, view);
  EXPECT_FALSE(YGNodeGetHasNewLayout(tree.box));
  EXPECT_FALSE(YGNodeGetHasNewLayout(tree.inside));
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
  // By a part of a pixel that changes nothing below the column
  YGNodeStyleSetWidth(tree.spacer, 11.01F);
  layout(tree.root);
  EXPECT_FALSE(YGNodeGetHasNewLayout(tree.box));
  EXPECT_FALSE(YGNodeGetHasNewLayout(tree.inside));
}

TEST(YogaTest, rounding_flags_the_child_of_a_cached_root_that_moves) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 50.4F);
  YGNodeStyleSetHeight(root, 50);
  YGNodeStyleSetPositionPercent(root, YGEdgeLeft, 1);
  YGNodeRef box = YGNodeNew();
  YGNodeStyleSetWidth(box, 20.3F);
  YGNodeStyleSetHeight(box, 10);
  YGNodeInsertChild(root, box, 0);
  View view;
  layout(root, 100);
  read(root, view);
  layout(root, 130);
  EXPECT_TRUE(YGNodeGetHasNewLayout(box));
  read(root, view);
  EXPECT_EQ(stale(root, view), 0);
  YGNodeFreeRecursive(root);
}

// A box at another scale is rounded from the origin, so a whole pixel of its
// parent is not one of its own
TEST(YogaTest, rounding_flags_a_change_at_another_scale_below_a_moved_box) {
  Moved tree;
  YGConfigRef other = YGConfigNew();
  YGConfigSetPointScaleFactor(other, 1.5F);
  YGNodeSetConfig(tree.inside, other);
  View view;
  tree.moveBy(1, view);
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
  YGNodeSetConfig(tree.inside, tree.config);
  YGConfigFree(other);
}

// The box inside keeps its part of its own pixel, so its subtree is skipped,
// while the edge it is measured from moves by another part
TEST(YogaTest, rounding_flags_a_skipped_box_that_changes_at_another_scale) {
  Moved tree;
  YGConfigRef other = YGConfigNew();
  YGConfigSetPointScaleFactor(other, 2);
  YGNodeSetConfig(tree.inside, other);
  YGNodeRef deepest = addBox(tree.inside, 3, 2, other);
  View view;
  tree.moveBy(0.5F, view);
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
  YGNodeSetConfig(deepest, tree.config);
  YGNodeSetConfig(tree.inside, tree.config);
  YGConfigFree(other);
}

// A flag that was left set below a node without one says nothing about the way
// to it
TEST(YogaTest, rounding_flags_the_way_to_a_node_that_still_has_the_flag) {
  Moved tree;
  YGConfigRef other = YGConfigNew();
  YGConfigSetPointScaleFactor(other, 1.5F);
  YGNodeSetConfig(tree.inside, other);
  View view;
  layout(tree.root);
  read(tree.root, view);
  YGNodeSetHasNewLayout(tree.inside, true);
  YGNodeStyleSetWidth(tree.spacer, 11);
  layout(tree.root);
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
  YGNodeSetConfig(tree.inside, tree.config);
  YGConfigFree(other);
}

// Rounding clones a node that another tree shares before it changes it
TEST(YogaTest, rounding_flags_the_way_to_a_shared_node_it_clones) {
  Moved tree;
  View view;
  layout(tree.root);
  read(tree.root, view);
  YGNodeRef clone = YGNodeClone(tree.root);
  View cloned = view;
  // The clone takes its own spacer before it changes it
  YGNodeRef spacer = YGNodeClone(tree.spacer);
  YGNodeSwapChild(clone, spacer, 0);
  YGNodeStyleSetWidth(spacer, 10.3F);
  layout(clone);
  read(clone, cloned);
  EXPECT_EQ(stale(clone, cloned), 0);
  YGNodeRef column = YGNodeGetChild(clone, 1);
  EXPECT_NE(YGNodeGetChild(column, 0), tree.box);
  EXPECT_EQ(stale(tree.root, view), 0);
  YGNodeFreeRecursive(clone);
}

// An owned node that is laid out on its own and answered from its cache keeps
// the public values it has
TEST(YogaTest, cached_layout_of_an_owned_node_keeps_its_rounded_size) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef box = YGNodeNew();
  YGNodeInsertChild(root, box, 0);
  YGNodeStyleSetWidth(box, 33.4F);
  YGNodeStyleSetHeight(box, 10.4F);
  YGNodeCalculateLayout(box, 100, 100, YGDirectionLTR);
  const Box first = boxOf(box);
  EXPECT_EQ(YGNodeLayoutGetWidth(box), 33);
  YGNodeCalculateLayout(box, 100, 100, YGDirectionLTR);
  EXPECT_EQ(boxOf(box), first);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, cached_layout_of_an_owned_node_keeps_the_values_of_its_owner) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 100);
  YGNodeStyleSetPadding(root, YGEdgeLeft, 0.5F);
  YGNodeRef box = YGNodeNew();
  YGNodeInsertChild(root, box, 0);
  YGNodeStyleSetWidth(box, 33.4F);
  YGNodeStyleSetHeight(box, 10.4F);
  layout(root);
  const Box owners = boxOf(box);
  YGNodeCalculateLayout(box, 100, 100, YGDirectionLTR);
  EXPECT_EQ(boxOf(box), owners);
  YGNodeFreeRecursive(root);
}

// An inner layout writes values from another origin, and the next layout of the
// root rounds them without laying anything out
TEST(YogaTest, rounding_flags_hold_through_a_layout_of_an_inner_node) {
  Moved tree;
  View view;
  layout(tree.root);
  read(tree.root, view);
  layout(tree.column);
  read(tree.column, view, {1});
  layout(tree.root);
  read(tree.root, view);
  EXPECT_EQ(stale(tree.root, view), 0);
}

// A grid lays out a baseline aligned item even when the grid is only measured.
// Here the box that holds the grid is then answered from its cache, so nothing
// says that the grid was laid out.
TEST(YogaTest, rounding_flags_the_way_to_an_item_of_a_measured_grid) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef box = YGNodeNew();
  YGNodeStyleSetAlignSelf(box, YGAlignFlexStart);
  YGNodeStyleSetFlexShrink(box, 1);
  YGNodeInsertChild(root, box, 0);
  YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 1);
  YGNodeStyleSetGridTemplateColumn(grid, 0, YGGridTrackTypePercent, 50);
  YGNodeStyleSetHeightPercent(grid, 50);
  YGNodeInsertChild(box, grid, 0);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetAlignSelf(item, YGAlignBaseline);
  YGNodeStyleSetPaddingPercent(item, YGEdgeTop, 10);
  // Whole numbers, so that rounding does not change what the grid wrote
  YGNodeSetMeasureFunc(
      item,
      [](YGNodeConstRef,
         float width,
         YGMeasureMode widthMode,
         float height,
         YGMeasureMode heightMode) {
        return YGSize{
            widthMode == YGMeasureModeUndefined ? 60.0F
                : widthMode == YGMeasureModeExactly
                ? width
                : std::floor(std::min(width, 60.0F)),
            heightMode == YGMeasureModeExactly        ? height
                : widthMode == YGMeasureModeUndefined ? 7.0F
                                                      : 56.0F};
      });
  YGNodeInsertChild(grid, item, 0);
  View view;
  YGNodeCalculateLayout(root, YGUndefined, 100, YGDirectionLTR);
  read(root, view);
  YGNodeCalculateLayout(root, 80, 100, YGDirectionLTR);
  read(root, view);
  EXPECT_EQ(stale(root, view), 0);
  YGNodeFreeRecursive(root);
}

// A random tree that goes through random changes. Every draw is a statement of
// its own, so that every compiler draws the same tree.
class RandomTree {
 public:
  explicit RandomTree(uint32_t seed) : random_(seed) {
    constexpr std::array<float, 4> scales{1, 2, 1.5F, 3};
    YGConfigSetPointScaleFactor(config_, scales[pick(4)]);
    const size_t count = 4 + pick(9);
    for (size_t i = 0; i < count; i++) {
      addNode(i);
    }
    width_ = 80 + part(200);
    height_ = pick(2) != 0 ? YGUndefined : 60 + part(200);
  }
  RandomTree(const RandomTree&) = delete;
  RandomTree& operator=(const RandomTree&) = delete;
  ~RandomTree() {
    YGNodeFreeRecursive(nodes_.front());
    YGConfigFree(config_);
  }

  YGNodeRef root() const {
    return nodes_.front();
  }

  void layout() {
    YGNodeCalculateLayout(root(), width_, height_, YGDirectionLTR);
  }

  void change() {
    const uint32_t kind = pick(4);
    if (kind == 0) {
      constexpr std::array<float, 4> steps{0.3F, -0.3F, 0.5F, -7};
      width_ += steps[pick(4)];
    } else if (kind == 1) {
      YGNodeStyleSetPadding(root(), YGEdgeLeft, part(3));
    } else {
      const size_t at = pick(static_cast<uint32_t>(nodes_.size()));
      YGNodeRef node = nodes_[at];
      if (!YGNodeHasMeasureFunc(node)) {
        restyle(node, at == 0);
      } else if (kind == 2) {
        YGNodeStyleSetMargin(node, YGEdgeLeft, part(4));
      } else {
        texts_[at] = 1 + pick(14);
        YGNodeMarkDirty(node);
      }
    }
  }

 private:
  uint32_t pick(uint32_t count) {
    return static_cast<uint32_t>(random_()) % count;
  }

  // A length of up to `count` points that is rarely a whole number of pixels
  float part(uint32_t count) {
    return static_cast<float>(pick(count * 10)) / 10 * 1.037F;
  }

  static YGSize measure(
      YGNodeConstRef node,
      float width,
      YGMeasureMode widthMode,
      float height,
      YGMeasureMode heightMode) {
    const float full = static_cast<float>(*static_cast<const uint32_t*>(
                           YGNodeGetContext(node))) *
        7.3F;
    const float got =
        widthMode == YGMeasureModeUndefined ? full : std::min(full, width);
    const float lines = std::ceil(full / std::max(got, 7.3F));
    return {
        widthMode == YGMeasureModeExactly ? width : got,
        heightMode == YGMeasureModeExactly ? height : lines * 9.7F};
  }

  void addNode(size_t at) {
    YGNodeRef node = YGNodeNewWithConfig(config_);
    YGNodeRef owner = nullptr;
    while (at > 0 && (owner == nullptr || YGNodeHasMeasureFunc(owner))) {
      owner = nodes_[pick(static_cast<uint32_t>(at))];
    }
    const bool text = at > 0 && pick(3) == 0;
    if (text) {
      texts_[at] = 1 + pick(14);
      YGNodeSetContext(node, &texts_[at]);
      YGNodeSetMeasureFunc(node, measure);
      if (pick(2) != 0) {
        YGNodeSetNodeType(node, YGNodeTypeText);
      }
    }
    for (uint32_t i = pick(4) + 1; i > 0; i--) {
      restyle(node, at == 0);
    }
    if (text) {
      YGNodeStyleSetDisplay(node, YGDisplayFlex);
    }
    if (owner != nullptr) {
      YGNodeInsertChild(owner, node, YGNodeGetChildCount(owner));
    }
    nodes_.push_back(node);
  }

  // The root gets only what keeps it a box: no size, display or position
  void restyle(YGNodeRef node, bool root) {
    const uint32_t property = pick(root ? 4 : 12);
    const auto edge = static_cast<YGEdge>(pick(4));
    switch (property) {
      case 0:
        YGNodeStyleSetPadding(node, edge, part(4));
        break;
      case 1:
        YGNodeStyleSetFlexDirection(
            node, static_cast<YGFlexDirection>(pick(4)));
        break;
      case 2:
        YGNodeStyleSetAlignItems(node, static_cast<YGAlign>(1 + pick(5)));
        break;
      case 3:
        YGNodeStyleSetJustifyContent(node, static_cast<YGJustify>(pick(6)));
        break;
      case 4:
        YGNodeStyleSetWidth(node, part(80));
        break;
      case 5:
        YGNodeStyleSetHeight(node, part(60));
        break;
      case 6:
        YGNodeStyleSetWidthPercent(node, part(90));
        break;
      case 7:
        YGNodeStyleSetMargin(node, edge, part(5));
        break;
      case 8:
        YGNodeStyleSetFlexGrow(node, static_cast<float>(pick(2)));
        break;
      case 9:
        YGNodeStyleSetFlexShrink(node, static_cast<float>(pick(2)));
        break;
      case 10: {
        constexpr std::array<YGDisplay, 4> displays{
            YGDisplayFlex, YGDisplayNone, YGDisplayContents, YGDisplayGrid};
        YGNodeStyleSetDisplay(node, displays[pick(4)]);
        break;
      }
      default:
        YGNodeStyleSetPositionType(node, static_cast<YGPositionType>(pick(3)));
        YGNodeStyleSetPosition(node, YGEdgeLeft, part(9));
        break;
    }
  }

  std::mt19937 random_;
  YGConfigRef config_ = YGConfigNew();
  std::vector<YGNodeRef> nodes_;
  std::array<uint32_t, 12> texts_{};
  float width_ = 0;
  float height_ = 0;
};

// The first layout after which the copy that an embedder keeps by following the
// flags is not the tree, or -1
int firstStaleLayout(uint32_t seed) {
  RandomTree tree{seed};
  View view;
  for (int i = 0; i < 14; i++) {
    if (i > 0) {
      tree.change();
    }
    // Twice: the second time the root answers from its cache
    for (int again = 0; again < 2; again++) {
      tree.layout();
      read(tree.root(), view);
      if (stale(tree.root(), view) != 0) {
        return i;
      }
    }
  }
  return -1;
}

TEST(YogaTest, rounding_flags_lead_to_every_change_of_random_trees) {
  for (uint32_t seed = 0; seed < 300; seed++) {
    ASSERT_EQ(firstStaleLayout(seed), -1) << "seed " << seed;
  }
  // Rarer ways to leave a box behind, which those seeds do not reach
  for (const uint32_t seed : {958U, 2400U}) {
    ASSERT_EQ(firstStaleLayout(seed), -1) << "seed " << seed;
  }
}

} // namespace
