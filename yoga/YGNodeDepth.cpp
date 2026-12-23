/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/Yoga.h>
#include <yoga/algorithm/CalculateDepth.h>
#include <yoga/node/Node.h>

#include <atomic>

using namespace facebook;
using namespace facebook::yoga;

namespace {

// Whether a node of the process has had a 3D measure function. Until then no
// tree has a leaf to offer a depth to, and a 3D layout skips that pass, so that
// trees with depth and no 3D leaf do not pay for it.
std::atomic<bool> hasMeasureFunc3D{false};

// A depth edit leaves the 2D tree clean, since it cannot change the 2D layout:
// every 3D layout reads the current depth styles. A value equal to the one the
// node has changes nothing, so the default allocates nothing.
template <typename Edit>
void editDepthStyle(YGNodeRef nodeRef, Edit&& edit) {
  Node* const node = resolveRef(nodeRef);
  DepthStyle style = node->getDepthStyle();
  edit(style);
  node->setDepthStyle(style);
}

const DepthStyle& depthStyle(YGNodeConstRef node) {
  return resolveRef(node)->getDepthStyle();
}

// The 2D measure function of a 3D leaf: the 3D one, at the depth offered. A
// display: contents child is offered nothing: the min-content walk measures it,
// but the pass that offers does not reach it, so what it holds is out of date.
YGSize measureWidthAndHeight(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const Node& self = *resolveRef(node);
  const DepthLeaf& leaf = self.getDepth()->leaf;
  const bool boxless =
      self.style().display() == Display::Contents && self.getOwner() != nullptr;
  const YGSize3D size = leaf.measure(
      node,
      width,
      widthMode,
      height,
      heightMode,
      boxless ? YGUndefined : offeredDepth(leaf),
      boxless ? YGMeasureModeUndefined : leaf.offeredMode);
  return {.width = size.width, .height = size.height};
}

} // namespace

const char* YGDepthEdgeToString(const YGDepthEdge value) {
  switch (value) {
    case YGDepthEdgeBack:
      return "back";
    case YGDepthEdgeFront:
      return "front";
  }
  return "unknown";
}

const char* YGDepthAlignToString(const YGDepthAlign value) {
  switch (value) {
    case YGDepthAlignAuto:
      return "auto";
    case YGDepthAlignBack:
      return "back";
    case YGDepthAlignCenter:
      return "center";
    case YGDepthAlignFront:
      return "front";
    case YGDepthAlignStretch:
      return "stretch";
  }
  return "unknown";
}

void YGNodeSetMeasureFunc3D(YGNodeRef nodeRef, YGMeasureFunc3D measureFunc) {
  Node* const node = resolveRef(nodeRef);
  const NodeDepth* const record = node->getDepth();
  const bool isSet = measureFunc == nullptr
      ? !node->hasMeasureFunc()
      : record != nullptr && record->leaf.measure == measureFunc;
  if (isSet) {
    return;
  }
  if (measureFunc == nullptr) {
    node->setMeasureFunc(nullptr);
  } else {
    // A 2D layout offers the last limit, so a 3D function that replaces
    // another inherits it. Any other node has none
    const DepthLeaf last = record != nullptr ? record->leaf : DepthLeaf{};
    node->setMeasureFunc(measureWidthAndHeight);
    node->ensureDepth().leaf = {
        .measure = measureFunc,
        .offered = last.offered,
        .offeredMode = last.offeredMode};
    hasMeasureFunc3D.store(true, std::memory_order_relaxed);
  }
  node->markDirtyAndPropagate();
}

void YGNodeStyleSetDepth(YGNodeRef node, float depth) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.depth = StyleSizeLength::points(depth);
  });
}

void YGNodeStyleSetDepthPercent(YGNodeRef node, float depth) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.depth = StyleSizeLength::percent(depth);
  });
}

void YGNodeStyleSetDepthAuto(YGNodeRef node) {
  editDepthStyle(
      node, [](DepthStyle& style) { style.depth = StyleSizeLength::ofAuto(); });
}

YGValue YGNodeStyleGetDepth(YGNodeConstRef node) {
  return (YGValue)depthStyle(node).depth;
}

void YGNodeStyleSetMinDepth(YGNodeRef node, float minDepth) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.minDepth = StyleSizeLength::points(minDepth);
  });
}

void YGNodeStyleSetMinDepthPercent(YGNodeRef node, float minDepth) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.minDepth = StyleSizeLength::percent(minDepth);
  });
}

YGValue YGNodeStyleGetMinDepth(YGNodeConstRef node) {
  return (YGValue)depthStyle(node).minDepth;
}

void YGNodeStyleSetMaxDepth(YGNodeRef node, float maxDepth) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.maxDepth = StyleSizeLength::points(maxDepth);
  });
}

void YGNodeStyleSetMaxDepthPercent(YGNodeRef node, float maxDepth) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.maxDepth = StyleSizeLength::percent(maxDepth);
  });
}

YGValue YGNodeStyleGetMaxDepth(YGNodeConstRef node) {
  return (YGValue)depthStyle(node).maxDepth;
}

void YGNodeStyleSetDepthPadding(
    YGNodeRef node,
    YGDepthEdge edge,
    float padding) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.padding[edge] = StyleLength::points(padding);
  });
}

void YGNodeStyleSetDepthPaddingPercent(
    YGNodeRef node,
    YGDepthEdge edge,
    float padding) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.padding[edge] = StyleLength::percent(padding);
  });
}

YGValue YGNodeStyleGetDepthPadding(YGNodeConstRef node, YGDepthEdge edge) {
  return (YGValue)depthStyle(node).padding[edge];
}

void YGNodeStyleSetDepthPosition(
    YGNodeRef node,
    YGDepthEdge edge,
    float position) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.position[edge] = StyleLength::points(position);
  });
}

void YGNodeStyleSetDepthPositionPercent(
    YGNodeRef node,
    YGDepthEdge edge,
    float position) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.position[edge] = StyleLength::percent(position);
  });
}

void YGNodeStyleSetDepthPositionAuto(YGNodeRef node, YGDepthEdge edge) {
  editDepthStyle(node, [&](DepthStyle& style) {
    style.position[edge] = StyleLength::ofAuto();
  });
}

YGValue YGNodeStyleGetDepthPosition(YGNodeConstRef node, YGDepthEdge edge) {
  return (YGValue)depthStyle(node).position[edge];
}

void YGNodeStyleSetDepthAlignItems(YGNodeRef node, YGDepthAlign alignItems) {
  editDepthStyle(
      node, [&](DepthStyle& style) { style.alignItems = alignItems; });
}

YGDepthAlign YGNodeStyleGetDepthAlignItems(YGNodeConstRef node) {
  return depthStyle(node).alignItems;
}

void YGNodeStyleSetDepthAlignSelf(YGNodeRef node, YGDepthAlign alignSelf) {
  editDepthStyle(node, [&](DepthStyle& style) { style.alignSelf = alignSelf; });
}

YGDepthAlign YGNodeStyleGetDepthAlignSelf(YGNodeConstRef node) {
  return depthStyle(node).alignSelf;
}

void YGNodeCalculateLayout3D(
    YGNodeRef node,
    float availableWidth,
    float availableHeight,
    float availableDepth,
    YGDirection ownerDirection) {
  if (hasMeasureFunc3D.load(std::memory_order_relaxed)) {
    offerDepth(resolveRef(node), availableDepth);
  }
  YGNodeCalculateLayout(node, availableWidth, availableHeight, ownerDirection);
  calculateDepthLayout(resolveRef(node), availableDepth);
}

float YGNodeLayoutGetDepth(YGNodeConstRef node) {
  return depthLayoutOf(resolveRef(node)).depth;
}

float YGNodeLayoutGetZ(YGNodeConstRef node) {
  return depthLayoutOf(resolveRef(node)).z;
}
