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
#include <yoga/debug/Log.h>

// Depth is a third axis that the 2D layout does not read. Before it, one pass
// from the root down offers each 3D leaf the depth around it, which its width
// and height can depend on. After it, one pass from the leaves up finds the
// depth of each node's content, and one from the root down settles every depth
// and z. Only nodes with a depth record are visited, each once per pass. A node
// without one is flat: it is told where its results come from, and they are
// derived from its parent's record.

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

inline void
resolvePadding(const DepthStyle& style, float base, DepthLayout& layout) {
  layout.paddingBack = resolvedPadding(style.padding[YGDepthEdgeBack], base);
  layout.paddingFront = resolvedPadding(style.padding[YGDepthEdgeFront], base);
}

// The minimum wins over the maximum, as in CSS, and the padding over both
inline float
bound(const DepthStyle& style, float depth, float base, float padding) {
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

// The depth around the root that a host gave, or YGUndefined when there is none
float validOwnerDepth(float ownerDepth) {
  return std::isfinite(ownerDepth) ? std::max(ownerDepth, 0.0f) : YGUndefined;
}

// The depth a node takes from what is around it, or YGUndefined when it comes
// from its content. `around` is the depth it sits in, the containing one of an
// absolute node and the content box of the parent of any other, or YGUndefined
// when only the content will tell.
float depthFromAround(
    const StyleSizeLength& length,
    float base,
    float around,
    bool absolute,
    float back,
    float front,
    YGDepthAlign align) {
  const float depth = resolvedSize(length, base);
  if (!std::isnan(depth) || std::isnan(around)) {
    return depth;
  }
  if (absolute && !std::isnan(back) && !std::isnan(front)) {
    return std::max(finite(around - back - front), 0.0f);
  }
  // Only a depth that no base would resolve stretches, as in CSS
  if (!absolute && align == YGDepthAlignStretch &&
      std::isnan(resolvedSize(length, 1.0f))) {
    return around;
  }
  return YGUndefined;
}

// The depth of the root that does not come from its content
float rootDepthFromAround(const DepthStyle& style, float ownerDepth) {
  const float depth = resolvedSize(style.depth, ownerDepth);
  return std::isnan(depth) ? ownerDepth : depth;
}

YGDepthAlign alignmentOfItems(const DepthStyle& style) {
  return style.alignItems == YGDepthAlignAuto ? YGDepthAlignBack
                                              : style.alignItems;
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
        child->setDepthSource(DepthSource::PassThrough);
        // It is no box: nothing may be read from the layout of one it had
        if (NodeDepth* const record = child->getDepth()) {
          record->layout = {};
        }
        cloneDepthChildren(child);
      }
    }
  }
}

// What the pass before the 2D layout offers a node or its containing block: the
// depth of its border box when nothing later can change it, else the most it
// may take, and YGUndefined when nothing bounds that.
struct Offer {
  float depth;
  bool settled;
};

struct OfferedBox {
  Offer offer;
  float padding;
  YGDepthAlign alignItems;
};

// The offer to a node sized by its content: what is around it, or its own
// maximum where nothing is, within its bounds
Offer offerWithin(
    const DepthStyle& style,
    float most,
    float base,
    float padding) {
  if (std::isnan(most)) {
    most = resolvedSize(style.maxDepth, base);
  }
  return {bound(style, most, base, padding), false};
}

float contentBoxDepth(const OfferedBox& box) {
  return std::isnan(box.offer.depth)
      ? YGUndefined
      : std::max(finite(box.offer.depth - box.padding), 0.0f);
}

OfferedBox offerRoot(const DepthStyle& style, float ownerDepth) {
  DepthLayout layout;
  resolvePadding(style, ownerDepth, layout);
  const float padding = paddingSum(layout);
  const float depth = rootDepthFromAround(style, ownerDepth);
  return {
      .offer = std::isnan(depth)
          ? offerWithin(style, YGUndefined, ownerDepth, padding)
          : Offer{bound(style, depth, ownerDepth, padding), true},
      .padding = padding,
      .alignItems = alignmentOfItems(style)};
}

// As place() below, but before the 2D layout, so with no depth from any content
OfferedBox offerChild(
    const DepthStyle& style,
    bool absolute,
    const OfferedBox& parent,
    Offer containing) {
  const Offer around = absolute
      ? containing
      : Offer{contentBoxDepth(parent), parent.offer.settled};
  const float base = around.settled ? around.depth : YGUndefined;
  const float back = resolvedInset(style.position[YGDepthEdgeBack], base);
  const float front = resolvedInset(style.position[YGDepthEdgeFront], base);
  DepthLayout layout;
  resolvePadding(style, base, layout);
  const float padding = paddingSum(layout);
  const float depth = depthFromAround(
      style.depth,
      base,
      base,
      absolute,
      back,
      front,
      style.alignSelf == YGDepthAlignAuto ? parent.alignItems
                                          : style.alignSelf);

  OfferedBox result{
      .offer = {}, .padding = padding, .alignItems = alignmentOfItems(style)};
  if (!std::isnan(depth)) {
    result.offer = {bound(style, depth, base, padding), true};
    return result;
  }
  float most = around.depth;
  if (absolute && !std::isnan(most)) {
    most = std::max(
        finite(
            most - (std::isnan(back) ? 0.0f : back) -
            (std::isnan(front) ? 0.0f : front)),
        0.0f);
  }
  result.offer = offerWithin(style, most, base, padding);
  return result;
}

// Marks a node and those above it dirty, as YGNodeMarkDirty does, but with no
// dirtied callback up to the root being laid out: the 2D layout that follows
// cleans them
void markForLayout(Node* node, const Node* root) {
  while (node != nullptr && !node->isDirty()) {
    const YGDirtiedFunc dirtied = node->getDirtiedFunc();
    node->setDirtiedFunc(nullptr);
    node->setDirty(true);
    node->setDirtiedFunc(dirtied);
    node->setLayoutComputedFlexBasis(FloatOptional());
    if (node == root) {
      if (Node* const owner = node->getOwner()) {
        owner->markDirtyAndPropagate();
      }
      return;
    }
    node = node->getOwner();
  }
}

// Gives a 3D leaf the depth of its content box, and measures it again when that
// changed
void offerLeaf(
    Node* node,
    const Node* root,
    DepthLeaf& leaf,
    const OfferedBox& box) {
  const float inner = contentBoxDepth(box);
  const YGMeasureMode mode = box.offer.settled ? YGMeasureModeExactly
      : std::isnan(inner)                      ? YGMeasureModeUndefined
                                               : YGMeasureModeAtMost;
  const float offered = std::isnan(inner) ? 0.0f : inner;
  if (leaf.offeredMode != mode || leaf.offered != offered) {
    leaf.offeredMode = mode;
    leaf.offered = offered;
    leaf.isMeasured = false;
    markForLayout(node, root);
  }
}

void offerChildren(
    Node* node,
    const OfferedBox& box,
    Offer containing,
    const Node* root) {
  // Before anything is written below
  cloneDepthChildren(node);
  for (Node* child : node->getLayoutChildren()) {
    NodeDepth* const record = child->getDepth();
    if (record == nullptr || child->style().display() == Display::None) {
      continue;
    }
    const OfferedBox offered = offerChild(
        record->style,
        child->style().positionType() == PositionType::Absolute,
        box,
        containing);
    if (record->leaf.measure != nullptr) {
      offerLeaf(child, root, record->leaf, offered);
    } else {
      offerChildren(
          child,
          offered,
          isContainingBlock(child) ? offered.offer : containing,
          root);
    }
  }
}

// The content box of a node along one axis as laid out. Not the unrounded size
// the 2D layout keeps: that one can depend on earlier layouts where the box the
// host draws does not.
float contentSize(
    const LayoutResults& layout,
    Dimension axis,
    PhysicalEdge start,
    PhysicalEdge end) {
  const float paddingAndBorder = layout.padding(start) + layout.padding(end) +
      layout.border(start) + layout.border(end);
  return std::max(finite(layout.dimension(axis) - paddingAndBorder), 0.0f);
}

// The depth a 3D leaf measures at the size the 2D layout gave it
float measuredDepth(Node* node, DepthLeaf& leaf) {
  // A settled depth is the one offered, whatever the function would say
  if (leaf.offeredMode == YGMeasureModeExactly) {
    return leaf.offered;
  }
  const LayoutResults& layout = node->getLayout();
  const float width = contentSize(
      layout, Dimension::Width, PhysicalEdge::Left, PhysicalEdge::Right);
  const float height = contentSize(
      layout, Dimension::Height, PhysicalEdge::Top, PhysicalEdge::Bottom);
  const uint32_t configVersion = node->getConfig()->getVersion();
  if (!leaf.isMeasured || leaf.width != width || leaf.height != height ||
      leaf.direction != layout.direction() ||
      leaf.configVersion != configVersion) {
    const YGSize3D size = leaf.measure(
        node,
        width,
        YGMeasureModeExactly,
        height,
        YGMeasureModeExactly,
        offeredDepth(leaf),
        leaf.offeredMode);
    if (!(size.depth >= 0.0f)) {
      yoga::log(
          node,
          LogLevel::Warn,
          "Measure function returned an invalid depth to Yoga: [depth=%f]",
          size.depth);
    }
    leaf.isMeasured = true;
    leaf.width = width;
    leaf.height = height;
    leaf.direction = layout.direction();
    leaf.configVersion = configVersion;
    leaf.depth = std::max(finite(size.depth), 0.0f);
  }
  return leaf.depth;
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

  DepthLayout points;
  resolvePadding(record.style, YGUndefined, points);
  const float padding = paddingSum(points);
  float depth = resolvedSize(record.style.depth, YGUndefined);
  if (std::isnan(depth)) {
    // A 3D leaf has no children, and its content is what it measures
    if (record.leaf.measure != nullptr) {
      content = measuredDepth(node, record.leaf);
    }
    depth = finite(content + padding);
  }
  record.contentDepth = content;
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
  layout.alignItems = alignmentOfItems(style);

  float depth = depthFromAround(
      style.depth,
      base,
      absolute ? containing.depth : inner,
      absolute,
      back,
      front,
      align);
  if (std::isnan(depth)) {
    depth = finite(content + paddingSum(layout));
    result.definite = false;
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
    // Nothing under it is written: the 2D layout zeroed it
    if (child->style().display() == Display::None) {
      continue;
    }
    NodeDepth* const record = child->getDepth();
    const PositionType positionType = child->style().positionType();
    if (record == nullptr) {
      child->setDepthSource(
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
    child->setDepthSource(DepthSource::Record);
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

void offerDepth(Node* root, float ownerDepth) {
  // No record, no 3D leaf under it
  NodeDepth* const record = root->getDepth();
  if (record == nullptr) {
    return;
  }
  const OfferedBox box = offerRoot(record->style, validOwnerDepth(ownerDepth));
  if (record->leaf.measure != nullptr) {
    offerLeaf(root, root, record->leaf, box);
  } else {
    offerChildren(root, box, box.offer, root);
  }
}

void calculateDepthLayout(Node* root, float ownerDepth) {
  ownerDepth = validOwnerDepth(ownerDepth);
  // The root is laid out whatever its display, as in the 2D layout
  if (!std::isnan(ownerDepth)) {
    root->ensureDepth();
  }
  NodeDepth* const record = root->getDepth();
  if (record == nullptr) {
    // A root that takes no depth and holds no depth style is flat
    root->setDepthSource(DepthSource::None);
    return;
  }
  sizeFromContent(root);

  // An auto depth takes the depth of the box around the root
  const DepthStyle& style = record->style;
  DepthLayout& layout = record->layout;
  resolvePadding(style, ownerDepth, layout);
  layout.alignItems = alignmentOfItems(style);
  bool definite = true;
  float depth = rootDepthFromAround(style, ownerDepth);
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
  root->setDepthSource(DepthSource::Record);
  placeChildren(root, definite, {layout.depth, 0.0f});
}

DepthLayout depthLayoutOf(const Node* node) {
  const DepthSource source = node->depthSource();
  if (source == DepthSource::Record) {
    return node->getDepth()->layout;
  }
  if (source == DepthSource::None || source == DepthSource::PassThrough) {
    return {};
  }
  const Node* parent = node->getOwner();
  while (parent != nullptr &&
         parent->depthSource() == DepthSource::PassThrough) {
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
