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
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// Random trees and random edits, checked against a second solver written from
// the rules in nacar/docs/reference/depth.md, and against a tree built afresh
// with the same styles.

namespace {

// A measured leaf: its sizes with nothing around it, and what its 3D function
// was offered
struct Leaf {
  YGSize3D natural{};
  bool deep{true};
  std::vector<std::pair<float, YGMeasureMode>> offers;
  // Which of two 3D functions, which measure alike, and which one the host
  // installed last
  bool other{false};
  bool installedOther{false};
  // A host that stands in for the engine with 2D functions only: the limit it
  // says the leaf has, and whether it installed the 3D leaf's stand-in
  bool emulated{false};
  bool installed{false};
  float limit{YGUndefined};
  YGMeasureMode limitMode{YGMeasureModeUndefined};
};

Leaf* leafOf(YGNodeConstRef node) {
  return static_cast<Leaf*>(YGNodeGetContext(node));
}

float scaleToFit(float natural, float available, YGMeasureMode mode) {
  return mode == YGMeasureModeUndefined || natural <= 0
      ? 1.0f
      : std::min(1.0f, available / natural);
}

float measuredAlong(float wanted, float available, YGMeasureMode mode) {
  return mode == YGMeasureModeExactly ? available
      : mode == YGMeasureModeAtMost   ? std::min(wanted, available)
                                      : wanted;
}

// A model that shrinks as a whole to the depth it is offered. The box of 2D
// then crops it, and its depth shrinks with the crop, so the depth depends on
// the width and height asked, while those are the plain size of a box, which is
// what the caches of 2D expect.
YGSize3D solid(
    YGSize3D natural,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  const float scale = scaleToFit(natural.depth, depth, depthMode);
  const float wide = natural.width * scale;
  const float tall = natural.height * scale;
  const float crop = std::min(
      scaleToFit(wide, width, widthMode), scaleToFit(tall, height, heightMode));
  return {
      .width = measuredAlong(wide, width, widthMode),
      .height = measuredAlong(tall, height, heightMode),
      .depth = measuredAlong(natural.depth * scale * crop, depth, depthMode)};
}

YGSize3D measureSolid(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  Leaf& leaf = *leafOf(node);
  leaf.offers.emplace_back(depth, depthMode);
  return solid(
      leaf.natural, width, widthMode, height, heightMode, depth, depthMode);
}

YGSize3D measureSolidToo(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  return measureSolid(
      node, width, widthMode, height, heightMode, depth, depthMode);
}

YGSize measureFlat(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const YGSize3D size = solid(
      leafOf(node)->natural,
      width,
      widthMode,
      height,
      heightMode,
      YGUndefined,
      YGMeasureModeUndefined);
  return {size.width, size.height};
}

// What the 2D layout sees of a 3D leaf, when a host stands in for the engine
YGSize measureEmulated(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const Leaf& leaf = *leafOf(node);
  // The min-content walk measures a display: contents child, which is offered
  // nothing
  const bool boxless = YGNodeStyleGetDisplay(node) == YGDisplayContents &&
      YGNodeGetOwner(const_cast<YGNodeRef>(node)) != nullptr;
  const YGSize3D size = solid(
      leaf.natural,
      width,
      widthMode,
      height,
      heightMode,
      boxless ? YGUndefined : leaf.limit,
      boxless ? YGMeasureModeUndefined : leaf.limitMode);
  return {size.width, size.height};
}

bool isDeepLeaf(YGNodeConstRef node) {
  return YGNodeHasMeasureFunc(node) && leafOf(node)->deep;
}

// Installs the function that the context of a leaf says it has
// Every change of function marks the node dirty: YGNodeSetMeasureFunc3D does it
// by itself, and YGNodeSetMeasureFunc leaves it to its host
void setLeafFunc(YGNodeRef node) {
  Leaf& leaf = *leafOf(node);
  const bool had = YGNodeHasMeasureFunc(node);
  if (!leaf.deep) {
    YGNodeSetMeasureFunc(node, measureFlat);
    YGNodeMarkDirty(node);
    leaf.installed = false;
  } else if (!leaf.emulated) {
    YGNodeSetMeasureFunc3D(node, leaf.other ? measureSolidToo : measureSolid);
  } else if (!had || !leaf.installed) {
    YGNodeSetMeasureFunc(node, measureEmulated);
    YGNodeMarkDirty(node);
    leaf.installed = true;
    leaf.limit = YGUndefined;
    leaf.limitMode = YGMeasureModeUndefined;
  } else if (leaf.installedOther != leaf.other) {
    // From one 3D function to another: the host keeps the limit
    YGNodeMarkDirty(node);
  }
  leaf.installedOther = leaf.other;
}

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

  // What a 3D leaf is offered: the depth of its content box, and its mode
  std::pair<float, YGMeasureMode> offered(YGNodeRef node) const {
    const Limit limit = offer(node);
    const float content = std::isnan(limit.depth)
        ? YGUndefined
        : std::max(0.0f, limit.depth - limit.padding);
    return {
        content,
        limit.settled             ? YGMeasureModeExactly
            : std::isnan(content) ? YGMeasureModeUndefined
                                  : YGMeasureModeAtMost};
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

 public:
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

 private:
  // The depth of a border box before the 2D layout: its own when the styles
  // settle it, else the most it may take, else YGUndefined
  struct Limit {
    float depth;
    float padding;
    bool settled;
  };

  Limit offer(YGNodeRef node) const {
    const bool isRoot = node == root_;
    const bool out = !isRoot && absolute(node);
    Limit around{around_, 0, !std::isnan(around_)};
    if (!isRoot) {
      around = offer(out ? containingBlock(node) : box(node));
    }
    // The room it is in: the whole containing block of an absolute node
    const float inside = isRoot || out || std::isnan(around.depth)
        ? around.depth
        : std::max(0.0f, around.depth - around.padding);
    const float base = around.settled ? inside : YGUndefined;
    const float space = padding(node, YGDepthEdgeBack, base) +
        padding(node, YGDepthEdgeFront, base);
    const float back =
        resolve(YGNodeStyleGetDepthPosition(node, YGDepthEdgeBack), base);
    const float front =
        resolve(YGNodeStyleGetDepthPosition(node, YGDepthEdgeFront), base);
    float own = size(YGNodeStyleGetDepth(node), base);
    if (std::isnan(own) && !std::isnan(base)) {
      if (isRoot) {
        own = base;
      } else if (out && !std::isnan(back) && !std::isnan(front)) {
        own = std::max(0.0f, base - back - front);
      } else if (stretched(node)) {
        own = base;
      }
    }
    if (!std::isnan(own)) {
      return {bound(node, own, base, space), space, true};
    }
    float most = isRoot ? YGUndefined : inside;
    if (out && !std::isnan(most)) {
      most = std::max(
          0.0f,
          most - (std::isnan(back) ? 0 : back) -
              (std::isnan(front) ? 0 : front));
    }
    if (std::isnan(most)) {
      most = size(YGNodeStyleGetMaxDepth(node), base);
    }
    return {bound(node, most, base, space), space, false};
  }

  // The depth a 3D leaf has as content: what it is offered when that is
  // settled, else what its function says at the size 2D gave it
  float measured(YGNodeRef node) const {
    const auto [depth, mode] = offered(node);
    if (mode == YGMeasureModeExactly) {
      return depth;
    }
    float width = 0;
    float height = 0;
    for (const auto edge : {YGEdgeLeft, YGEdgeRight}) {
      width += YGNodeLayoutGetPadding(node, edge);
    }
    for (const auto edge : {YGEdgeLeft, YGEdgeRight}) {
      width += YGNodeLayoutGetBorder(node, edge);
    }
    for (const auto edge : {YGEdgeTop, YGEdgeBottom}) {
      height += YGNodeLayoutGetPadding(node, edge);
    }
    for (const auto edge : {YGEdgeTop, YGEdgeBottom}) {
      height += YGNodeLayoutGetBorder(node, edge);
    }
    width = std::max(0.0f, YGNodeLayoutGetWidth(node) - width);
    height = std::max(0.0f, YGNodeLayoutGetHeight(node) - height);
    return solid(
               leafOf(node)->natural,
               width,
               YGMeasureModeExactly,
               height,
               YGMeasureModeExactly,
               depth,
               mode)
        .depth;
  }

  static bool hidden(YGNodeRef node) {
    return YGNodeStyleGetDisplay(node) == YGDisplayNone;
  }

  static bool contents(YGNodeRef node) {
    return YGNodeStyleGetDisplay(node) == YGDisplayContents;
  }

  static bool absolute(YGNodeRef node) {
    return YGNodeStyleGetPositionType(node) == YGPositionTypeAbsolute;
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

  // The deepest of the contents of the children in flow, or what a 3D leaf
  // holds
  float deepest(YGNodeRef node) const {
    if (isDeepLeaf(node)) {
      return measured(node);
    }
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
  explicit Fuzzer(
      uint32_t seed,
      YGConfigConstRef config = YGConfigGetDefault(),
      bool measured = false,
      bool emulated = false)
      : random_{seed},
        config_{config},
        measured_{measured},
        emulated_{emulated} {
    root_ = YGNodeNewWithConfig(config_);
    const int count = pick(14);
    for (int i = 0; i < count; i++) {
      insert();
    }
    for (const auto node : nodes()) {
      style2d(node);
      styleDepth(node);
    }
    if (measured_) {
      for (const auto node : nodes()) {
        if (YGNodeGetChildCount(node) == 0 && pick(3) != 0) {
          leaf(node).deep = pick(4) != 0;
          setLeafFunc(node);
        }
      }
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
    if (measured_ && YGNodeGetChildCount(node) == 0 && pick(2) == 0) {
      editLeaf(node);
      return;
    }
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

  // A tree with the styles and measure functions of `node`, built from nothing,
  // whose leaves get contexts of their own in `leaves`
  YGNodeRef rebuild(YGNodeRef node, std::vector<std::unique_ptr<Leaf>>& leaves)
      const {
    const YGNodeRef copy = YGNodeNewWithConfig(config_);
    YGNodeCopyStyle(copy, node);
    YGNodeSetAlwaysFormsContainingBlock(
        copy, YGNodeGetAlwaysFormsContainingBlock(node));
    if (YGNodeHasMeasureFunc(node)) {
      leaves.push_back(std::make_unique<Leaf>(*leafOf(node)));
      YGNodeSetContext(copy, leaves.back().get());
      setLeafFunc(copy);
    }
    for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
      YGNodeInsertChild(copy, rebuild(YGNodeGetChild(node, i), leaves), i);
    }
    return copy;
  }

 private:
  // The context of a node, made the first time with random natural sizes
  Leaf& leaf(YGNodeRef node) {
    if (leafOf(node) == nullptr) {
      leaves_.push_back(std::make_unique<Leaf>());
      leaves_.back()->natural = natural();
      leaves_.back()->emulated = emulated_;
      YGNodeSetContext(node, leaves_.back().get());
    }
    return *leafOf(node);
  }

  YGSize3D natural() {
    const auto width = static_cast<float>(pick(120));
    const auto height = static_cast<float>(pick(80));
    const auto depth = static_cast<float>(pick(120));
    return {.width = width, .height = height, .depth = depth};
  }

  // Changes what a childless node measures, or whether it does
  void editLeaf(YGNodeRef node) {
    switch (pick(5)) {
      case 0:
        YGNodeSetMeasureFunc3D(node, nullptr);
        break;
      case 1:
        leaf(node).deep = false;
        setLeafFunc(node);
        break;
      case 2:
        leaf(node).deep = true;
        setLeafFunc(node);
        break;
      case 3:
        leaf(node).deep = true;
        leaf(node).other = !leaf(node).other;
        setLeafFunc(node);
        break;
      default:
        if (YGNodeHasMeasureFunc(node)) {
          leaf(node).natural = natural();
          YGNodeMarkDirty(node);
        } else {
          leaf(node).deep = true;
          setLeafFunc(node);
        }
        break;
    }
  }

  void insert() {
    auto all = nodes();
    // A measured node takes no children
    std::erase_if(
        all, [](YGNodeRef node) { return YGNodeHasMeasureFunc(node); });
    if (all.empty()) {
      return;
    }
    const auto parent =
        all[static_cast<size_t>(pick(static_cast<int>(all.size())))];
    const YGNodeRef child = YGNodeNewWithConfig(config_);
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
  YGConfigConstRef config_;
  bool measured_;
  bool emulated_;
  YGNodeRef root_{};
  std::vector<std::unique_ptr<Leaf>> leaves_;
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
      std::vector<std::unique_ptr<Leaf>> leaves;
      const YGNodeRef fresh = fuzzer.rebuild(fuzzer.root(), leaves);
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

TEST(YogaTest, depth_of_random_3d_leaves_agrees_with_a_direct_solver) {
  const YGConfigRef config = YGConfigNew();
  // The automatic minimum size on: its min-content walk measures leaves too
  YGConfigSetErrata(config, YGErrataNone);
  // The boxes read back are then the ones that were measured
  YGConfigSetPointScaleFactor(config, 0);
  size_t offers = 0;
  size_t leafDepths = 0;
  size_t compared = 0;
  for (uint32_t seed = 0; seed < 100; seed++) {
    Fuzzer fuzzer{seed, config, true};
    float width = 100.0f + static_cast<float>(fuzzer.pick(100));
    float around = fuzzer.pick(2) == 0 ? YGUndefined
                                       : static_cast<float>(fuzzer.pick(120));
    for (int step = 0; step < 6; step++) {
      const auto nodes = fuzzer.nodes();
      for (const auto node : nodes) {
        if (leafOf(node) != nullptr) {
          leafOf(node)->offers.clear();
        }
      }
      YGNodeCalculateLayout3D(
          fuzzer.root(), width, 100, around, YGDirectionLTR);
      const Solver solver{fuzzer.root(), around};
      std::vector<std::unique_ptr<Leaf>> leaves;
      const YGNodeRef fresh = fuzzer.rebuild(fuzzer.root(), leaves);
      YGNodeCalculateLayout3D(fresh, width, 100, around, YGDirectionLTR);
      std::vector<YGNodeRef> freshNodes{fresh};
      for (size_t i = 0; i < freshNodes.size(); i++) {
        for (size_t j = 0; j < YGNodeGetChildCount(freshNodes[i]); j++) {
          freshNodes.push_back(YGNodeGetChild(freshNodes[i], j));
        }
      }
      ASSERT_EQ(nodes.size(), freshNodes.size());
      // A 2D layout can depend on the layouts before it, also with no depth.
      // Depths are compared with the fresh tree when its boxes are the same.
      bool sameBoxes = true;
      for (size_t i = 0; i < nodes.size(); i++) {
        sameBoxes = sameBoxes &&
            YGNodeLayoutGetWidth(nodes[i]) ==
                YGNodeLayoutGetWidth(freshNodes[i]) &&
            YGNodeLayoutGetHeight(nodes[i]) ==
                YGNodeLayoutGetHeight(freshNodes[i]);
      }
      for (size_t i = 0; i < nodes.size(); i++) {
        const auto node = nodes[i];
        const std::string where = describe(seed, step, i);
        if (isDeepLeaf(node) && solver.shown(node)) {
          const auto [limit, mode] = solver.offered(node);
          for (const auto& [seen, seenMode] : leafOf(node)->offers) {
            ASSERT_EQ(seenMode, mode) << "offered mode, " << where;
            if (mode != YGMeasureModeUndefined) {
              ASSERT_NEAR(seen, limit, 0.001) << "offered depth, " << where;
            } else {
              ASSERT_TRUE(std::isnan(seen)) << "offered depth, " << where;
            }
            offers++;
          }
          leafDepths += YGNodeLayoutGetDepth(node) > 0 ? 1 : 0;
        }
        const float depth = YGNodeLayoutGetDepth(node);
        const float z = YGNodeLayoutGetZ(node);
        ASSERT_NEAR(depth, solver.depth(node), 0.001) << "solver, " << where;
        ASSERT_NEAR(z, solver.z(node), 0.001) << "solver, " << where;
        if (sameBoxes) {
          ASSERT_EQ(depth, YGNodeLayoutGetDepth(freshNodes[i]))
              << "live against fresh, " << where;
          ASSERT_EQ(z, YGNodeLayoutGetZ(freshNodes[i]))
              << "live against fresh, " << where;
        }
      }
      compared += sameBoxes ? 1 : 0;
      YGNodeFreeRecursive(fresh);
      for (int i = fuzzer.pick(3); i >= 0; i--) {
        fuzzer.edit();
      }
      if (fuzzer.pick(4) == 0) {
        around = fuzzer.pick(2) == 0 ? YGUndefined
                                     : static_cast<float>(fuzzer.pick(120));
      }
      if (fuzzer.pick(4) == 0) {
        width = 100.0f + static_cast<float>(fuzzer.pick(100));
      }
    }
  }
  // The trees do have 3D leaves that are asked and that have a depth
  EXPECT_GT(offers, 300u);
  EXPECT_GT(leafDepths, 300u);
  EXPECT_GT(compared, 500u);
  YGConfigFree(config);
}

// The 2D tree of a 3D layout is the 2D tree of a host that knows each limit,
// marks dirty the leaves whose limit changes and never heard of depth: what a
// 2D layout remembers is all the history a 3D one has
TEST(YogaTest, depth_of_random_3d_leaves_lays_out_2d_as_a_host_would) {
  const YGConfigRef config = YGConfigNew();
  // The automatic minimum size on: its min-content walk measures leaves too
  YGConfigSetErrata(config, YGErrataNone);
  size_t changed = 0;
  for (uint32_t seed = 0; seed < 500; seed++) {
    Fuzzer deep{seed, config, true};
    Fuzzer flat{seed, config, true, true};
    // What is around the trees, apart from the random numbers of the two, which
    // make the same edits
    std::mt19937 host{seed + 7};
    const auto someWidth = [&] {
      return 100.0f + static_cast<float>(host() % 100);
    };
    const auto someDepth = [&] {
      return host() % 2 == 0 ? YGUndefined : static_cast<float>(host() % 120);
    };
    float width = someWidth();
    float around = someDepth();
    for (int step = 0; step < 6; step++) {
      const auto nodes = deep.nodes();
      const auto expected = flat.nodes();
      ASSERT_EQ(nodes.size(), expected.size());
      // A 2D layout of the 3D tree offers what the last 3D one did
      const bool only2D = host() % 3 == 0;
      const Solver solver{flat.root(), around};
      for (const auto node : expected) {
        if (only2D || !isDeepLeaf(node) || !solver.shown(node)) {
          continue;
        }
        const auto [limit, mode] = solver.offered(node);
        Leaf& leaf = *leafOf(node);
        if (mode != leaf.limitMode ||
            (mode != YGMeasureModeUndefined && limit != leaf.limit)) {
          leaf.limit = limit;
          leaf.limitMode = mode;
          YGNodeMarkDirty(node);
          changed++;
        }
      }
      YGNodeCalculateLayout(flat.root(), width, 100, YGDirectionLTR);
      if (only2D) {
        YGNodeCalculateLayout(deep.root(), width, 100, YGDirectionLTR);
      } else {
        YGNodeCalculateLayout3D(
            deep.root(), width, 100, around, YGDirectionLTR);
      }
      for (size_t i = 0; i < nodes.size(); i++) {
        ASSERT_EQ(results2D(nodes[i]), results2D(expected[i]))
            << describe(seed, step, i);
      }
      for (int i = flat.pick(3); i >= 0; i--) {
        flat.edit();
      }
      for (int i = deep.pick(3); i >= 0; i--) {
        deep.edit();
      }
      if (host() % 2 == 0) {
        around = someDepth();
      }
      if (host() % 4 == 0) {
        width = someWidth();
      }
    }
  }
  EXPECT_GT(changed, 500u);
  YGConfigFree(config);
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
