/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <sstream>
#include <string>
#include <vector>

// Random trees and random edits, checked against a second solver written from
// the rules in nacar/docs/reference/depth.md, and against a tree built afresh
// with the same styles.

namespace {

// The slow and direct solver. It keeps nothing between questions and reads only
// the public API: the 2D results and the depth styles.
class Solver {
 public:
  Solver(YGNodeRef root, float width, float depth)
      : root_{root}, width_{width}, around_{depth} {}

  float depth(YGNodeRef node) const {
    if (!shown(node) || !usesDepth(root_)) {
      return 0;
    }
    if (node == root_) {
      return rootDepth();
    }
    const float set = size(YGNodeStyleGetDepth(node), base(node));
    const float inner = innerDepth(box(node));
    float value = set;
    if (std::isnan(value)) {
      if (absolute(node) && !std::isnan(inset(node, YGDepthEdgeBack)) &&
          !std::isnan(inset(node, YGDepthEdgeFront))) {
        value = std::max(
            0.0f,
            depth(containingBlock(node)) - inset(node, YGDepthEdgeBack) -
                inset(node, YGDepthEdgeFront));
      } else if (stretched(node)) {
        value = inner;
      } else {
        value = content(node);
      }
    }
    return bound(node, value, base(node));
  }

  float z(YGNodeRef node) const {
    if (!shown(node) || !usesDepth(root_)) {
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

  // Whether the node takes part in the layout as a box
  bool shown(YGNodeRef node) const {
    if (contents(node)) {
      return false;
    }
    for (; node != nullptr; node = YGNodeGetParent(node)) {
      if (hidden(node)) {
        return false;
      }
    }
    return true;
  }

  // The parent whose box holds the node
  static YGNodeRef box(YGNodeRef node) {
    YGNodeRef parent = YGNodeGetParent(node);
    while (contents(parent)) {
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

  static bool setsDepth(YGNodeRef node) {
    const auto set = [](YGValue value) {
      return value.unit != YGUnitUndefined;
    };
    return YGNodeStyleGetDepth(node).unit != YGUnitAuto ||
        set(YGNodeStyleGetMinDepth(node)) ||
        set(YGNodeStyleGetMaxDepth(node)) ||
        set(YGNodeStyleGetDepthPadding(node, YGDepthEdgeBack)) ||
        set(YGNodeStyleGetDepthPadding(node, YGDepthEdgeFront)) ||
        set(YGNodeStyleGetDepthPosition(node, YGDepthEdgeBack)) ||
        set(YGNodeStyleGetDepthPosition(node, YGDepthEdgeFront)) ||
        YGNodeStyleGetDepthAlignItems(node) != YGDepthAlignBack ||
        YGNodeStyleGetDepthAlignSelf(node) != YGDepthAlignAuto;
  }

  static bool usesDepth(YGNodeRef node) {
    if (hidden(node)) {
      return false;
    }
    if (!contents(node) && setsDepth(node)) {
      return true;
    }
    const auto children = boxes(node);
    return std::any_of(children.begin(), children.end(), usesDepth);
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

  float padding(YGNodeRef node, YGDepthEdge edge) const {
    float width = width_;
    if (node != root_) {
      const YGNodeRef parent =
          absolute(node) ? containingBlock(node) : box(node);
      width = YGNodeLayoutGetRawWidth(parent) -
          YGNodeLayoutGetBorder(parent, YGEdgeLeft) -
          YGNodeLayoutGetBorder(parent, YGEdgeRight);
      if (!absolute(node)) {
        width -= YGNodeLayoutGetPadding(parent, YGEdgeLeft) +
            YGNodeLayoutGetPadding(parent, YGEdgeRight);
      }
      width = std::max(width, 0.0f);
    }
    const float value = resolve(YGNodeStyleGetDepthPadding(node, edge), width);
    return value > 0 ? value : 0;
  }

  float padding(YGNodeRef node) const {
    return padding(node, YGDepthEdgeBack) + padding(node, YGDepthEdgeFront);
  }

  float bound(YGNodeRef node, float value, float base) const {
    const float maximum = size(YGNodeStyleGetMaxDepth(node), base);
    const float minimum = size(YGNodeStyleGetMinDepth(node), base);
    if (value > maximum) {
      value = maximum;
    }
    if (value < minimum) {
      value = minimum;
    }
    return std::max(value, padding(node));
  }

  // The depth the node takes from its content, or from a depth in points
  float content(YGNodeRef node) const {
    float value = size(YGNodeStyleGetDepth(node), YGUndefined);
    if (std::isnan(value)) {
      float deepest = 0;
      for (const auto child : boxes(node)) {
        if (!absolute(child)) {
          deepest = std::max(deepest, content(child));
        }
      }
      value = deepest + padding(node);
    }
    return bound(node, value, YGUndefined);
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
    if (absolute(node)) {
      return depth(containingBlock(node));
    }
    return definite(box(node)) ? innerDepth(box(node)) : YGUndefined;
  }

  bool definite(YGNodeRef node) const {
    const YGValue set = YGNodeStyleGetDepth(node);
    if (node == root_) {
      if (!std::isnan(size(set, around_))) {
        return true;
      }
      return std::isnan(size(YGNodeStyleGetMaxDepth(node), around_)) &&
          !std::isnan(around_);
    }
    if (!std::isnan(size(set, base(node)))) {
      return true;
    }
    if (absolute(node)) {
      return !std::isnan(inset(node, YGDepthEdgeBack)) &&
          !std::isnan(inset(node, YGDepthEdgeFront));
    }
    return stretched(node);
  }

  float rootDepth() const {
    float value = size(YGNodeStyleGetDepth(root_), around_);
    if (std::isnan(value)) {
      const float maximum = size(YGNodeStyleGetMaxDepth(root_), around_);
      if (!std::isnan(maximum)) {
        value = std::min(content(root_), maximum);
      } else {
        value = std::isnan(around_) ? content(root_) : around_;
      }
    }
    return bound(root_, value, around_);
  }

  float inset(YGNodeRef node, YGDepthEdge edge) const {
    const float against = node == root_ ? around_ : base(node);
    return resolve(YGNodeStyleGetDepthPosition(node, edge), against);
  }

  YGNodeRef root_;
  float width_;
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
        if (node == root_) {
          YGNodeStyleSetDisplay(node, YGDisplayFlex);
        }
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
        if (node != root_) {
          YGNodeStyleSetDisplay(
              node,
              pick(3) == 0       ? YGDisplayNone
                  : pick(2) == 0 ? YGDisplayContents
                                 : YGDisplayFlex);
        }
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

  static void clearDepth(YGNodeRef node) {
    const YGNodeRef plain = YGNodeNew();
    YGNodeStyleSetDisplay(plain, YGNodeStyleGetDisplay(node));
    const YGNodeRef styles = YGNodeClone(node);
    YGNodeCopyStyle(node, plain);
    // Puts the 2D style back and leaves the depth style cleared
    for (const auto edge : {YGDepthEdgeBack, YGDepthEdgeFront}) {
      YGNodeStyleSetDepthPosition(node, edge, YGUndefined);
    }
    YGNodeFree(styles);
    YGNodeFree(plain);
  }

  std::mt19937 random_;
  YGNodeRef root_;
};

std::string describe(uint32_t seed, int step, size_t node) {
  std::ostringstream out;
  out << "seed " << seed << " step " << step << " node " << node;
  return out.str();
}

} // namespace

TEST(YogaTest, depth_of_random_trees_agrees_with_a_direct_solver) {
  for (uint32_t seed = 0; seed < 3000; seed++) {
    Fuzzer fuzzer{seed};
    float width = 100.0f + static_cast<float>(fuzzer.pick(100));
    float around = fuzzer.pick(2) == 0 ? YGUndefined
                                       : static_cast<float>(fuzzer.pick(120));
    for (int step = 0; step < 6; step++) {
      YGNodeCalculateLayout3D(
          fuzzer.root(), width, 100, around, YGDirectionLTR);
      const Solver solver{fuzzer.root(), width, around};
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
