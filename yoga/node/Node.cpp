/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <utility>

#include <yoga/algorithm/FlexDirection.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/debug/Log.h>
#include <yoga/node/Node.h>
#include <yoga/node/RoundingEpoch.h>
#include <yoga/numeric/Comparison.h>

namespace facebook::yoga {

namespace {
std::atomic<uint32_t> lastCloneStamp{0};
// The last one given before the latest layout ended
std::atomic<uint32_t> expiredCloneStamp{0};

// Whether no layout has ended since the stamp was given
bool isCurrentCloneStamp(const uint32_t stamp) {
  // Acquire, so that `last` is not read as less than `expired`
  const uint32_t expired = expiredCloneStamp.load(std::memory_order_acquire);
  const uint32_t last = lastCloneStamp.load(std::memory_order_relaxed);
  return stamp != 0 && stamp - expired - 1 < last - expired;
}
} // namespace

Node::Node() : Node{&Config::getDefault()} {}

Node::Node(const yoga::Config* config) : config_{config} {
  yoga::assertFatal(
      config != nullptr, "Attempting to construct Node with null config");

  if (config->useWebDefaults()) {
    useWebDefaults();
  }
}

Node::Node(Node&& node) noexcept
    : hasNewLayout_(node.hasNewLayout_),
      isReferenceBaseline_(node.isReferenceBaseline_),
      isDirty_(node.isDirty_),
      alwaysFormsContainingBlock_(node.alwaysFormsContainingBlock_),
      nodeType_(node.nodeType_),
      mayListChildTwice_(node.mayListChildTwice_),
      sharedMark_(std::move(node.sharedMark_)),
      cloneStamp_(node.cloneStamp_),
      context_(node.context_),
      measureFunc_(node.measureFunc_),
      rareData_(std::move(node.rareData_)),
      style_(std::move(node.style_)),
      layout_(node.layout_),
      lineIndex_(node.lineIndex_),
      contentsChildrenCount_(node.contentsChildrenCount_),
      owner_(node.owner_),
      children_(std::move(node.children_)),
      config_(node.config_) {
  for (auto c : children_) {
    c->setOwner(this);
  }
  // Also the children it shared, whose changes of display it was not told
  setChildren(children_);
}

YGSize Node::measure(
    float availableWidth,
    MeasureMode widthMode,
    float availableHeight,
    MeasureMode heightMode) {
  const auto size = measureFunc_(
      this,
      availableWidth,
      unscopedEnum(widthMode),
      availableHeight,
      unscopedEnum(heightMode));

  if (yoga::isUndefined(size.height) || size.height < 0 ||
      yoga::isUndefined(size.width) || size.width < 0) {
    yoga::log(
        this,
        LogLevel::Warn,
        "Measure function returned an invalid dimension to Yoga: [width=%f, height=%f]",
        size.width,
        size.height);
    return {
        .width = maxOrDefined(0.0f, size.width),
        .height = maxOrDefined(0.0f, size.height)};
  }

  return size;
}

YGSize Node::measureMinContent(
    float availableWidth,
    MeasureMode widthMode,
    float availableHeight,
    MeasureMode heightMode) {
  const auto minContentMeasureFunc =
      rareData_.get(&NodeRareData::minContentMeasureFunc);
  auto size = minContentMeasureFunc(
      this,
      availableWidth,
      unscopedEnum(widthMode),
      availableHeight,
      unscopedEnum(heightMode));

  if (yoga::isUndefined(size.height) || size.height < 0 ||
      yoga::isUndefined(size.width) || size.width < 0) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    yoga::log(
        this,
        LogLevel::Warn,
        "Min-content measure function returned an invalid dimension to Yoga: [width=%f, height=%f]",
        size.width,
        size.height);
    size = {
        .width = maxOrDefined(0.0f, size.width),
        .height = maxOrDefined(0.0f, size.height)};
  }

  return size;
}

float Node::baseline(float width, float height) const {
  const auto baselineFunc = rareData_.get(&NodeRareData::baselineFunc);
  return baselineFunc(this, width, height);
}

float Node::dimensionWithMargin(
    const FlexDirection axis,
    const float widthSize) {
  return getLayout().measuredDimension(dimension(axis)) +
      style_.computeMarginForAxis(axis, widthSize);
}

bool Node::isLayoutDimensionDefined(const FlexDirection axis) {
  const float value = getLayout().measuredDimension(dimension(axis));
  return yoga::isDefined(value) && value >= 0.0f;
}

// Setters

// Out of line, so that a shared library moves its own rounding count
void Node::setNodeType(NodeType nodeType) {
  // Pixel rounding depends on the type
  if (nodeType != nodeType_ && layout_.generationCount != 0) {
    invalidateRounding();
  }
  nodeType_ = nodeType;
}

void Node::setMeasureFunc(YGMeasureFunc measureFunc) {
  if (measureFunc == nullptr) {
    // TODO: t18095186 Move nodeType to opt-in function and mark appropriate
    // places in Litho
    setNodeType(NodeType::Default);
  } else {
    yoga::assertFatalWithNode(
        this,
        children_.empty(),
        "Cannot set measure function: Nodes with measure functions cannot have "
        "children.");
    // TODO: t18095186 Move nodeType to opt-in function and mark appropriate
    // places in Litho
    setNodeType(NodeType::Text);
  }

  measureFunc_ = measureFunc;
  // This function replaces a 3D one, which YGNodeSetMeasureFunc3D records after
  if (NodeDepth* const depth = getDepth()) {
    depth->leaf = {};
  }
}

// A node is told of a change of display only by its own children, so the count
// may have missed a shared one that is now display: contents. Only an own child
// is taken from it, and it never runs below the own ones
void Node::uncountLeavingChild(const Node* child) {
  if (child->style().display() == Display::Contents &&
      child->getOwner() == this) {
    contentsChildrenCount_--;
  }
}

void Node::noteJoiningChild(const Node* child) {
  // A child in the list already has this owner or another one, or is shared and
  // lost it. One with no owner that no tree shares cannot be in the list
  if (child->hasOwner() || child->isMarkedShared()) {
    mayListChildTwice_ = true;
  }
  hasNoAbsoluteBelow_ = false;
}

void Node::replaceChild(Node* child, size_t index) {
  if (child != children_[index]) {
    noteJoiningChild(child);
  }
  uncountLeavingChild(children_[index]);
  if (child->style().display() == Display::Contents) {
    contentsChildrenCount_++;
  }

  children_[index] = child;
}

void Node::replaceChild(Node* oldChild, Node* newChild) {
  if (newChild != oldChild) {
    noteJoiningChild(newChild);
  }
  uncountLeavingChild(oldChild);
  if (newChild->style().display() == Display::Contents) {
    contentsChildrenCount_++;
  }

  std::replace(children_.begin(), children_.end(), oldChild, newChild);
}

void Node::insertChild(Node* child, size_t index) {
  noteJoiningChild(child);
  if (child->style().display() == Display::Contents) {
    contentsChildrenCount_++;
  }

  children_.insert(children_.begin() + static_cast<ptrdiff_t>(index), child);
}

void Node::setConfig(yoga::Config* config) {
  yoga::assertFatal(
      config != nullptr, "Attempting to set a null config on a Node");
  yoga::assertFatalWithConfig(
      config,
      config->useWebDefaults() == config_->useWebDefaults(),
      "UseWebDefaults may not be changed after constructing a Node");

  if (yoga::configUpdateInvalidatesLayout(*config_, *config)) {
    markDirtyAndPropagate();
    layout_.configVersion = 0;
    if (layout_.generationCount != 0) {
      invalidateRounding();
    }
  } else if (layout_.configVersion != 0) {
    // The configs are functionally the same, so the layout cache stays, unless
    // the old one changed after it was computed
    if (isConfigChangeAfter(config_->changedAt(), layout_.configVersion)) {
      layout_.configVersion = 0;
    } else {
      // A later change of the new config has to reach the cache
      config->markReadByLayout();
    }
  }

  config_ = config;
}

void Node::setDirty(bool isDirty) {
  if (static_cast<int>(isDirty) == isDirty_) {
    return;
  }
  isDirty_ = isDirty;
  if (isDirty) {
    hasNoAbsoluteBelow_ = false;
    cloneStamp_.store(0);
    if (const auto dirtiedFunc = getDirtiedFunc()) {
      dirtiedFunc(this);
    }
  }
}

void Node::stampForClone() const {
  const uint32_t stamp = cloneStamp_.load();
  if (isDirty_ || isCurrentCloneStamp(stamp)) {
    return;
  }
  // One number in 2^32 is 0, which says no copy and only loses a cache
  cloneStamp_.replace(
      stamp, lastCloneStamp.fetch_add(1, std::memory_order_relaxed) + 1);
}

void Node::expireCloneStamps() {
  const uint32_t last = lastCloneStamp.load(std::memory_order_relaxed);
  uint32_t expired = expiredCloneStamp.load(std::memory_order_relaxed);
  // Another thread may have expired later ones
  while (static_cast<int32_t>(last - expired) > 0 &&
         !expiredCloneStamp.compare_exchange_weak(
             expired,
             last,
             std::memory_order_release,
             std::memory_order_relaxed)) {
  }
}

void Node::setChildren(const std::vector<Node*>& children) {
  // A node's own list comes back to have its display: contents children counted
  // again. Another list is taken as it is, repeats and all
  if (&children != &children_) {
    mayListChildTwice_ = !children.empty();
  }
  hasNoAbsoluteBelow_ = false;
  children_ = children;
  countContentsChildren();
}

bool Node::takeChildren(std::vector<Node*>&& children) {
  children_ = std::move(children);
  // YGNodeSetChildren has left each child once
  mayListChildTwice_ = false;
  size_t contents = 0;
  bool hasDepth = false;
  for (Node* const child : children_) {
    child->storeOwner(this);
    contents += child->style().display() == Display::Contents ? 1 : 0;
    hasDepth = hasDepth || child->getDepth() != nullptr;
  }
  contentsChildrenCount_ = contents;
  return hasDepth;
}

void Node::countContentsChildren() {
  contentsChildrenCount_ = 0;
  for (const auto& child : children_) {
    if (child->style().display() == Display::Contents) {
      contentsChildrenCount_++;
    }
  }
}

bool Node::removeChild(Node* child) {
  // A host that empties a list takes the last child each time. While no child
  // is listed twice, the last one is the only one equal to it
  if (!mayListChildTwice_ && !children_.empty() && children_.back() == child) {
    uncountLeavingChild(child);
    children_.pop_back();
    return true;
  }
  auto p = std::find(children_.begin(), children_.end(), child);
  if (p != children_.end()) {
    uncountLeavingChild(child);
    children_.erase(p);
    return true;
  }
  return false;
}

void Node::removeChild(size_t index) {
  uncountLeavingChild(children_[index]);
  children_.erase(children_.begin() + static_cast<ptrdiff_t>(index));
}

std::vector<Node*> Node::releaseChildren() {
  contentsChildrenCount_ = 0;
  mayListChildTwice_ = false;
  return std::exchange(children_, {});
}

void Node::setLayoutDirection(Direction direction) {
  layout_.setDirection(direction);
}

void Node::setLayoutMargin(float margin, PhysicalEdge edge) {
  layout_.setMargin(edge, margin);
}

void Node::setLayoutBorder(float border, PhysicalEdge edge) {
  layout_.setBorder(edge, border);
}

void Node::setLayoutPadding(float padding, PhysicalEdge edge) {
  layout_.setPadding(edge, padding);
}

void Node::setLayoutLastOwnerDirection(Direction direction) {
  layout_.lastOwnerDirection = direction;
}

void Node::setLayoutMeasuredDimension(
    float measuredDimension,
    Dimension dimension) {
  layout_.setMeasuredDimension(dimension, measuredDimension);
}

void Node::setLayout(const LayoutResults& layout) {
  layout_ = layout;
  depthSource_.store(DepthSource::None);
}

void Node::setLayoutHadOverflow(bool hadOverflow) {
  layout_.setHadOverflow(hadOverflow);
}

NodeDepth& Node::ensureDepth() {
  NodeDepth& depth = rareData_.ensureDepth();
  for (Node* node = getOwner(); node != nullptr && node->getDepth() == nullptr;
       node = node->getOwner()) {
    node->rareData_.ensureDepth();
  }
  return depth;
}

const DepthStyle& Node::getDepthStyle() const {
  static const DepthStyle kDefault;
  const NodeDepth* depth = getDepth();
  return depth == nullptr ? kDefault : depth->style;
}

void Node::setDepthStyle(const DepthStyle& style) {
  if (getDepthStyle() != style) {
    ensureDepth().style = style;
  }
}

void Node::setLayoutDimension(float lengthValue, Dimension dimension) {
  layout_.setDimension(dimension, lengthValue);
}

// If both left and right are defined, then use left. Otherwise return +left or
// -right depending on which is defined. Ignore statically positioned nodes as
// insets do not apply to them.
float Node::relativePosition(
    FlexDirection axis,
    Direction direction,
    float axisSize) const {
  if (style_.positionType() == PositionType::Static) {
    return 0;
  }
  if (style_.isInlineStartPositionDefined(axis, direction) &&
      !style_.isInlineStartPositionAuto(axis, direction)) {
    return style_.computeInlineStartPosition(axis, direction, axisSize);
  }

  return -1 * style_.computeInlineEndPosition(axis, direction, axisSize);
}

void Node::setPosition(
    const Direction direction,
    const float ownerWidth,
    const float ownerHeight) {
  /* Root nodes should always be laid out as LTR, so we don't return negative
   * values. */
  const Direction directionRespectingRoot =
      hasOwner() ? direction : Direction::LTR;
  const FlexDirection mainAxis =
      yoga::resolveDirection(style_.flexDirection(), directionRespectingRoot);
  const FlexDirection crossAxis =
      yoga::resolveCrossDirection(mainAxis, directionRespectingRoot);

  // In the case of position static these are just 0. See:
  // https://www.w3.org/TR/css-position-3/#valdef-position-static
  const float relativePositionMain = relativePosition(
      mainAxis,
      directionRespectingRoot,
      isRow(mainAxis) ? ownerWidth : ownerHeight);
  const float relativePositionCross = relativePosition(
      crossAxis,
      directionRespectingRoot,
      isRow(mainAxis) ? ownerHeight : ownerWidth);

  const auto mainAxisLeadingEdge = inlineStartEdge(mainAxis, direction);
  const auto mainAxisTrailingEdge = inlineEndEdge(mainAxis, direction);
  const auto crossAxisLeadingEdge = inlineStartEdge(crossAxis, direction);
  const auto crossAxisTrailingEdge = inlineEndEdge(crossAxis, direction);

  setLayoutPosition(
      (style_.computeInlineStartMargin(mainAxis, direction, ownerWidth) +
       relativePositionMain),
      mainAxisLeadingEdge);
  setLayoutPosition(
      (style_.computeInlineEndMargin(mainAxis, direction, ownerWidth) +
       relativePositionMain),
      mainAxisTrailingEdge);
  setLayoutPosition(
      (style_.computeInlineStartMargin(crossAxis, direction, ownerWidth) +
       relativePositionCross),
      crossAxisLeadingEdge);
  setLayoutPosition(
      (style_.computeInlineEndMargin(crossAxis, direction, ownerWidth) +
       relativePositionCross),
      crossAxisTrailingEdge);
}

Style::SizeLength Node::processFlexBasis() const {
  Style::SizeLength flexBasis = style_.flexBasis();
  if (!flexBasis.isAuto() && !flexBasis.isUndefined()) {
    return flexBasis;
  }
  if (style_.flex().isDefined() && style_.flex().unwrap() > 0.0f) {
    const bool isWeb = config_->useWebDefaults();
    if (isWeb &&
        config_->hasErrata(Errata::FlexShorthandAutoBasisUnderWebDefaults)) {
      return StyleSizeLength::ofAuto();
    }
    // `flex: <number>` is CSS's `<number> 1 0%`. Under web defaults that holds
    // with `WebFlexBasis` too, which is closer to browsers there.
    return (config_->useWebFlexBasis() && !isWeb) ||
            config_->hasErrata(Errata::FlexBasisKeptBetweenPasses)
        ? StyleSizeLength::points(0)
        : StyleSizeLength::percent(0);
  }
  return StyleSizeLength::ofAuto();
}

FloatOptional Node::resolveFlexBasis(
    Direction direction,
    FlexDirection flexDirection,
    float referenceLength,
    float ownerWidth) const {
  return resolveProcessedFlexBasis(
      processFlexBasis(),
      direction,
      flexDirection,
      referenceLength,
      ownerWidth);
}

FloatOptional Node::resolveProcessedFlexBasis(
    Style::SizeLength flexBasis,
    Direction direction,
    FlexDirection flexDirection,
    float referenceLength,
    float ownerWidth) const {
  FloatOptional value = flexBasis.resolve(referenceLength);
  if (style_.boxSizing() == BoxSizing::BorderBox || value.isUndefined()) {
    return value;
  }

  Dimension dim = dimension(flexDirection);
  FloatOptional dimensionPaddingAndBorder = FloatOptional{
      style_.computePaddingAndBorderForDimension(direction, dim, ownerWidth)};

  return value +
      (dimensionPaddingAndBorder.isDefined() ? dimensionPaddingAndBorder
                                             : FloatOptional{0.0});
}

bool Node::processedDimensionsMatchStyle() const {
  return style_.processedDimensionsMatchStyle();
}

Direction Node::resolveDirection(const Direction ownerDirection) const {
  if (style_.direction() == Direction::Inherit) {
    return ownerDirection != Direction::Inherit ? ownerDirection
                                                : Direction::LTR;
  } else {
    return style_.direction();
  }
}

void Node::clearChildren() {
  children_.clear();
  children_.shrink_to_fit();
  mayListChildTwice_ = false;
}

// Other Methods

void Node::cloneChildrenIfNeeded() {
  for (size_t i = 0; i < children_.size(); i++) {
    cloneChildIfNeeded(i);
  }
}

void Node::cloneChildIfNeeded(size_t index) {
  Node*& child = children_[index];
  if (child->isOwnedBy(this)) {
    return;
  }
  child = resolveRef(config_->cloneNode(child, this, index));
  child->setOwner(this);

  if (child->style().display() == Display::Contents) [[unlikely]] {
    // It may have become display: contents while shared. Counting it twice only
    // keeps walks asking each child
    contentsChildrenCount_++;
    // The contents node's children are treated as children of the
    // contents node's parent for layout purposes, so they need
    // to be cloned as well.
    child->cloneChildrenIfNeeded();
  } else if (child->hasContentsChildren()) [[unlikely]] {
    child->cloneContentsChildrenIfNeeded();
  }
}

void Node::cloneContentsChildrenIfNeeded() {
  size_t i = 0;
  for (Node*& child : children_) {
    if (child->style().display() == Display::Contents &&
        !child->isOwnedBy(this)) {
      child = resolveRef(config_->cloneNode(child, this, i));
      child->setOwner(this);
      contentsChildrenCount_++;
      child->cloneChildrenIfNeeded();
    }
    i += 1;
  }
}

bool Node::laysOutAs(const Node& other) const {
  if (isDirty_) {
    return false;
  }
  if (this == &other) {
    return true;
  }
  // Every other change dirties the node or one above it, which takes its number
  // away. A layout may leave other results without dirtying: other constraints,
  // or the pixel rounding of a subtree that only moved. So none may have run
  const uint32_t stamp = cloneStamp_.load();
  return isCurrentCloneStamp(stamp) && stamp == other.cloneStamp_.load() &&
      nodeType_ == other.nodeType_ &&
      alwaysFormsContainingBlock_ == other.alwaysFormsContainingBlock_ &&
      context_ == other.context_ && measureFunc_ == other.measureFunc_ &&
      rareData_.get(&NodeRareData::baselineFunc) ==
      other.rareData_.get(&NodeRareData::baselineFunc) &&
      rareData_.get(&NodeRareData::minContentMeasureFunc) ==
      other.rareData_.get(&NodeRareData::minContentMeasureFunc);
}

void Node::markDirtyAndPropagate() {
  // The content may have changed, also that of a node already dirty. Written
  // only where there is something to drop: another tree may hold the node
  if (NodeDepth* const depth = getDepth();
      depth != nullptr && depth->leaf.isMeasured) {
    depth->leaf.isMeasured = false;
  }
  if (!isDirty_) {
    setDirty(true);
    setLayoutComputedFlexBasis(FloatOptional());
    if (Node* owner = getOwner()) {
      owner->markDirtyAndPropagate();
    }
  }
}

void Node::reset() {
  yoga::assertFatalWithNode(
      this,
      children_.empty(),
      "Cannot reset a node which still has children attached");
  yoga::assertFatalWithNode(
      this,
      getOwner() == nullptr,
      "Cannot reset a node still attached to a owner");

  *this = Node{getConfig()};
}

size_t Node::countLayoutChildren() const {
  size_t count = 0;
  for (auto iter = getLayoutChildren().begin();
       iter != getLayoutChildren().end();
       ++iter) {
    count++;
  }
  return count;
}

} // namespace facebook::yoga
