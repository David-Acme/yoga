/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <array>

#include <yoga/YGMacros.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/enums/Dimension.h>
#include <yoga/enums/Direction.h>
#include <yoga/enums/Edge.h>
#include <yoga/enums/PhysicalEdge.h>
#include <yoga/node/CachedMeasurement.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

// The bound that a flex distribution froze an item at (css-flexbox-1 §9.7,
// "Freeze over-flexed items")
enum class FlexFreeze : uint8_t { None, AtMinimum, AtMaximum };

// Where the depth and z of a node come from, as its last 3D layout set it. A 2D
// layout that zeroes a node, and a removal, reset it with the other results.
enum class DepthSource : uint8_t {
  // Both are 0
  None,
  // Its own depth record
  Record,
  // Its parent's depth record, for a node without one: in flow, or absolute
  ParentInFlow,
  ParentAbsolute,
  // Both are 0, and children take the record of the parent: display: contents
  PassThrough
};

struct LayoutResults {
  // This value was chosen based on empirical data:
  // 98% of analyzed layouts require less than 8 entries.
  static constexpr int32_t MaxCachedMeasurements = 8;

  uint32_t computedFlexBasisGeneration = 0;
  FloatOptional computedFlexBasis = {};

  // Per-flex-item floor along the main axis derived from CSS Flexbox §4.5
  // automatic minimum sizing, applied when the parent's config does NOT carry
  // the `MinSizeUndefinedInsteadOfAuto` errata and the item has no explicit
  // main-axis `min-{width,height}`. Computed on first use by the shrink/grow
  // bound machinery and valid while `computedAutoMinMainSizeResolved()` is
  // set; `resolveFlexibleLength` resets both for each flex line. `Undefined`
  // means "no auto-min applies."
  FloatOptional computedAutoMinMainSize = {};

  // Memoized min-content sizes for §4.5, indexed by dimension, with the layout
  // generation each was computed in (0 for none). Like `cachedMeasurements`,
  // they hold until the node, its config or its direction changes. A leaf
  // stores its measured min-content without padding and border, which doesn't
  // depend on the owner. A container stores its full min-content, which
  // depends on `minContentOwnerWidth` when its own percentage padding, or a
  // percentage padding or margin below it, resolves against it
  // (`minContentResolvesAgainstOwnerWidth`).
  std::array<uint32_t, 2> minContentGeneration = {};
  std::array<float, 2> minContentOwnerWidth = {{YGUndefined, YGUndefined}};
  std::array<float, 2> minContent = {{YGUndefined, YGUndefined}};

  // Instead of recomputing the entire layout every single time, we cache some
  // information to break early when nothing changed
  uint32_t generationCount = 0;
  // The count of config changes the cached layout is current at, or 0 for a
  // stale one. See gConfigEpoch in Config.h
  uint32_t configVersion = 0;

 private:
  // The count of RoundingEpoch.h that pixel rounding left this subtree at
  uint32_t roundingEpoch_ = 0;

 public:
  Direction lastOwnerDirection = Direction::Inherit;

  uint8_t nextCachedMeasurementsIndex = 0;
  std::array<CachedMeasurement, MaxCachedMeasurements> cachedMeasurements = {};

  CachedMeasurement cachedLayout{};

  Direction direction() const {
    return direction_;
  }

  void setDirection(Direction direction) {
    direction_ = direction;
  }

  bool hadOverflow() const {
    return hadOverflow_;
  }

  void setHadOverflow(bool hadOverflow) {
    hadOverflow_ = hadOverflow;
  }

  // The CachedMeasurement::reuse that the next entry stores, less
  // kDefiniteForPercentages, which the store adds
  uint8_t reuse() const {
    return reuse_;
  }

  // Forgets what the last visit found, and starts with what this one knows
  // before it lays anything out
  void beginVisit(uint8_t found) {
    reuse_ = static_cast<uint8_t>((reuse_ & kKeptBetweenVisits) | found);
  }

  void addVisitReuse(uint8_t found) {
    reuse_ |= found;
  }

  // Whether percentages of the node's height are definite to its items' flex
  // bases. Where that takes work to tell, a request only records how to find
  // it, and isHeightDefiniteForFlexBases() does on the first read
  enum class PendingHeight : uint8_t { None, ByItself, ByOwner };

  PendingHeight pendingHeight() const {
    return pendingHeight_;
  }

  void deferIsHeightDefinite(PendingHeight how) {
    pendingHeight_ = how;
    // What an entry holds while nothing has read it
    reuse_ |= CachedMeasurement::kDefiniteForFlexBases;
  }

  bool isHeightDefinite() const {
    return (reuse_ & CachedMeasurement::kDefiniteForFlexBases) != 0;
  }

  void setIsHeightDefinite(bool definite) {
    setReuseBit(CachedMeasurement::kDefiniteForFlexBases, definite);
    pendingHeight_ = PendingHeight::None;
  }

  // Whether the node's layout can depend on that, set by the passes that
  // computed it since its style or items last changed
  bool readsHeightDefiniteness() const {
    return (reuse_ & CachedMeasurement::kReadsFlexBasisDefiniteness) != 0;
  }

  void setReadsHeightDefiniteness(bool reads) {
    setReuseBit(CachedMeasurement::kReadsFlexBasisDefiniteness, reads);
  }

  bool computedAutoMinMainSizeResolved() const {
    return computedAutoMinMainSizeResolved_;
  }

  void setComputedAutoMinMainSizeResolved(bool resolved) {
    computedAutoMinMainSizeResolved_ = resolved;
  }

  DepthSource depthSource() const {
    return depthSource_;
  }

  void setDepthSource(DepthSource depthSource) {
    depthSource_ = depthSource;
  }

  // Set by the first pass of a flex distribution and reset for each line
  FlexFreeze flexFreeze() const {
    return flexFreeze_;
  }

  void setFlexFreeze(FlexFreeze flexFreeze) {
    flexFreeze_ = flexFreeze;
  }

  bool minContentResolvesAgainstOwnerWidth(Dimension axis) const {
    return axis == Dimension::Width
        ? minContentWidthResolvesAgainstOwnerWidth_
        : minContentHeightResolvesAgainstOwnerWidth_;
  }

  void setMinContentResolvesAgainstOwnerWidth(Dimension axis, bool resolves) {
    if (axis == Dimension::Width) {
      minContentWidthResolvesAgainstOwnerWidth_ = resolves;
    } else {
      minContentHeightResolvesAgainstOwnerWidth_ = resolves;
    }
  }

  // The stamp of a rounded subtree that must not be skipped
  static constexpr uint32_t kRoundedInPlace = UINT32_MAX;

  uint32_t roundingEpoch() const {
    return roundingEpoch_;
  }

  // Whether the leading edge of this node was at this part of a pixel when its
  // subtree was last rounded
  bool hasRoundingPhase(double left, double top) const {
    return static_cast<double>(roundingPhase_[0]) == left &&
        static_cast<double>(roundingPhase_[1]) == top;
  }

  void setRounded(double left, double top, uint32_t epoch) {
    const auto exact = [](double value) {
      const auto stored = static_cast<float>(value);
      return static_cast<double>(stored) == value ? stored : YGUndefined;
    };
    roundingPhase_ = {{exact(left), exact(top)}};
    roundingEpoch_ = epoch;
  }

  // Rounding must visit this node's subtree again: something in it was laid
  // out, or moved between trees
  void markRoundingStale() {
    roundingEpoch_ = 0;
  }

  float dimension(Dimension axis) const {
    return dimensions_[yoga::to_underlying(axis)];
  }

  // The size layout gives: rounding changes dimension() and keeps this one
  void setDimension(Dimension axis, float dimension) {
    dimensions_[yoga::to_underlying(axis)] = dimension;
    rawDimensions_[yoga::to_underlying(axis)] = dimension;
  }

  void setRoundedDimension(Dimension axis, float dimension) {
    dimensions_[yoga::to_underlying(axis)] = dimension;
  }

  float measuredDimension(Dimension axis) const {
    return measuredDimensions_[yoga::to_underlying(axis)];
  }

  float rawDimension(Dimension axis) const {
    return rawDimensions_[yoga::to_underlying(axis)];
  }

  void setMeasuredDimension(Dimension axis, float dimension) {
    measuredDimensions_[yoga::to_underlying(axis)] = dimension;
  }

  float position(PhysicalEdge physicalEdge) const {
    return position_[yoga::to_underlying(physicalEdge)];
  }

  void setPosition(PhysicalEdge physicalEdge, float dimension) {
    const auto edge = yoga::to_underlying(physicalEdge);
    position_[edge] = dimension;
    if (edge < unroundedPosition_.size()) {
      unroundedPosition_[edge] = dimension;
    }
  }

  // Only Left and Top are rounded, so the other edges have no unrounded copy.
  float unroundedPosition(PhysicalEdge physicalEdge) const {
    const auto edge = yoga::to_underlying(physicalEdge);
    return edge < unroundedPosition_.size() ? unroundedPosition_[edge]
                                            : position_[edge];
  }

  void setRoundedPosition(float dimension, PhysicalEdge physicalEdge) {
    position_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  float margin(PhysicalEdge physicalEdge) const {
    return margin_[yoga::to_underlying(physicalEdge)];
  }

  void setMargin(PhysicalEdge physicalEdge, float dimension) {
    margin_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  float border(PhysicalEdge physicalEdge) const {
    return border_[yoga::to_underlying(physicalEdge)];
  }

  void setBorder(PhysicalEdge physicalEdge, float dimension) {
    border_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  float padding(PhysicalEdge physicalEdge) const {
    return padding_[yoga::to_underlying(physicalEdge)];
  }

  void setPadding(PhysicalEdge physicalEdge, float dimension) {
    padding_[yoga::to_underlying(physicalEdge)] = dimension;
  }

  struct Edges {
    std::array<float, 4> margin;
    std::array<float, 4> border;
    std::array<float, 4> padding;

    bool operator==(const Edges&) const = default;
  };

  Edges edges() const {
    return {margin_, border_, padding_};
  }

  void setEdges(const Edges& edges) {
    margin_ = edges.margin;
    border_ = edges.border;
    padding_ = edges.padding;
  }

  YG_EXPORT bool operator==(LayoutResults layout) const;

 private:
  static constexpr uint8_t kKeptBetweenVisits =
      CachedMeasurement::kDefiniteForFlexBases |
      CachedMeasurement::kReadsFlexBasisDefiniteness;

  void setReuseBit(uint8_t bit, bool set) {
    reuse_ = static_cast<uint8_t>(set ? reuse_ | bit : reuse_ & ~bit);
  }

  Direction direction_ : bitCount<Direction>() = Direction::Inherit;
  bool hadOverflow_ : 1 = false;
  bool computedAutoMinMainSizeResolved_ : 1 = false;
  bool minContentWidthResolvesAgainstOwnerWidth_ : 1 = false;
  bool minContentHeightResolvesAgainstOwnerWidth_ : 1 = false;
  FlexFreeze flexFreeze_ : 2 = FlexFreeze::None;
  DepthSource depthSource_ : 3 = DepthSource::None;
  uint8_t reuse_ = CachedMeasurement::kDefiniteForFlexBases;
  PendingHeight pendingHeight_ = PendingHeight::None;

  std::array<float, 2> dimensions_ = {{YGUndefined, YGUndefined}};
  std::array<float, 2> measuredDimensions_ = {{YGUndefined, YGUndefined}};
  std::array<float, 2> rawDimensions_ = {{YGUndefined, YGUndefined}};
  std::array<float, 4> position_ = {};
  std::array<float, 2> unroundedPosition_ = {};
  std::array<float, 2> roundingPhase_ = {};
  std::array<float, 4> margin_ = {};
  std::array<float, 4> border_ = {};
  std::array<float, 4> padding_ = {};

  static_assert(
      yoga::to_underlying(PhysicalEdge::Left) == 0 &&
          yoga::to_underlying(PhysicalEdge::Top) == 1,
      "unroundedPosition_ holds the Left and Top edges");
};

} // namespace facebook::yoga
