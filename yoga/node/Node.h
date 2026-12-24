/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <vector>

#include <yoga/Yoga.h>
#include <yoga/node/LayoutableChildren.h>

#include <yoga/config/Config.h>
#include <yoga/enums/Dimension.h>
#include <yoga/enums/Direction.h>
#include <yoga/enums/Edge.h>
#include <yoga/enums/Errata.h>
#include <yoga/enums/MeasureMode.h>
#include <yoga/enums/NodeType.h>
#include <yoga/enums/PhysicalEdge.h>
#include <yoga/node/LayoutResults.h>
#include <yoga/node/NodeAtomic.h>
#include <yoga/node/NodeRareData.h>
#include <yoga/node/SharedMark.h>
#include <yoga/style/Style.h>

// Tag struct used to form the opaque YGNodeRef for the public C API
struct YGNode {};

namespace facebook::yoga {

class YG_EXPORT Node : public ::YGNode {
 public:
  using LayoutableChildren = yoga::LayoutableChildren<Node>;
  Node();
  explicit Node(const Config* config);

  Node(Node&& node) noexcept;

  // Does not expose true value semantics, as children are not cloned eagerly.
  // Should we remove this?
  Node(const Node& node) = default;

  // assignment means potential leaks of existing children, or alternatively
  // freeing unowned memory, double free, or freeing stack memory.
  Node& operator=(const Node&) = delete;

  // Getters
  void* getContext() const {
    return context_;
  }

  // Whether another tree may hold this node or one of its children
  bool isMarkedShared() const {
    return sharedMark_.isSet();
  }

  void markShared() const {
    sharedMark_.set();
  }

  bool alwaysFormsContainingBlock() const {
    return alwaysFormsContainingBlock_;
  }

  bool getHasNewLayout() const {
    return hasNewLayout_;
  }

  NodeType getNodeType() const {
    return nodeType_;
  }

  bool hasMeasureFunc() const noexcept {
    return measureFunc_ != nullptr;
  }

  YGMeasureFunc getMeasureFunc() const noexcept {
    return measureFunc_;
  }

  YGSize measure(
      float availableWidth,
      MeasureMode widthMode,
      float availableHeight,
      MeasureMode heightMode);

  bool hasMinContentMeasureFunc() const noexcept {
    return rareData_.get(&NodeRareData::minContentMeasureFunc) != nullptr;
  }

  YGMinContentMeasureFunc getMinContentMeasureFunc() const noexcept {
    return rareData_.get(&NodeRareData::minContentMeasureFunc);
  }

  YGSize measureMinContent(
      float availableWidth,
      MeasureMode widthMode,
      float availableHeight,
      MeasureMode heightMode);

  FloatOptional getMinContentWidth() const noexcept {
    return rareData_.get(&NodeRareData::minContentWidth);
  }

  FloatOptional getMinContentHeight() const noexcept {
    return rareData_.get(&NodeRareData::minContentHeight);
  }

  bool hasBaselineFunc() const noexcept {
    return rareData_.get(&NodeRareData::baselineFunc) != nullptr;
  }

  float baseline(float width, float height) const;

  float dimensionWithMargin(FlexDirection axis, float widthSize);

  bool isLayoutDimensionDefined(FlexDirection axis);

  /**
   * Whether the node has a "definite length" along the given axis.
   * https://www.w3.org/TR/css-sizing-3/#definite
   */
  inline bool hasDefiniteLength(Dimension dimension, float ownerSize) {
    auto usedValue = getProcessedDimension(dimension).resolve(ownerSize);
    return usedValue.isDefined() && usedValue.unwrap() >= 0.0f;
  }

  bool hasErrata(Errata errata) const {
    return config_->hasErrata(errata);
  }

  // Lets a walk take the children as they are when false. It can be true with
  // no display: contents child left, on a node that copied shared children
  bool hasContentsChildren() const {
    return contentsChildrenCount_ != 0;
  }

  // For a caller whose result, not only its walk, depends on such a child
  bool holdsContentsChild() const {
    return hasContentsChildren() &&
        std::ranges::any_of(children_, [](const Node* child) {
             return child->style().display() == Display::Contents;
           });
  }

  YGDirtiedFunc getDirtiedFunc() const {
    return rareData_.get(&NodeRareData::dirtiedFunc);
  }

  // For Performance reasons passing as reference.
  Style& style() {
    return style_;
  }

  const Style& style() const {
    return style_;
  }

  // For Performance reasons passing as reference.
  LayoutResults& getLayout() {
    return layout_;
  }

  const LayoutResults& getLayout() const {
    return layout_;
  }

  // The position a layout pass reads from a node it may not have placed. The
  // pixel grid pass rounds the public position, so this is the unrounded one,
  // unless the config keeps the pass that rounded it. A position set earlier in
  // the same pass is not rounded yet and can be read directly.
  float layoutPosition(PhysicalEdge physicalEdge) const {
    return hasErrata(Errata::PixelGridRoundingFeedsLayout)
        ? layout_.position(physicalEdge)
        : layout_.unroundedPosition(physicalEdge);
  }

  size_t getLineIndex() const {
    return lineIndex_;
  }

  bool isReferenceBaseline() const {
    return isReferenceBaseline_;
  }

  // returns the Node that owns this Node. An owner is used to identify
  // the YogaTree that a Node belongs to. This method will return the parent
  // of the Node when a Node only belongs to one YogaTree or nullptr when
  // the Node is shared between two or more YogaTrees.
  Node* getOwner() const {
    return owner_.node();
  }

  // Whether `node` is the owner, and whether there is one, without the cost of
  // getOwner. They compare the word as stored: the mark of a taken child (Owner,
  // below) equals no node and is not null, so it answers as the owner does for
  // every node but the owner, on which no call may run meanwhile
  bool isOwnedBy(const Node* node) const {
    return owner_.load() == node;
  }

  bool hasOwner() const {
    return owner_.load() != nullptr;
  }

  const std::vector<Node*>& getChildren() const {
    return children_;
  }

  // While false, each child is in the list once
  bool mayListChildTwice() const {
    return mayListChildTwice_;
  }

  Node* getChild(size_t index) const {
    return children_.at(index);
  }

  size_t getChildCount() const {
    return children_.size();
  }

  LayoutableChildren getLayoutChildren() const {
    return LayoutableChildren(this);
  }

  size_t getLayoutChildCount() const {
    return contentsChildrenCount_ == 0 ? children_.size()
                                       : countLayoutChildren();
  }

  // getLayoutChildCount() of a node with display: contents children, out of
  // line so that the other one is inlined
  size_t countLayoutChildren() const;

  const Config* getConfig() const {
    return config_;
  }

  bool isDirty() const {
    return isDirty_;
  }

  // Whether an owner's cached results hold with this node in place of `other`:
  // both are clean copies of one state, and no layout has run since
  bool laysOutAs(const Node& other) const;

  // Numbers a clean node, so that a copy made now can be told for one. Const as
  // YGNodeClone is, which may run on several threads for one source
  void stampForClone() const;

  // Called when a layout ends, on any tree. Shared children are cloned, and
  // numbered, while it runs
  static void expireCloneStamps();

  // 0, or the number of this node and of its clean copies
  uint32_t cloneStamp() const {
    return cloneStamp_.load();
  }

  Style::SizeLength getProcessedDimension(Dimension dimension) const {
    return style_.processedDimension(dimension);
  }

  // Replaces a processed dimension, as layout does with a `max-content` size
  // it has resolved for the rest of its owner's layout pass, which resets it.
  void setProcessedDimension(Dimension dimension, Style::SizeLength value) {
    style_.overrideProcessedDimension(dimension, value);
  }

  void resetProcessedDimensions() {
    style_.resetProcessedDimensions();
  }

  FloatOptional getResolvedDimension(
      Direction direction,
      Dimension dimension,
      float referenceLength,
      float ownerWidth) const {
    FloatOptional value =
        getProcessedDimension(dimension).resolve(referenceLength);
    if (style_.boxSizing() == BoxSizing::BorderBox) {
      return value;
    }

    FloatOptional dimensionPaddingAndBorder =
        FloatOptional{style_.computePaddingAndBorderForDimension(
            direction, dimension, ownerWidth)};

    return value +
        (dimensionPaddingAndBorder.isDefined() ? dimensionPaddingAndBorder
                                               : FloatOptional{0.0});
  }

  // Setters

  void setContext(void* context) {
    context_ = context;
  }

  // Leaves the node clean, so the owners are told here: a box below may now be
  // theirs to lay out, and they no longer lay out as their copies
  void setAlwaysFormsContainingBlock(bool alwaysFormsContainingBlock) {
    if (alwaysFormsContainingBlock == alwaysFormsContainingBlock_) {
      return;
    }
    alwaysFormsContainingBlock_ = alwaysFormsContainingBlock;
    for (Node* owner = getOwner(); owner != nullptr;
         owner = owner->getOwner()) {
      owner->hasNoAbsoluteBelow_ = false;
      owner->cloneStamp_.store(0);
    }
  }

  // Whether a search found, below this static node, no absolute box that a node
  // above lays out, and nothing there changed since
  bool hasNoAbsoluteBelow() const {
    return hasNoAbsoluteBelow_;
  }

  void setHasNoAbsoluteBelow() {
    hasNoAbsoluteBelow_ = true;
  }

  void setHasNewLayout(bool hasNewLayout) {
    hasNewLayout_ = hasNewLayout;
  }

  void setNodeType(NodeType nodeType);

  void setMeasureFunc(YGMeasureFunc measureFunc);

  void setMinContentMeasureFunc(YGMinContentMeasureFunc minContentMeasureFunc) {
    rareData_.set(&NodeRareData::minContentMeasureFunc, minContentMeasureFunc);
  }

  void setMinContentWidth(FloatOptional minContentWidth) {
    rareData_.set(&NodeRareData::minContentWidth, minContentWidth);
  }

  void setMinContentHeight(FloatOptional minContentHeight) {
    rareData_.set(&NodeRareData::minContentHeight, minContentHeight);
  }

  void setBaselineFunc(YGBaselineFunc baseLineFunc) {
    rareData_.set(&NodeRareData::baselineFunc, baseLineFunc);
  }

  void setDirtiedFunc(YGDirtiedFunc dirtiedFunc) {
    rareData_.set(&NodeRareData::dirtiedFunc, dirtiedFunc);
  }

  void setStyle(const Style& style) {
    const bool wasContents = style_.display() == Display::Contents;
    style_ = style;
    // The owner counts its display: contents children again
    if (Node* owner = getOwner(); owner != nullptr &&
        wasContents != (style_.display() == Display::Contents)) {
      owner->setChildren(owner->getChildren());
    }
  }

  DepthSource depthSource() const {
    return depthSource_.load();
  }

  void setDepthSource(DepthSource depthSource) {
    depthSource_.store(depthSource);
  }

  void setLayout(const LayoutResults& layout);

  void setLineIndex(size_t lineIndex) {
    lineIndex_ = lineIndex;
  }

  void setIsReferenceBaseline(bool isReferenceBaseline) {
    isReferenceBaseline_ = isReferenceBaseline;
  }

  void setOwner(Node* owner) {
    owner_.store(owner);
    if (owner != nullptr && getDepth() != nullptr) {
      owner->ensureDepth();
    }
  }

  // setOwner without the depth records above it, so it never allocates. The
  // caller sees to them
  void storeOwner(Node* owner) noexcept {
    owner_.store(owner);
  }

  // Absent unless this node or one below it has had a depth style set.
  NodeDepth* getDepth() const {
    return rareData_.depth();
  }

  // The record of this node, allocating it and that of each ancestor.
  NodeDepth& ensureDepth();

  const DepthStyle& getDepthStyle() const;
  void setDepthStyle(const DepthStyle& style);

  // TODO: rvalue override for setChildren

  void setConfig(Config* config);

  void setDirty(bool isDirty);
  void setChildren(const std::vector<Node*>& children);
  // setChildren without the copy. It also leaves every child owned by this node
  // with no mark (Owner, below) and returns whether one of them has a depth
  // record
  bool takeChildren(std::vector<Node*>&& children);
  void setLayoutLastOwnerDirection(Direction direction);
  void setLayoutComputedFlexBasis(FloatOptional computedFlexBasis) {
    layout_.computedFlexBasis = computedFlexBasis;
  }

  void setLayoutComputedFlexBasisGeneration(
      uint32_t computedFlexBasisGeneration) {
    layout_.computedFlexBasisGeneration = computedFlexBasisGeneration;
  }

  void setLayoutMeasuredDimension(float measuredDimension, Dimension dimension);
  void setLayoutHadOverflow(bool hadOverflow);
  void setLayoutDimension(float lengthValue, Dimension dimension);
  void setLayoutDirection(Direction direction);
  void setLayoutMargin(float margin, PhysicalEdge edge);
  void setLayoutBorder(float border, PhysicalEdge edge);
  void setLayoutPadding(float padding, PhysicalEdge edge);
  void setLayoutPosition(float position, PhysicalEdge edge) {
    layout_.setPosition(edge, position);
  }
  void setPosition(Direction direction, float ownerWidth, float ownerHeight);

  // Other methods
  Style::SizeLength processFlexBasis() const;
  FloatOptional resolveFlexBasis(
      Direction direction,
      FlexDirection flexDirection,
      float referenceLength,
      float ownerWidth) const;
  FloatOptional resolveProcessedFlexBasis(
      Style::SizeLength flexBasis,
      Direction direction,
      FlexDirection flexDirection,
      float referenceLength,
      float ownerWidth) const;
  float resolveFlexGrow() const {
    // Root nodes flexGrow should always be 0
    if (!hasOwner()) {
      return 0.0;
    }
    const FloatOptional flexGrow = style_.flexGrow();
    if (flexGrow.isDefined()) {
      return flexGrow.unwrap();
    }
    const FloatOptional flex = style_.flex();
    if (flex.isDefined() && flex.unwrap() > 0.0f) {
      return flex.unwrap();
    }
    return Style::DefaultFlexGrow;
  }

  float resolveFlexShrink() const {
    if (!hasOwner()) {
      return 0.0;
    }
    const FloatOptional flexShrink = style_.flexShrink();
    if (flexShrink.isDefined()) {
      return flexShrink.unwrap();
    }
    if (config_->useWebDefaults()) {
      return Style::WebDefaultFlexShrink;
    }
    const FloatOptional flex = style_.flex();
    if (flex.isDefined() && flex.unwrap() < 0.0f) {
      return -flex.unwrap();
    }
    return Style::DefaultFlexShrink;
  }

  bool isNodeFlexible() {
    return (
        (style_.positionType() != PositionType::Absolute) &&
        (resolveFlexGrow() != 0 || resolveFlexShrink() != 0));
  }

  bool processedDimensionsMatchStyle() const;
  Direction resolveDirection(Direction ownerDirection) const;
  void clearChildren();
  /// Replaces the occurrences of oldChild with newChild
  void replaceChild(Node* oldChild, Node* newChild);
  void replaceChild(Node* child, size_t index);
  void insertChild(Node* child, size_t index);
  /// Removes the first occurrence of child
  bool removeChild(Node* child);
  void removeChild(size_t index);
  // Empties the list and returns it, the owners of the children as they were
  std::vector<Node*> releaseChildren();

  void cloneChildrenIfNeeded();
  void cloneChildIfNeeded(size_t index);
  void cloneContentsChildrenIfNeeded();
  void markDirtyAndPropagate();
  void reset();

  float relativePosition(
      FlexDirection axis,
      Direction direction,
      float axisSize) const;

 private:
  // YGNodeSetChildren sets the low bit of the owner of each child it has taken,
  // for the length of the call, while other threads may hold the child. Neither a
  // reader of the owner nor a copy of the node takes that bit
  struct Owner : NodeAtomic<Node*> {
    Owner() = default;
    Owner(const Owner& other) noexcept : NodeAtomic(other.node()) {}
    Owner& operator=(const Owner& other) noexcept {
      store(other.node());
      return *this;
    }

    Node* node() const noexcept {
      return reinterpret_cast<Node*>(
          reinterpret_cast<uintptr_t>(load()) & ~uintptr_t{1});
    }
  };

  void countContentsChildren();
  void uncountLeavingChild(const Node* child);
  // Called for a child that joins the list, before it is given this owner
  void noteJoiningChild(const Node* child);

  // Used to allow resetting the node
  Node& operator=(Node&&) noexcept = default;

  void useWebDefaults() {
    style_.setFlexDirection(FlexDirection::Row);
    style_.setAlignContent(Align::Stretch);
  }

  bool hasNewLayout_ : 1 = true;
  bool isReferenceBaseline_ : 1 = false;
  bool isDirty_ : 1 = true;
  bool alwaysFormsContainingBlock_ : 1 = false;
  NodeType nodeType_ : bitCount<NodeType>() = NodeType::Default;
  bool mayListChildTwice_ : 1 = false;
  bool hasNoAbsoluteBelow_ : 1 = false;
  SharedMark sharedMark_;
  // Beside the layout results, so that their copy stays a plain memory copy: a
  // taken child has it reset while another thread copies it
  NodeAtomic<DepthSource> depthSource_;
  // Given by YGNodeClone and taken away by dirtying, so that equal ones other
  // than 0 mean clean copies. A thread that reads a number given on another one
  // also has to see the count it came from, or it takes the number for an old
  // one and gives the node a second
  mutable NodeAtomic<
      uint32_t,
      std::memory_order_acquire,
      std::memory_order_release>
      cloneStamp_;
  void* context_ = nullptr;
  YGMeasureFunc measureFunc_ = nullptr;
  NodeRareDataStorage rareData_;
  Style style_;
  LayoutResults layout_;
  size_t lineIndex_ = 0;
  size_t contentsChildrenCount_ = 0;
  Owner owner_;
  std::vector<Node*> children_;
  const Config* config_;
};

inline Node* resolveRef(const YGNodeRef ref) {
  return static_cast<Node*>(ref);
}

inline const Node* resolveRef(const YGNodeConstRef ref) {
  return static_cast<const Node*>(ref);
}

} // namespace facebook::yoga
