/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <cmath>
#include <limits>

#include <yoga/algorithm/CalculateDepth.h>

// Depth is a third axis that the 2D layout does not read. After it, one pass
// from the leaves up finds the depth each node takes from its content, and one
// from the root down settles every depth and z. Only nodes with a depth record
// are visited, each once per pass: the others are flat, and their results
// follow from their parent's when they are read.

namespace facebook::yoga {

namespace {

constexpr float kLargest = std::numeric_limits<float>::max();

// Sums and products of huge lengths stay numbers
float finite(float value) {
  return std::isnan(value) ? 0.0f : std::clamp(value, -kLargest, kLargest);
}

// A depth, minimum or maximum, or YGUndefined when it sets none: auto,
// undefined, negative, or a percentage with nothing to resolve against.
float resolvedSize(const StyleSizeLength& length, float base) {
  const float value = length.resolve(base).unwrap();
  return value >= 0.0f ? std::min(value, kLargest) : YGUndefined;
}

// An inset, or YGUndefined when it is not set or cannot be resolved
float resolvedInset(StyleLength length, float base) {
  const float value = length.resolve(base).unwrap();
  return std::isnan(value) ? YGUndefined : finite(value);
}

float resolvedPadding(StyleLength length, float width) {
  return std::max(finite(length.resolve(width).unwrap()), 0.0f);
}

float paddingSum(const DepthLayout& layout) {
  return finite(layout.paddingBack + layout.paddingFront);
}

// The minimum wins over the maximum, as in CSS, and the padding over both
float bound(const DepthStyle& style, float depth, float base, float padding) {
  const float maximum = resolvedSize(style.maxDepth, base);
  if (depth > maximum) {
    depth = maximum;
  }
  const float minimum = resolvedSize(style.minDepth, base);
  if (depth < minimum) {
    depth = minimum;
  }
  return std::max(depth, padding);
}

float contentBoxDepth(const DepthLayout& layout) {
  return std::max(finite(layout.depth - paddingSum(layout)), 0.0f);
}

float horizontal(const Node* node, bool withPadding) {
  const LayoutResults& layout = node->getLayout();
  float width = layout.rawDimension(Dimension::Width) -
      layout.border(PhysicalEdge::Left) - layout.border(PhysicalEdge::Right);
  if (withPadding) {
    width -= layout.padding(PhysicalEdge::Left) +
        layout.padding(PhysicalEdge::Right);
  }
  return std::max(finite(width), 0.0f);
}

bool isContainingBlock(const Node* node) {
  return node->style().positionType() != PositionType::Static ||
      node->alwaysFormsContainingBlock();
}

// Clones the children this layout writes, also those that display: contents
// puts between a node and its layout children
void cloneDepthChildren(Node* node) {
  node->cloneChildrenIfNeeded();
  if (node->hasContentsChildren()) [[unlikely]] {
    for (Node* child : node->getChildren()) {
      if (child->style().display() == Display::Contents) {
        cloneDepthChildren(child);
      }
    }
  }
}

void zeroDepthLayout(Node* node) {
  node->getDepth()->layout = {};
  node->cloneChildrenIfNeeded();
  for (Node* child : node->getChildren()) {
    if (child->getDepth() != nullptr) {
      zeroDepthLayout(child);
    }
  }
}

// From the leaves up: the depth each node takes when nothing else gives it one.
// `paddingWidth` is the width its percentage paddings resolve against, and
// `containingWidth` that of the containing block around it. Returns whether the
// node or one below it sets a depth style.
bool sizeFromContent(Node* node, float paddingWidth, float containingWidth) {
  NodeDepth& record = *node->getDepth();
  const DepthStyle& style = record.style;
  DepthLayout& layout = record.layout;
  layout.paddingBack =
      resolvedPadding(style.padding[YGDepthEdgeBack], paddingWidth);
  layout.paddingFront =
      resolvedPadding(style.padding[YGDepthEdgeFront], paddingWidth);
  layout.alignItems = style.alignItems == YGDepthAlignAuto ? YGDepthAlignBack
                                                           : style.alignItems;

  cloneDepthChildren(node);
  if (isContainingBlock(node)) {
    containingWidth = horizontal(node, false);
  }
  const float innerWidth = horizontal(node, true);

  bool setsDepth = style != DepthStyle{};
  float content = 0.0f;
  for (Node* child : node->getLayoutChildren()) {
    if (child->getDepth() == nullptr ||
        child->style().display() == Display::None) {
      continue;
    }
    const bool absolute =
        child->style().positionType() == PositionType::Absolute;
    setsDepth |= sizeFromContent(
        child, absolute ? containingWidth : innerWidth, containingWidth);
    if (!absolute) {
      content = std::max(content, child->getDepth()->contentDepth);
    }
  }

  const float padding = paddingSum(layout);
  float depth = resolvedSize(style.depth, YGUndefined);
  if (std::isnan(depth)) {
    depth = finite(content + padding);
  }
  record.contentDepth = bound(style, depth, YGUndefined, padding);
  return setsDepth;
}

// The containing block of a node's absolute children: its depth, and the
// distance from its back face to that of the node
struct Containing {
  float depth;
  float offset;
};

struct Placement {
  float depth;
  float z;
  // Percentages of the children resolve against a definite depth only
  bool definite;
};

Placement place(
    const DepthStyle& style,
    const DepthLayout& own,
    float contentDepth,
    PositionType positionType,
    const DepthLayout& parent,
    bool parentDefinite,
    Containing containing) {
  const bool absolute = positionType == PositionType::Absolute;
  const float inner = contentBoxDepth(parent);
  const float base = absolute ? containing.depth
      : parentDefinite        ? inner
                              : YGUndefined;
  const float back = resolvedInset(style.position[YGDepthEdgeBack], base);
  const float front = resolvedInset(style.position[YGDepthEdgeFront], base);
  const YGDepthAlign align =
      style.alignSelf == YGDepthAlignAuto ? parent.alignItems : style.alignSelf;

  bool definite = true;
  float depth = resolvedSize(style.depth, base);
  if (std::isnan(depth)) {
    // Only a depth that no base would resolve stretches, as in CSS
    const bool isAuto = std::isnan(resolvedSize(style.depth, 1.0f));
    if (absolute && !std::isnan(back) && !std::isnan(front)) {
      depth = std::max(finite(containing.depth - back - front), 0.0f);
    } else if (!absolute && isAuto && align == YGDepthAlignStretch) {
      depth = inner;
    } else {
      depth = contentDepth;
      definite = false;
    }
  }
  depth = bound(style, depth, base, paddingSum(own));

  float z = 0.0f;
  if (absolute && !(std::isnan(back) && std::isnan(front))) {
    z = (std::isnan(back) ? containing.depth - front - depth : back) -
        containing.offset;
  } else {
    const float free = finite(inner - depth);
    z = parent.paddingBack +
        (align == YGDepthAlignCenter      ? free / 2.0f
             : align == YGDepthAlignFront ? free
                                          : 0.0f);
    if (positionType == PositionType::Relative) {
      z += !std::isnan(back) ? back : !std::isnan(front) ? -front : 0.0f;
    }
  }
  return {depth, finite(z), definite};
}

// From the root down: the depth and z of every child of a node whose own depth
// is settled
void placeChildren(Node* node, bool definite, Containing containing) {
  const DepthLayout& parent = node->getDepth()->layout;
  for (Node* child : node->getLayoutChildren()) {
    NodeDepth* const record = child->getDepth();
    if (record == nullptr) {
      continue;
    }
    if (child->style().display() == Display::None) {
      zeroDepthLayout(child);
      continue;
    }
    const Placement placement = place(
        record->style,
        record->layout,
        record->contentDepth,
        child->style().positionType(),
        parent,
        definite,
        containing);
    record->layout.depth = placement.depth;
    record->layout.z = placement.z;
    placeChildren(
        child,
        placement.definite,
        isContainingBlock(child)
            ? Containing{placement.depth, 0.0f}
            : Containing{
                  containing.depth, finite(containing.offset + placement.z)});
  }
}

} // namespace

void calculateDepthLayout(Node* root, float ownerWidth, float ownerDepth) {
  NodeDepth* const record = root->getDepth();
  if (record == nullptr) {
    return;
  }
  ownerDepth =
      std::isfinite(ownerDepth) ? std::max(ownerDepth, 0.0f) : YGUndefined;
  // A tree that sets no depth style is flat, whatever box is around it
  if (root->style().display() == Display::None ||
      !sizeFromContent(root, ownerWidth, horizontal(root, false))) {
    zeroDepthLayout(root);
    return;
  }

  // The root takes the depth of the box around it, as it takes its height
  const DepthStyle& style = record->style;
  DepthLayout& layout = record->layout;
  bool definite = true;
  float depth = resolvedSize(style.depth, ownerDepth);
  if (std::isnan(depth)) {
    const float maximum = resolvedSize(style.maxDepth, ownerDepth);
    if (!std::isnan(maximum)) {
      depth = std::min(record->contentDepth, maximum);
      definite = false;
    } else if (!std::isnan(ownerDepth)) {
      depth = ownerDepth;
    } else {
      depth = record->contentDepth;
      definite = false;
    }
  }
  layout.depth = bound(style, depth, ownerDepth, paddingSum(layout));
  layout.z = 0.0f;
  if (root->style().positionType() != PositionType::Static) {
    const float back =
        resolvedInset(style.position[YGDepthEdgeBack], ownerDepth);
    const float front =
        resolvedInset(style.position[YGDepthEdgeFront], ownerDepth);
    layout.z = !std::isnan(back) ? back : !std::isnan(front) ? -front : 0.0f;
  }
  placeChildren(root, definite, {layout.depth, 0.0f});
}

DepthLayout depthLayoutOf(const Node* node) {
  const Display display = node->style().display();
  if (display == Display::None || display == Display::Contents) {
    return {};
  }
  if (const NodeDepth* const record = node->getDepth()) {
    return record->layout;
  }
  const Node* parent = node->getOwner();
  while (parent != nullptr && parent->style().display() == Display::Contents) {
    parent = parent->getOwner();
  }
  if (parent == nullptr || parent->getDepth() == nullptr) {
    return {};
  }
  const Placement placement = place(
      DepthStyle{},
      DepthLayout{},
      0.0f,
      node->style().positionType(),
      parent->getDepth()->layout,
      false,
      {0.0f, 0.0f});
  return {.depth = placement.depth, .z = placement.z};
}

} // namespace facebook::yoga
