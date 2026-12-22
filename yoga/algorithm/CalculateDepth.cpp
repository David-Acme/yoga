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
// from the leaves up finds the depth of each node's content, and one from the
// root down settles every depth and z. Only nodes with a depth record are
// visited, each once per pass. A node without one is flat: it is told where its
// results come from, and they are derived from its parent's record.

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

// A percentage padding with nothing to resolve against is 0
float resolvedPadding(StyleLength length, float base) {
  return std::max(finite(length.resolve(base).unwrap()), 0.0f);
}

float paddingSum(const DepthLayout& layout) {
  return finite(layout.paddingBack + layout.paddingFront);
}

void resolvePadding(const DepthStyle& style, float base, DepthLayout& layout) {
  layout.paddingBack = resolvedPadding(style.padding[YGDepthEdgeBack], base);
  layout.paddingFront = resolvedPadding(style.padding[YGDepthEdgeFront], base);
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

bool isContainingBlock(const Node* node) {
  return node->style().positionType() != PositionType::Static ||
      node->alwaysFormsContainingBlock();
}

// Takes the children this layout writes, as the 2D layout does, also those
// that display: contents puts between a node and its layout children
void cloneDepthChildren(Node* node) {
  node->cloneChildrenIfNeeded();
  if (node->hasContentsChildren()) [[unlikely]] {
    for (Node* child : node->getChildren()) {
      if (child->style().display() == Display::Contents) {
        child->getLayout().setDepthSource(DepthSource::PassThrough);
        // It is no box: nothing may be read from the layout of one it had
        if (NodeDepth* const record = child->getDepth()) {
          record->layout = {};
        }
        cloneDepthChildren(child);
      }
    }
  }
}

// Under display: none every result is 0 already, but the children of a node
// with a record are still this tree's after a 3D layout
void cloneHiddenChildren(Node* node) {
  node->cloneChildrenIfNeeded();
  for (Node* child : node->getChildren()) {
    if (child->getDepth() != nullptr) {
      cloneHiddenChildren(child);
    }
  }
}

// From the leaves up: the depth of the contents of each node, and the depth it
// gives its parent's, where no percentage has anything to resolve against
float sizeFromContent(Node* node) {
  NodeDepth& record = *node->getDepth();
  cloneDepthChildren(node);

  float content = 0.0f;
  for (Node* child : node->getLayoutChildren()) {
    if (child->getDepth() == nullptr ||
        child->style().display() == Display::None) {
      continue;
    }
    const float depth = sizeFromContent(child);
    if (child->style().positionType() != PositionType::Absolute) {
      content = std::max(content, depth);
    }
  }
  record.contentDepth = content;

  DepthLayout points;
  resolvePadding(record.style, YGUndefined, points);
  const float padding = paddingSum(points);
  float depth = resolvedSize(record.style.depth, YGUndefined);
  if (std::isnan(depth)) {
    depth = finite(content + padding);
  }
  return bound(record.style, depth, YGUndefined, padding);
}

// The containing block of a node's absolute children: its depth, and the
// distance from its back face to that of the node
struct Containing {
  float depth;
  float offset;
};

struct Placement {
  DepthLayout layout;
  // Percentages of the children resolve against a definite depth only
  bool definite;
};

// The depth, z, padding and alignment of a child of a node whose own are
// settled. `content` is the depth of what the child holds.
Placement place(
    const DepthStyle& style,
    float content,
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

  Placement result{.layout = {}, .definite = true};
  DepthLayout& layout = result.layout;
  resolvePadding(style, base, layout);
  layout.alignItems = style.alignItems == YGDepthAlignAuto ? YGDepthAlignBack
                                                           : style.alignItems;

  float depth = resolvedSize(style.depth, base);
  if (std::isnan(depth)) {
    // Only a depth that no base would resolve stretches, as in CSS
    const bool isAuto = std::isnan(resolvedSize(style.depth, 1.0f));
    if (absolute && !std::isnan(back) && !std::isnan(front)) {
      depth = std::max(finite(containing.depth - back - front), 0.0f);
    } else if (!absolute && isAuto && align == YGDepthAlignStretch) {
      depth = inner;
    } else {
      depth = finite(content + paddingSum(layout));
      result.definite = false;
    }
  }
  layout.depth = bound(style, depth, base, paddingSum(layout));

  float z = 0.0f;
  if (absolute && !(std::isnan(back) && std::isnan(front))) {
    z = (std::isnan(back) ? containing.depth - front - layout.depth : back) -
        containing.offset;
  } else {
    const float free = finite(inner - layout.depth);
    z = parent.paddingBack +
        (align == YGDepthAlignCenter      ? free / 2.0f
             : align == YGDepthAlignFront ? free
                                          : 0.0f);
    if (positionType == PositionType::Relative) {
      z += !std::isnan(back) ? back : !std::isnan(front) ? -front : 0.0f;
    }
  }
  layout.z = finite(z);
  return result;
}

// From the root down: the depth and z of every child of a node whose own are
// settled, and where the results of those without a record come from
void placeChildren(Node* node, bool definite, Containing containing) {
  const DepthLayout& parent = node->getDepth()->layout;
  for (Node* child : node->getLayoutChildren()) {
    NodeDepth* const record = child->getDepth();
    if (child->style().display() == Display::None) {
      if (record != nullptr) {
        cloneHiddenChildren(child);
      }
      continue;
    }
    const PositionType positionType = child->style().positionType();
    if (record == nullptr) {
      child->getLayout().setDepthSource(
          positionType == PositionType::Absolute ? DepthSource::ParentAbsolute
                                                 : DepthSource::ParentInFlow);
      continue;
    }
    const Placement placement = place(
        record->style,
        record->contentDepth,
        positionType,
        parent,
        definite,
        containing);
    record->layout = placement.layout;
    child->getLayout().setDepthSource(DepthSource::Record);
    placeChildren(
        child,
        placement.definite,
        isContainingBlock(child)
            ? Containing{placement.layout.depth, 0.0f}
            : Containing{
                  containing.depth,
                  finite(containing.offset + placement.layout.z)});
  }
}

} // namespace

void calculateDepthLayout(Node* root, float ownerDepth) {
  ownerDepth =
      std::isfinite(ownerDepth) ? std::max(ownerDepth, 0.0f) : YGUndefined;
  // The root is laid out whatever its display, as in the 2D layout
  if (!std::isnan(ownerDepth)) {
    root->ensureDepth();
  }
  NodeDepth* const record = root->getDepth();
  if (record == nullptr) {
    // A root that takes no depth and holds no depth style is flat
    root->getLayout().setDepthSource(DepthSource::None);
    return;
  }
  sizeFromContent(root);

  // An auto depth takes the depth of the box around the root
  const DepthStyle& style = record->style;
  DepthLayout& layout = record->layout;
  resolvePadding(style, ownerDepth, layout);
  layout.alignItems = style.alignItems == YGDepthAlignAuto ? YGDepthAlignBack
                                                           : style.alignItems;
  bool definite = true;
  float depth = resolvedSize(style.depth, ownerDepth);
  if (std::isnan(depth)) {
    depth = ownerDepth;
  }
  if (std::isnan(depth)) {
    depth = finite(record->contentDepth + paddingSum(layout));
    definite = false;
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
  root->getLayout().setDepthSource(DepthSource::Record);
  placeChildren(root, definite, {layout.depth, 0.0f});
}

DepthLayout depthLayoutOf(const Node* node) {
  const DepthSource source = node->getLayout().depthSource();
  if (source == DepthSource::Record) {
    return node->getDepth()->layout;
  }
  if (source == DepthSource::None || source == DepthSource::PassThrough) {
    return {};
  }
  const Node* parent = node->getOwner();
  while (parent != nullptr &&
         parent->getLayout().depthSource() == DepthSource::PassThrough) {
    parent = parent->getOwner();
  }
  if (parent == nullptr || parent->getDepth() == nullptr) {
    return {};
  }
  return place(
             DepthStyle{},
             0.0f,
             source == DepthSource::ParentAbsolute ? PositionType::Absolute
                                                   : PositionType::Relative,
             parent->getDepth()->layout,
             false,
             {0.0f, 0.0f})
      .layout;
}

} // namespace facebook::yoga
