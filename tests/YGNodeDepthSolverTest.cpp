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
#include <random>
#include <sstream>
#include <string>
#include <vector>

// Random trees and random edits, checked against a second solver written from
// the rules in nacar/docs/reference/depth.md, and against a tree built afresh
// with the same styles.

namespace {

// The slow and direct solver. It keeps nothing between questions and reads only
// the tree and its styles, through the public API.
class Solver {
 public:
  Solver(YGNodeRef root, float depth) : root_{root}, around_{depth} {}

  float depth(YGNodeRef node) const {
    if (!shown(node)) {
      return 0;
    }
    float value = size(YGNodeStyleGetDepth(node), base(node));
    if (std::isnan(value)) {
      if (node == root_) {
        value = std::isnan(around_) ? deepest(node) + padding(node) : around_;
      } else if (
          absolute(node) && !std::isnan(inset(node, YGDepthEdgeBack)) &&
          !std::isnan(inset(node, YGDepthEdgeFront))) {
        value = std::max(
            0.0f,
            depth(containingBlock(node)) - inset(node, YGDepthEdgeBack) -
                inset(node, YGDepthEdgeFront));
      } else if (stretched(node)) {
        value = innerDepth(box(node));
      } else {
        value = deepest(node) + padding(node);
      }
    }
    return bound(node, value, base(node), padding(node));
  }

  float z(YGNodeRef node) const {
    if (!shown(node)) {
      return 0;
    }
    const float back = inset(node, YGDepthEdgeBack);
    const float front = inset(node, YGDepthEdgeFront);
    const bool positioned =
        YGNodeStyleGetPositionType(node) != YGPositionTypeStatic;
    if (node == root_) {
      return !positioned       ? 0
          : !std::isnan(back)  ? back
          : !std::isnan(front) ? -front
                               : 0;
    }
    if (absolute(node) && !(std::isnan(back) && std::isnan(front))) {
      const YGNodeRef block = containingBlock(node);
      float fromBlock =
          std::isnan(back) ? depth(block) - front - depth(node) : back;
      float offset = 0;
      for (YGNodeRef parent = box(node); parent != block;
           parent = box(parent)) {
        offset += z(parent);
      }
      return fromBlock - offset;
    }
    const YGNodeRef parent = box(node);
    const float free = innerDepth(parent) - depth(node);
    const YGDepthAlign align = alignment(node);
    float value = padding(parent, YGDepthEdgeBack) +
        (align == YGDepthAlignCenter      ? free / 2
             : align == YGDepthAlignFront ? free
                                          : 0);
    if (YGNodeStyleGetPositionType(node) == YGPositionTypeRelative) {
      value += !std::isnan(back) ? back : !std::isnan(front) ? -front : 0;
    }
    return value;
  }

 private:
  static bool hidden(YGNodeRef node) {
    return YGNodeStyleGetDisplay(node) == YGDisplayNone;
  }

  static bool contents(YGNodeRef node) {
    return YGNodeStyleGetDisplay(node) == YGDisplayContents;
  }

  static bool absolute(YGNodeRef node) {
    return YGNodeStyleGetPositionType(node) == YGPositionTypeAbsolute;
  }

  // Whether the node takes part in the layout as a box. The root does,
  // whatever its display, as in 2D.
  bool shown(YGNodeRef node) const {
    if (node == root_) {
      return true;
    }
    if (contents(node)) {
      return false;
    }
    for (; node != root_; node = YGNodeGetParent(node)) {
      if (hidden(node)) {
        return false;
      }
    }
    return true;
  }

  // The parent whose box holds the node
  YGNodeRef box(YGNodeRef node) const {
    YGNodeRef parent = YGNodeGetParent(node);
    while (parent != root_ && contents(parent)) {
      parent = YGNodeGetParent(parent);
    }
    return parent;
  }

  static std::vector<YGNodeRef> boxes(YGNodeRef node) {
    std::vector<YGNodeRef> result;
    for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
      const YGNodeRef child = YGNodeGetChild(node, i);
      if (contents(child)) {
        const auto inner = boxes(child);
        result.insert(result.end(), inner.begin(), inner.end());
      } else if (!hidden(child)) {
        result.push_back(child);
      }
    }
    return result;
  }

  YGNodeRef containingBlock(YGNodeRef node) const {
    YGNodeRef block = box(node);
    while (block != root_ &&
           YGNodeStyleGetPositionType(block) == YGPositionTypeStatic &&
           !YGNodeGetAlwaysFormsContainingBlock(block)) {
      block = box(block);
    }
    return block;
  }

  static float resolve(YGValue value, float base) {
    return value.unit == YGUnitPoint  ? value.value
        : value.unit == YGUnitPercent ? value.value * base * 0.01f
                                      : YGUndefined;
  }

  static float size(YGValue value, float base) {
    const float result = resolve(value, base);
    return result >= 0 ? result : YGUndefined;
  }

  static float padding(YGNodeRef node, YGDepthEdge edge, float base) {
    const float value = resolve(YGNodeStyleGetDepthPadding(node, edge), base);
    return value > 0 ? value : 0;
  }

  float padding(YGNodeRef node, YGDepthEdge edge) const {
    return padding(node, edge, base(node));
  }

  float padding(YGNodeRef node) const {
    return padding(node, YGDepthEdgeBack) + padding(node, YGDepthEdgeFront);
  }

  static float
  bound(YGNodeRef node, float value, float base, float leastAllowed) {
    const float maximum = size(YGNodeStyleGetMaxDepth(node), base);
    const float minimum = size(YGNodeStyleGetMinDepth(node), base);
    if (value > maximum) {
      value = maximum;
    }
    if (value < minimum) {
      value = minimum;
    }
    return std::max(value, leastAllowed);
  }

  // The deepest of the contents of the children in flow
  float deepest(YGNodeRef node) const {
    float value = 0;
    for (const auto child : boxes(node)) {
      if (!absolute(child)) {
        value = std::max(value, content(child));
      }
    }
    return value;
  }

  // The depth a node gives its parent's content, with nothing to resolve a
  // percentage against
  float content(YGNodeRef node) const {
    const float points = padding(node, YGDepthEdgeBack, YGUndefined) +
        padding(node, YGDepthEdgeFront, YGUndefined);
    float value = size(YGNodeStyleGetDepth(node), YGUndefined);
    if (std::isnan(value)) {
      value = deepest(node) + points;
    }
    return bound(node, value, YGUndefined, points);
  }

  float innerDepth(YGNodeRef node) const {
    return std::max(0.0f, depth(node) - padding(node));
  }

  YGDepthAlign alignment(YGNodeRef node) const {
    const YGDepthAlign own = YGNodeStyleGetDepthAlignSelf(node);
    if (own != YGDepthAlignAuto) {
      return own;
    }
    const YGDepthAlign items = YGNodeStyleGetDepthAlignItems(box(node));
    return items == YGDepthAlignAuto ? YGDepthAlignBack : items;
  }

  bool stretched(YGNodeRef node) const {
    // Only a depth that resolves against nothing stretches
    return !absolute(node) && alignment(node) == YGDepthAlignStretch &&
        std::isnan(size(YGNodeStyleGetDepth(node), 1));
  }

  // What a percentage of the node resolves against, when its depth is settled
  float base(YGNodeRef node) const {
    if (node == root_) {
      return around_;
    }
    if (absolute(node)) {
      return depth(containingBlock(node));
    }
    return definite(box(node)) ? innerDepth(box(node)) : YGUndefined;
  }

  bool definite(YGNodeRef node) const {
    if (!std::isnan(size(YGNodeStyleGetDepth(node), base(node)))) {
      return true;
    }
    if (node == root_) {
      return !std::isnan(around_);
    }
    if (absolute(node)) {
      return !std::isnan(inset(node, YGDepthEdgeBack)) &&
          !std::isnan(inset(node, YGDepthEdgeFront));
    }
    return stretched(node);
  }

  float inset(YGNodeRef node, YGDepthEdge edge) const {
    return resolve(YGNodeStyleGetDepthPosition(node, edge), base(node));
  }

  YGNodeRef root_;
  float around_;
};

// A random tree and random edits of it
class Fuzzer {
 public:
  explicit Fuzzer(uint32_t seed) : random_{seed} {
    root_ = YGNodeNew();
    const int count = pick(14);
    for (int i = 0; i < count; i++) {
      insert();
    }
    for (const auto node : nodes()) {
      style2d(node);
      styleDepth(node);
    }
  }
  Fuzzer(const Fuzzer&) = delete;
  Fuzzer& operator=(const Fuzzer&) = delete;
  ~Fuzzer() {
    YGNodeFreeRecursive(root_);
  }

  YGNodeRef root() const {
    return root_;
  }

  std::vector<YGNodeRef> nodes() const {
    std::vector<YGNodeRef> result{root_};
    for (size_t i = 0; i < result.size(); i++) {
      for (size_t j = 0; j < YGNodeGetChildCount(result[i]); j++) {
        result.push_back(YGNodeGetChild(result[i], j));
      }
    }
    return result;
  }

  int pick(int bound) {
    return static_cast<int>(random_() % static_cast<uint32_t>(bound));
  }

  void edit() {
    const auto all = nodes();
    const auto node =
        all[static_cast<size_t>(pick(static_cast<int>(all.size())))];
    switch (pick(7)) {
      case 0:
        insert();
        break;
      case 1:
        if (node != root_) {
          YGNodeRemoveChild(YGNodeGetParent(node), node);
          YGNodeFreeRecursive(node);
        }
        break;
      case 2:
        style2d(node);
        break;
      case 3:
        YGNodeCopyStyle(
            node, all[static_cast<size_t>(pick(static_cast<int>(all.size())))]);
        break;
      case 4:
        clearDepth(node);
        break;
      default:
        styleDepth(node);
        break;
    }
  }

  // A tree with the styles of `node`, built from nothing
  static YGNodeRef rebuild(YGNodeRef node) {
    const YGNodeRef copy = YGNodeNew();
    YGNodeCopyStyle(copy, node);
    YGNodeSetAlwaysFormsContainingBlock(
        copy, YGNodeGetAlwaysFormsContainingBlock(node));
    for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
      YGNodeInsertChild(copy, rebuild(YGNodeGetChild(node, i)), i);
    }
    return copy;
  }

 private:
  void insert() {
    const auto all = nodes();
    const auto parent =
        all[static_cast<size_t>(pick(static_cast<int>(all.size())))];
    const YGNodeRef child = YGNodeNew();
    if (pick(2) == 0) {
      styleDepth(child);
    }
    style2d(child);
    YGNodeInsertChild(
        parent,
        child,
        static_cast<size_t>(
            pick(static_cast<int>(YGNodeGetChildCount(parent)) + 1)));
  }

  void style2d(YGNodeRef node) {
    switch (pick(8)) {
      case 0:
        YGNodeStyleSetFlexDirection(
            node, pick(2) == 0 ? YGFlexDirectionRow : YGFlexDirectionColumn);
        break;
      case 1:
        YGNodeStyleSetWidth(node, static_cast<float>(pick(200)));
        break;
      case 2:
        YGNodeStyleSetHeight(node, static_cast<float>(pick(100)));
        break;
      case 3:
        YGNodeStyleSetPadding(node, YGEdgeAll, static_cast<float>(pick(6)));
        YGNodeStyleSetBorder(node, YGEdgeLeft, static_cast<float>(pick(3)));
        break;
      case 4:
        YGNodeStyleSetPositionType(node, static_cast<YGPositionType>(pick(3)));
        break;
      case 5:
        YGNodeStyleSetDisplay(
            node,
            pick(3) == 0       ? YGDisplayNone
                : pick(2) == 0 ? YGDisplayContents
                               : YGDisplayFlex);
        break;
      case 6:
        YGNodeSetAlwaysFormsContainingBlock(node, pick(2) == 0);
        break;
      default:
        YGNodeStyleSetFlexGrow(node, static_cast<float>(pick(3)));
        break;
    }
  }

  float length() {
    return static_cast<float>(pick(60) - 4);
  }

  YGDepthEdge edge() {
    return pick(2) == 0 ? YGDepthEdgeBack : YGDepthEdgeFront;
  }

  void styleDepth(YGNodeRef node) {
    for (int i = pick(4); i >= 0; i--) {
      switch (pick(11)) {
        case 0:
          YGNodeStyleSetDepth(node, length());
          break;
        case 1:
          YGNodeStyleSetDepthPercent(node, static_cast<float>(25 * pick(6)));
          break;
        case 2:
          YGNodeStyleSetDepthAuto(node);
          break;
        case 3:
          YGNodeStyleSetMinDepth(node, length());
          break;
        case 4:
          pick(2) == 0 ? YGNodeStyleSetMaxDepth(node, length())
                       : YGNodeStyleSetMaxDepthPercent(node, 25.0f * pick(5));
          break;
        case 5:
          pick(2) == 0
              ? YGNodeStyleSetDepthPadding(node, edge(), length() / 4)
              : YGNodeStyleSetDepthPaddingPercent(node, edge(), 5.0f * pick(4));
          break;
        case 6:
          YGNodeStyleSetDepthPosition(node, edge(), length() / 2);
          break;
        case 7:
          YGNodeStyleSetDepthPositionPercent(node, edge(), 25.0f * pick(3));
          break;
        case 8:
          YGNodeStyleSetDepthAlignItems(
              node, static_cast<YGDepthAlign>(pick(5)));
          break;
        default:
          YGNodeStyleSetDepthAlignSelf(
              node, static_cast<YGDepthAlign>(pick(5)));
          break;
      }
    }
  }

  // Clears the depth style, and with it every style but display
  static void clearDepth(YGNodeRef node) {
    const YGNodeRef plain = YGNodeNew();
    YGNodeStyleSetDisplay(plain, YGNodeStyleGetDisplay(node));
    YGNodeCopyStyle(node, plain);
    YGNodeFree(plain);
  }

  std::mt19937 random_;
  YGNodeRef root_;
};

// Every depth property at zero or at its default
void zeroDepth(YGNodeRef node) {
  YGNodeStyleSetDepth(node, 0);
  YGNodeStyleSetMinDepth(node, YGUndefined);
  YGNodeStyleSetMaxDepth(node, YGUndefined);
  for (const auto edge : {YGDepthEdgeBack, YGDepthEdgeFront}) {
    YGNodeStyleSetDepthPadding(node, edge, YGUndefined);
    YGNodeStyleSetDepthPosition(node, edge, YGUndefined);
  }
  YGNodeStyleSetDepthAlignItems(node, YGDepthAlignBack);
  YGNodeStyleSetDepthAlignSelf(node, YGDepthAlignAuto);
}

// The 2D results of a node, bit for bit
std::vector<uint32_t> results2D(YGNodeRef node) {
  std::vector<uint32_t> result{
      std::bit_cast<uint32_t>(YGNodeLayoutGetLeft(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetTop(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetRight(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetBottom(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetWidth(node)),
      std::bit_cast<uint32_t>(YGNodeLayoutGetHeight(node)),
      static_cast<uint32_t>(YGNodeLayoutGetDirection(node)),
      static_cast<uint32_t>(YGNodeLayoutGetHadOverflow(node))};
  for (const auto edge : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) {
    result.push_back(
        std::bit_cast<uint32_t>(YGNodeLayoutGetMargin(node, edge)));
    result.push_back(
        std::bit_cast<uint32_t>(YGNodeLayoutGetBorder(node, edge)));
    result.push_back(
        std::bit_cast<uint32_t>(YGNodeLayoutGetPadding(node, edge)));
  }
  return result;
}

std::string describe(uint32_t seed, int step, size_t node) {
  std::ostringstream out;
  out << "seed " << seed << " step " << step << " node " << node;
  return out.str();
}

} // namespace

TEST(YogaTest, depth_of_random_trees_agrees_with_a_direct_solver) {
  for (uint32_t seed = 0; seed < 1000; seed++) {
    Fuzzer fuzzer{seed};
    float width = 100.0f + static_cast<float>(fuzzer.pick(100));
    float around = fuzzer.pick(2) == 0 ? YGUndefined
                                       : static_cast<float>(fuzzer.pick(120));
    for (int step = 0; step < 6; step++) {
      YGNodeCalculateLayout3D(
          fuzzer.root(), width, 100, around, YGDirectionLTR);
      const Solver solver{fuzzer.root(), around};
      const auto nodes = fuzzer.nodes();
      const YGNodeRef fresh = Fuzzer::rebuild(fuzzer.root());
      YGNodeCalculateLayout3D(fresh, width, 100, around, YGDirectionLTR);
      std::vector<YGNodeRef> freshNodes{fresh};
      for (size_t i = 0; i < freshNodes.size(); i++) {
        for (size_t j = 0; j < YGNodeGetChildCount(freshNodes[i]); j++) {
          freshNodes.push_back(YGNodeGetChild(freshNodes[i], j));
        }
      }
      ASSERT_EQ(nodes.size(), freshNodes.size());
      for (size_t i = 0; i < nodes.size(); i++) {
        const float depth = YGNodeLayoutGetDepth(nodes[i]);
        const float z = YGNodeLayoutGetZ(nodes[i]);
        ASSERT_EQ(depth, YGNodeLayoutGetDepth(freshNodes[i]))
            << "live against fresh, " << describe(seed, step, i);
        ASSERT_EQ(z, YGNodeLayoutGetZ(freshNodes[i]))
            << "live against fresh, " << describe(seed, step, i);
        ASSERT_NEAR(depth, solver.depth(nodes[i]), 0.001)
            << "solver, " << describe(seed, step, i);
        ASSERT_NEAR(z, solver.z(nodes[i]), 0.001)
            << "solver, " << describe(seed, step, i);
      }
      YGNodeFreeRecursive(fresh);
      for (int i = fuzzer.pick(3); i >= 0; i--) {
        fuzzer.edit();
      }
      if (fuzzer.pick(4) == 0) {
        around = fuzzer.pick(2) == 0 ? YGUndefined
                                     : static_cast<float>(fuzzer.pick(120));
      }
    }
  }
}

TEST(YogaTest, depth_leaves_the_2d_layout_alone_also_at_zero_everywhere) {
  for (uint32_t seed = 0; seed < 1000; seed++) {
    // The same trees and edits: one is laid out in 3D and one in 2D
    Fuzzer deep{seed};
    Fuzzer flat{seed};
    const float width = 100.0f + static_cast<float>(seed % 100);
    for (int step = 0; step < 6; step++) {
      const auto nodes = deep.nodes();
      const auto expected = flat.nodes();
      ASSERT_EQ(nodes.size(), expected.size());
      YGNodeCalculateLayout(flat.root(), width, 100, YGDirectionLTR);

      YGNodeCalculateLayout3D(deep.root(), width, 100, 80, YGDirectionLTR);
      for (size_t i = 0; i < nodes.size(); i++) {
        ASSERT_EQ(results2D(nodes[i]), results2D(expected[i]))
            << describe(seed, step, i);
      }

      for (const auto node : nodes) {
        zeroDepth(node);
      }
      YGNodeCalculateLayout3D(deep.root(), width, 100, 0, YGDirectionLTR);
      for (size_t i = 0; i < nodes.size(); i++) {
        ASSERT_EQ(results2D(nodes[i]), results2D(expected[i]))
            << "all at zero, " << describe(seed, step, i);
        ASSERT_EQ(YGNodeLayoutGetDepth(nodes[i]), 0) << describe(seed, step, i);
        ASSERT_EQ(YGNodeLayoutGetZ(nodes[i]), 0) << describe(seed, step, i);
      }

      for (int i = flat.pick(3); i >= 0; i--) {
        flat.edit();
      }
      for (int i = deep.pick(3); i >= 0; i--) {
        deep.edit();
      }
    }
  }
}
