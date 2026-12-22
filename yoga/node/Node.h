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

  YGSize measure(
      float availableWidth,
      MeasureMode widthMode,
      float availableHeight,
      MeasureMode heightMode);

  bool hasMinContentMeasureFunc() const noexcept {
    return rareData_.get(&NodeRareData::minContentMeasureFunc) != nullptr;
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
    return contentsChildrenCount_.value != 0;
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
    return owner_.load();
  }

  const std::vector<Node*>& getChildren() const {
    return children_;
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
    if (!hasContentsChildren()) {
      return children_.size();
    } else {
      size_t count = 0;
      for (auto iter = getLayoutChildren().begin();
           iter != getLayoutChildren().end();
           iter++) {
        count++;
      }
      return count;
    }
  }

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

  void setAlwaysFormsContainingBlock(bool alwaysFormsContainingBlock) {
    alwaysFormsContainingBlock_ = alwaysFormsContainingBlock;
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

  void setLayout(const LayoutResults& layout) {
    layout_ = layout;
  }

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
    if (getOwner() == nullptr) {
      return 0.0;
    }
    if (style_.flexGrow().isDefined()) {
      return style_.flexGrow().unwrap();
    }
    if (style_.flex().isDefined() && style_.flex().unwrap() > 0.0f) {
      return style_.flex().unwrap();
    }
    return Style::DefaultFlexGrow;
  }

  float resolveFlexShrink() const {
    if (getOwner() == nullptr) {
      return 0.0;
    }
    if (style_.flexShrink().isDefined()) {
      return style_.flexShrink().unwrap();
    }
    if (!config_->useWebDefaults() && style_.flex().isDefined() &&
        style_.flex().unwrap() < 0.0f) {
      return -style_.flex().unwrap();
    }
    return config_->useWebDefaults() ? Style::WebDefaultFlexShrink
                                     : Style::DefaultFlexShrink;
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
  void uncountLeavingChild(const Node* child);

  /**
   * A value with atomic loads and stores, relaxed unless said otherwise. A node
   * shared between trees can have its owner read by a layout pass on one thread
   * while a clone of its previous owner, on another thread, writes it, and can
   * be numbered by two clones at once. Copies read the value once, so Node keeps
   * its defaulted copy operations.
   */
  template <
      typename T,
      std::memory_order LoadOrder = std::memory_order_relaxed,
      std::memory_order StoreOrder = std::memory_order_relaxed>
  class NodeAtomic {
   public:
    NodeAtomic() = default;
    NodeAtomic(const NodeAtomic& other) noexcept : value_(other.load()) {}
    NodeAtomic& operator=(const NodeAtomic& other) noexcept {
      store(other.load());
      return *this;
    }

    T load() const noexcept {
      return value_.load(LoadOrder);
    }

    void store(T value) noexcept {
      value_.store(value, StoreOrder);
    }

    // Leaves a value other than `expected` as it is
    void replace(T expected, T value) noexcept {
      value_.compare_exchange_strong(
          expected, value, StoreOrder, std::memory_order_relaxed);
    }

   private:
    std::atomic<T> value_{};
  };

  /**
   * The number of display: contents children. A layout that copies a child can
   * count it while another thread copies the node, so the copy's read and that
   * write are atomic. Every other access stays a plain one, which the compiler
   * folds. std::atomic_ref is not in every libc++ that Yoga builds with
   */
  struct ContentsCount {
    ContentsCount() = default;
    ContentsCount(const ContentsCount& other) noexcept
        : value(load(other.value)) {}
    ContentsCount& operator=(const ContentsCount&) noexcept = default;

    // For a layout that copied a display: contents child
    void addCopied() noexcept {
      store(value, value + 1);
    }

    static size_t load(const size_t& from) noexcept {
#if defined(__GNUC__) || defined(__clang__)
      return __atomic_load_n(&from, __ATOMIC_RELAXED);
#else
      return std::atomic_ref<size_t>(const_cast<size_t&>(from))
          .load(std::memory_order_relaxed);
#endif
    }

    static void store(size_t& to, size_t count) noexcept {
#if defined(__GNUC__) || defined(__clang__)
      __atomic_store_n(&to, count, __ATOMIC_RELAXED);
#else
      std::atomic_ref<size_t>(to).store(count, std::memory_order_relaxed);
#endif
    }

    size_t value{0};
  };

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
  SharedMark sharedMark_;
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
  ContentsCount contentsChildrenCount_;
  NodeAtomic<Node*> owner_;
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
