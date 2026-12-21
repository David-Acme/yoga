/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

namespace {

constexpr double TOLERANCE = 1e-3;
constexpr std::size_t RANDOM_TREE_COUNT = 2000;
constexpr std::array<float, 5> POINT_SCALES = {0.0F, 1.0F, 1.5F, 2.0F, 3.0F};

YGConfigRef newConfig(float pointScaleFactor) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, pointScaleFactor);
  return config;
}

YGNodeRef newAbsoluteNode(
    YGConfigRef config,
    float left,
    float top,
    float width,
    float height) {
  YGNodeRef node = YGNodeNewWithConfig(config);
  YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node, YGEdgeLeft, left);
  YGNodeStyleSetPosition(node, YGEdgeTop, top);
  YGNodeStyleSetWidth(node, width);
  YGNodeStyleSetHeight(node, height);
  return node;
}

struct TreeNodeSpec {
  std::size_t parent = 0;
  float left = 0.0F;
  float top = 0.0F;
  float width = 0.0F;
  float height = 0.0F;
  std::size_t scaleIndex = 0;
  bool text = false;
};

std::vector<TreeNodeSpec> randomTree(std::mt19937& rng) {
  std::uniform_int_distribution<std::size_t> childCount(1, 8);
  std::uniform_int_distribution<std::size_t> scaleIndex(
      0, POINT_SCALES.size() - 1);
  std::uniform_real_distribution<float> offset(0.0F, 60.0F);
  std::uniform_real_distribution<float> extent(0.0F, 40.0F);
  std::bernoulli_distribution isText(0.5);

  std::vector<TreeNodeSpec> spec(1);
  spec[0].width = 200.0F;
  spec[0].height = 200.0F;
  spec[0].scaleIndex = scaleIndex(rng);
  spec[0].text = isText(rng);

  const std::size_t count = childCount(rng);
  for (std::size_t i = 1; i <= count; ++i) {
    TreeNodeSpec node;
    node.parent = std::uniform_int_distribution<std::size_t>(0, i - 1)(rng);
    node.left = offset(rng);
    node.top = offset(rng);
    node.width = extent(rng);
    node.height = extent(rng);
    node.scaleIndex = scaleIndex(rng);
    node.text = isText(rng);
    spec.push_back(node);
  }
  return spec;
}

// Builds the tree described by `spec`. The unscaled twin uses scale 0 on every
// node and no text types, so its public values are the unrounded layout.
std::vector<YGNodeRef> buildTree(
    const std::vector<TreeNodeSpec>& spec,
    const std::array<YGConfigRef, POINT_SCALES.size()>& configs,
    bool unscaled) {
  std::vector<YGNodeRef> nodes;
  nodes.reserve(spec.size());
  for (std::size_t i = 0; i < spec.size(); ++i) {
    const TreeNodeSpec& entry = spec[i];
    YGConfigRef config = configs[unscaled ? 0 : entry.scaleIndex];
    YGNodeRef node = i == 0 ? YGNodeNewWithConfig(config)
                            : newAbsoluteNode(
                                  config,
                                  entry.left,
                                  entry.top,
                                  entry.width,
                                  entry.height);
    if (i == 0) {
      YGNodeStyleSetWidth(node, entry.width);
      YGNodeStyleSetHeight(node, entry.height);
    }
    if (!unscaled && entry.text) {
      YGNodeSetNodeType(node, YGNodeTypeText);
    }
    nodes.push_back(node);
  }
  for (std::size_t i = 1; i < spec.size(); ++i) {
    YGNodeRef parent = nodes[spec[i].parent];
    YGNodeInsertChild(parent, nodes[i], YGNodeGetChildCount(parent));
  }
  return nodes;
}

void expectOnPixelGrid(double edge, double scale, std::size_t index) {
  EXPECT_LT(std::abs(edge * scale - std::round(edge * scale)), TOLERANCE)
      << "node " << index << " edge " << edge << " is off the grid";
}

// `publicEdge` must be a pixel edge at `scale` that rounds `unroundedEdge` to
// the nearest one.
void expectNearestPixelEdge(
    double publicEdge,
    double unroundedEdge,
    double scale,
    std::size_t index) {
  expectOnPixelGrid(publicEdge, scale, index);
  EXPECT_LE(std::abs(publicEdge - unroundedEdge), 0.5 / scale + TOLERANCE)
      << "node " << index << " edge " << publicEdge << " is not the nearest to "
      << unroundedEdge;
}

// The public relative positions along each chain sum to the public absolute
// edge. A rounded non-text node's edge is its pixel-grid edge, a text node's
// edge is its parent's plus its floored position, and an unscaled node keeps
// its unrounded position.
void expectPublicEdges(
    const std::vector<TreeNodeSpec>& spec,
    const std::vector<YGNodeRef>& live,
    const std::vector<YGNodeRef>& twin) {
  const std::size_t count = spec.size();
  std::vector<double> unroundedLeft(count);
  std::vector<double> unroundedTop(count);
  std::vector<double> publicLeft(count);
  std::vector<double> publicTop(count);

  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t parent = spec[i].parent;
    const double parentUnroundedLeft = i == 0 ? 0.0 : unroundedLeft[parent];
    const double parentUnroundedTop = i == 0 ? 0.0 : unroundedTop[parent];
    const double parentPublicLeft = i == 0 ? 0.0 : publicLeft[parent];
    const double parentPublicTop = i == 0 ? 0.0 : publicTop[parent];

    const double twinLeft = YGNodeLayoutGetLeft(twin[i]);
    const double twinTop = YGNodeLayoutGetTop(twin[i]);
    const double twinWidth = YGNodeLayoutGetWidth(twin[i]);
    const double twinHeight = YGNodeLayoutGetHeight(twin[i]);
    unroundedLeft[i] = parentUnroundedLeft + twinLeft;
    unroundedTop[i] = parentUnroundedTop + twinTop;

    const double liveLeft = YGNodeLayoutGetLeft(live[i]);
    const double liveTop = YGNodeLayoutGetTop(live[i]);
    const double liveWidth = YGNodeLayoutGetWidth(live[i]);
    const double liveHeight = YGNodeLayoutGetHeight(live[i]);
    publicLeft[i] = parentPublicLeft + liveLeft;
    publicTop[i] = parentPublicTop + liveTop;

    SCOPED_TRACE(::testing::Message() << "node " << i);
    EXPECT_TRUE(std::isfinite(liveLeft) && std::isfinite(liveTop));
    EXPECT_TRUE(std::isfinite(liveWidth) && std::isfinite(liveHeight));

    const double scale = POINT_SCALES[spec[i].scaleIndex];
    if (scale == 0.0) {
      EXPECT_NEAR(liveLeft, twinLeft, TOLERANCE);
      EXPECT_NEAR(liveTop, twinTop, TOLERANCE);
      EXPECT_NEAR(liveWidth, twinWidth, TOLERANCE);
      EXPECT_NEAR(liveHeight, twinHeight, TOLERANCE);
    } else if (spec[i].text) {
      expectOnPixelGrid(liveLeft, scale, i);
      expectOnPixelGrid(liveTop, scale, i);
      EXPECT_LE(liveLeft, twinLeft + TOLERANCE);
      EXPECT_GT(liveLeft, twinLeft - 1.0 / scale - TOLERANCE);
      EXPECT_LE(liveTop, twinTop + TOLERANCE);
      EXPECT_GT(liveTop, twinTop - 1.0 / scale - TOLERANCE);
    } else {
      expectNearestPixelEdge(publicLeft[i], unroundedLeft[i], scale, i);
      expectNearestPixelEdge(publicTop[i], unroundedTop[i], scale, i);
      expectNearestPixelEdge(
          publicLeft[i] + liveWidth,
          unroundedLeft[i] + twinWidth,
          scale,
          i);
      expectNearestPixelEdge(
          publicTop[i] + liveHeight,
          unroundedTop[i] + twinHeight,
          scale,
          i);
    }
  }
}

} // namespace

// A child of a scale-0 parent is positioned from the parent's public absolute
// edge (10.3), so the child's rounded absolute edge 15 gives 4.7 relative to it.
TEST(YogaTest, rounding_public_edge_child_of_unscaled_parent_is_relative_to_it) {
  YGConfigRef unscaled = newConfig(0.0F);
  YGConfigRef scaled = newConfig(1.0F);

  YGNodeRef root = YGNodeNewWithConfig(unscaled);
  YGNodeStyleSetWidth(root, 200.0F);
  YGNodeStyleSetHeight(root, 200.0F);
  YGNodeRef a = newAbsoluteNode(unscaled, 10.3F, 20.3F, 50.0F, 50.0F);
  YGNodeRef b = newAbsoluteNode(scaled, 5.0F, 5.0F, 10.0F, 10.0F);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(a, b, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_NEAR(YGNodeLayoutGetLeft(a), 10.3, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetTop(a), 20.3, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetLeft(b), 4.7, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetTop(b), 4.7, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetWidth(b), 10.0, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetHeight(b), 10.0, TOLERANCE);

  YGNodeFreeRecursive(root);
  YGConfigFree(scaled);
  YGConfigFree(unscaled);
}

// A child of a text parent is positioned from the parent's floored edge (10),
// so its absolute edge 15 gives 5 relative to it.
TEST(YogaTest, rounding_public_edge_child_of_text_parent_is_relative_to_it) {
  YGConfigRef scaled = newConfig(1.0F);

  YGNodeRef root = YGNodeNewWithConfig(scaled);
  YGNodeStyleSetWidth(root, 200.0F);
  YGNodeStyleSetHeight(root, 200.0F);
  YGNodeRef a = newAbsoluteNode(scaled, 10.3F, 20.3F, 50.0F, 50.0F);
  YGNodeSetNodeType(a, YGNodeTypeText);
  YGNodeRef b = newAbsoluteNode(scaled, 5.0F, 5.0F, 10.0F, 10.0F);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(a, b, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_NEAR(YGNodeLayoutGetLeft(a), 10.0, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetTop(a), 20.0, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetLeft(b), 5.0, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetTop(b), 5.0, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetWidth(b), 10.0, TOLERANCE);
  EXPECT_NEAR(YGNodeLayoutGetHeight(b), 10.0, TOLERANCE);

  YGNodeFreeRecursive(root);
  YGConfigFree(scaled);
}

TEST(YogaTest, rounding_public_edge_holds_on_random_trees) {
  std::mt19937 rng(20261221U);
  std::array<YGConfigRef, POINT_SCALES.size()> configs{};
  for (std::size_t i = 0; i < configs.size(); ++i) {
    configs[i] = newConfig(POINT_SCALES[i]);
  }

  for (std::size_t iteration = 0; iteration < RANDOM_TREE_COUNT; ++iteration) {
    SCOPED_TRACE(::testing::Message() << "tree " << iteration);
    const std::vector<TreeNodeSpec> spec = randomTree(rng);
    std::vector<YGNodeRef> live = buildTree(spec, configs, false);
    std::vector<YGNodeRef> twin = buildTree(spec, configs, true);
    YGNodeCalculateLayout(live[0], YGUndefined, YGUndefined, YGDirectionLTR);
    YGNodeCalculateLayout(twin[0], YGUndefined, YGUndefined, YGDirectionLTR);

    expectPublicEdges(spec, live, twin);

    YGNodeFreeRecursive(live[0]);
    YGNodeFreeRecursive(twin[0]);
    if (::testing::Test::HasFailure()) {
      break;
    }
  }

  for (YGConfigRef config : configs) {
    YGConfigFree(config);
  }
}
