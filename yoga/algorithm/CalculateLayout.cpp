/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

#include <yoga/Yoga.h>

#include <yoga/algorithm/AbsoluteLayout.h>
#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/Baseline.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/Cache.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/Flatten.h>
#include <yoga/algorithm/FlexBasis.h>
#include <yoga/algorithm/FlexDirection.h>
#include <yoga/algorithm/FlexLine.h>
#include <yoga/algorithm/GridContainer.h>
#include <yoga/algorithm/LayoutEdges.h>
#include <yoga/algorithm/MaxContent.h>
#include <yoga/algorithm/MinContent.h>
#include <yoga/algorithm/PixelGrid.h>
#include <yoga/algorithm/SizingMode.h>
#include <yoga/algorithm/TrailingPosition.h>
#include <yoga/algorithm/grid/GridLanesLayout.h>
#include <yoga/algorithm/grid/GridLayout.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/debug/Log.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <yoga/numeric/Comparison.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

constinit std::atomic<uint32_t> gCurrentGenerationCount(0);

// Whether the exact height `node` is laid out at is the main size of an item
// that is not definite: the container is a column whose own height is
// indefinite, and the item has no definite height, no definite flex basis
// (css-flexbox-1 §9.8) and no aspect ratio to take a height from its width.
// A percentage basis cannot resolve there and stands for the content, so the
// `height` beside it sets no main size. `flex: <number>` is the web's `0%`.
// The errata that keep a stored flex basis take the height in both cases.
// The items of a grid container are no items of a column: their height is their
// own or that of their area (css-grid-1 §11), and it reads no flex-direction.
static bool isIndefiniteMainSizeOfColumnItem(
    const yoga::Node* const node,
    const float ownerHeight) {
  if (yoga::isDefined(ownerHeight)) {
    return false;
  }
  auto owner = node->getOwner();
  while (owner != nullptr && owner->style().display() == Display::Contents) {
    owner = owner->getOwner();
  }
  return owner != nullptr && !isGridContainer(owner) &&
      isColumn(owner->style().flexDirection()) &&
      (node->getProcessedDimension(Dimension::Height)
           .resolve(ownerHeight)
           .isUndefined() ||
       (!node->hasErrata(Errata::FlexBasisKeptBetweenPasses) &&
        node->processFlexBasis().isPercent())) &&
      node->style().flexBasis().resolve(ownerHeight).isUndefined() &&
      node->style().aspectRatio().isUndefined();
}

// Whether percentages of the owner's height are definite to the flex bases of
// its items, so that an item takes them from the height it is given. An
// absolute box resolves against a containing block that is laid out
static bool isOwnerHeightDefinite(const yoga::Node* const node) {
  yoga::Node* owner = node->getOwner();
  while (owner != nullptr && owner->style().display() == Display::Contents) {
    owner = owner->getOwner();
  }
  return owner == nullptr || !isFlexContainer(owner) ||
      node->style().positionType() == PositionType::Absolute ||
      isHeightDefiniteForFlexBases(owner);
}

bool isHeightDefiniteForFlexBases(yoga::Node* const node) {
  LayoutResults& layout = node->getLayout();
  const auto pending = layout.pendingHeight();
  if (pending != LayoutResults::PendingHeight::None) {
    // The height is exact. Where the owner does not make it definite, a column
    // item's is definite only by itself
    layout.setIsHeightDefinite(
        node->hasErrata(Errata::FlexBasisKeptBetweenPasses) ||
        (pending == LayoutResults::PendingHeight::ByOwner &&
         isOwnerHeightDefinite(node)) ||
        !isIndefiniteMainSizeOfColumnItem(node, YGUndefined));
  }
  return layout.isHeightDefinite();
}

// constrainMaxSizeForMode where there is a maximum. Its own function, so that
// the call without one stays as cheap as it was
YOGA_NOINLINE
static void constrainToBounds(
    const yoga::Node* node,
    Direction direction,
    FlexDirection axis,
    FloatOptional maxDimension,
    float ownerAxisSize,
    float ownerWidth,
    /*in_out*/ SizingMode* mode,
    /*in_out*/ float* size) {
  const auto winningMin = minDimensionAboveMax(
      node, direction, dimension(axis), ownerAxisSize, ownerWidth);
  const FloatOptional margin{
      node->style().computeMarginForAxis(axis, ownerWidth)};
  // Where both limits are lengths, the winning minimum is the size on every
  // path, so content is measured in it even where less space is offered. A
  // percentage can resolve against another base on another path, so there it
  // only caps.
  if (winningMin.isDefined() &&
      node->style().minDimension(dimension(axis)).isPoints() &&
      node->style().maxDimension(dimension(axis)).isPoints()) {
    *size = (winningMin + margin).unwrap();
    if (*mode == SizingMode::MaxContent) {
      *mode = SizingMode::FitContent;
    }
    return;
  }
  const FloatOptional maxSize =
      yoga::maxOrDefined(maxDimension, winningMin) + margin;
  switch (*mode) {
    case SizingMode::StretchFit:
    case SizingMode::FitContent:
      *size = (maxSize.isUndefined() || *size < maxSize.unwrap())
          ? *size
          : maxSize.unwrap();
      break;
    case SizingMode::MaxContent:
      if (maxSize.isDefined()) {
        *mode = SizingMode::FitContent;
        *size = maxSize.unwrap();
      }
      break;
  }
}

void constrainMaxSizeForMode(
    const yoga::Node* node,
    Direction direction,
    FlexDirection axis,
    float ownerAxisSize,
    float ownerWidth,
    /*in_out*/ SizingMode* mode,
    /*in_out*/ float* size) {
  const auto maxDimension = node->style().resolvedMaxDimension(
      direction, dimension(axis), ownerAxisSize, ownerWidth);
  if (maxDimension.isUndefined()) {
    return;
  }
  constrainToBounds(
      node,
      direction,
      axis,
      maxDimension,
      ownerAxisSize,
      ownerWidth,
      mode,
      size);
}

// Keeps every layout above `node` from being answered from its cache, so that
// the node is visited again.
static void invalidateOwnerLayouts(const yoga::Node* const node) {
  for (auto owner = node->getOwner(); owner != nullptr;
       owner = owner->getOwner()) {
    owner->getLayout().cachedLayout = {};
  }
}

YOGA_NOINLINE
void refreshLayoutEdges(
    yoga::Node* const node,
    const Direction ownerDirection,
    const float ownerWidth) {
  setLayoutEdges(node, node->resolveDirection(ownerDirection), ownerWidth);
}

// The edges of a node answered from its cache. A layout writes them. So does a
// measurement whose baseline callback reads them next; the node then keeps
// them, and is visited again if they changed.
YOGA_NOINLINE
static void refreshCachedEdges(
    yoga::Node* const node,
    const Direction ownerDirection,
    const float ownerWidth,
    const bool performLayout) {
  if (performLayout) {
    refreshLayoutEdges(node, ownerDirection, ownerWidth);
  } else if (node->hasBaselineFunc()) {
    const LayoutResults::Edges laidOutEdges = node->getLayout().edges();
    refreshLayoutEdges(node, ownerDirection, ownerWidth);
    if (node->getLayout().edges() != laidOutEdges) {
      invalidateOwnerLayouts(node);
    }
  }
}

static void measureNodeWithMeasureFunc(
    yoga::Node* const node,
    const Direction direction,
    float availableWidth,
    float availableHeight,
    const SizingMode widthSizingMode,
    const SizingMode heightSizingMode,
    const float ownerWidth,
    const float ownerHeight,
    LayoutData& layoutMarkerData,
    const LayoutPassReason reason) {
  yoga::assertFatalWithNode(
      node,
      node->hasMeasureFunc(),
      "Expected node to have custom measure function");

  if (widthSizingMode == SizingMode::MaxContent) {
    availableWidth = YGUndefined;
  }
  if (heightSizingMode == SizingMode::MaxContent) {
    availableHeight = YGUndefined;
  }

  const auto& layout = node->getLayout();
  const float paddingAndBorderAxisRow = layout.padding(PhysicalEdge::Left) +
      layout.padding(PhysicalEdge::Right) + layout.border(PhysicalEdge::Left) +
      layout.border(PhysicalEdge::Right);
  const float paddingAndBorderAxisColumn = layout.padding(PhysicalEdge::Top) +
      layout.padding(PhysicalEdge::Bottom) + layout.border(PhysicalEdge::Top) +
      layout.border(PhysicalEdge::Bottom);

  // We want to make sure we don't call measure with negative size
  const float innerWidth = yoga::isUndefined(availableWidth)
      ? availableWidth
      : yoga::maxOrDefined(0.0f, availableWidth - paddingAndBorderAxisRow);
  const float innerHeight = yoga::isUndefined(availableHeight)
      ? availableHeight
      : yoga::maxOrDefined(0.0f, availableHeight - paddingAndBorderAxisColumn);

  // The sizes before the node's bounds
  float contentWidth = availableWidth;
  float contentHeight = availableHeight;

  if (widthSizingMode == SizingMode::StretchFit &&
      heightSizingMode == SizingMode::StretchFit) {
    // Don't bother sizing the text if both dimensions are already defined.
    node->setLayoutMeasuredDimension(
        boundAxis(
            node,
            FlexDirection::Row,
            direction,
            availableWidth,
            ownerWidth,
            ownerWidth),
        Dimension::Width);
    node->setLayoutMeasuredDimension(
        boundAxis(
            node,
            FlexDirection::Column,
            direction,
            availableHeight,
            ownerHeight,
            ownerWidth),
        Dimension::Height);
  } else {
    Event::publish<Event::MeasureCallbackStart>(node);

    // Measure the text under the current constraints.
    const YGSize measuredSize = node->measure(
        innerWidth,
        measureMode(widthSizingMode),
        innerHeight,
        measureMode(heightSizingMode));

    layoutMarkerData.measureCallbacks += 1;
    layoutMarkerData.measureCallbackReasonsCount[static_cast<size_t>(reason)] +=
        1;

    Event::publish<Event::MeasureCallbackEnd>(
        node,
        {.width = innerWidth,
         .widthMeasureMode = unscopedEnum(measureMode(widthSizingMode)),
         .height = innerHeight,
         .heightMeasureMode = unscopedEnum(measureMode(heightSizingMode)),
         .measuredWidth = measuredSize.width,
         .measuredHeight = measuredSize.height,
         .reason = reason});

    if (widthSizingMode != SizingMode::StretchFit) {
      contentWidth = measuredSize.width + paddingAndBorderAxisRow;
    }
    if (heightSizingMode != SizingMode::StretchFit) {
      contentHeight = measuredSize.height + paddingAndBorderAxisColumn;
    }

    node->setLayoutMeasuredDimension(
        boundAxis(
            node,
            FlexDirection::Row,
            direction,
            contentWidth,
            ownerWidth,
            ownerWidth),
        Dimension::Width);

    node->setLayoutMeasuredDimension(
        boundAxis(
            node,
            FlexDirection::Column,
            direction,
            contentHeight,
            ownerHeight,
            ownerWidth),
        Dimension::Height);
  }

  // The content was not measured at the size a bound gave it, nor at a width
  // above the one offered, where text wraps differently. Content taller than
  // the offer is kept: text does not depend on the height it is offered.
  const float width = layout.measuredDimension(Dimension::Width);
  if ((width != contentWidth ||
       (width > availableWidth &&
        !yoga::inexactEquals(width, availableWidth)) ||
       layout.measuredDimension(Dimension::Height) != contentHeight) &&
      !node->hasErrata(Errata::CacheReusesNearbySizes)) {
    node->getLayout().addVisitReuse(CachedMeasurement::kAnswersOnlyItsRequest);
  }
}

// For nodes with no children, use the available values if they were provided,
// or the minimum size as indicated by the padding and border sizes.
// Flattened: runs for every empty leaf
YOGA_FLATTEN
static void measureNodeWithoutChildren(
    yoga::Node* const node,
    const Direction direction,
    const float availableWidth,
    const float availableHeight,
    const SizingMode widthSizingMode,
    const SizingMode heightSizingMode,
    const float ownerWidth,
    const float ownerHeight) {
  const auto& layout = node->getLayout();

  const auto bound = [&](FlexDirection axis, float size, float ownerSize) {
    const auto start = flexStartEdge(axis);
    const auto end = flexEndEdge(axis);
    const float paddingAndBorder =
        (layout.padding(start) + layout.border(start)) +
        (layout.padding(end) + layout.border(end));
    return yoga::maxOrDefined(
        boundAxisWithinMinAndMax(
            node, direction, axis, FloatOptional{size}, ownerSize, ownerWidth)
            .unwrap(),
        paddingAndBorder);
  };

  float width = availableWidth;
  if (widthSizingMode == SizingMode::MaxContent ||
      widthSizingMode == SizingMode::FitContent) {
    width = layout.padding(PhysicalEdge::Left) +
        layout.padding(PhysicalEdge::Right) +
        layout.border(PhysicalEdge::Left) + layout.border(PhysicalEdge::Right);
  }
  node->setLayoutMeasuredDimension(
      bound(FlexDirection::Row, width, ownerWidth), Dimension::Width);

  float height = availableHeight;
  if (heightSizingMode == SizingMode::MaxContent ||
      heightSizingMode == SizingMode::FitContent) {
    height = layout.padding(PhysicalEdge::Top) +
        layout.padding(PhysicalEdge::Bottom) +
        layout.border(PhysicalEdge::Top) + layout.border(PhysicalEdge::Bottom);
  }
  node->setLayoutMeasuredDimension(
      bound(FlexDirection::Column, height, ownerHeight), Dimension::Height);
}

inline bool isFixedSize(float dim, SizingMode sizingMode) {
  return sizingMode == SizingMode::StretchFit ||
      (yoga::isDefined(dim) && sizingMode == SizingMode::FitContent &&
       dim <= 0.0);
}

// Flattened: runs for every node measured at a fixed size
YOGA_FLATTEN
static bool measureNodeWithFixedSize(
    yoga::Node* const node,
    const Direction direction,
    const float availableWidth,
    const float availableHeight,
    const SizingMode widthSizingMode,
    const SizingMode heightSizingMode,
    const float ownerWidth,
    const float ownerHeight) {
  if (isFixedSize(availableWidth, widthSizingMode) &&
      isFixedSize(availableHeight, heightSizingMode)) {
    const auto& layout = node->getLayout();
    const auto paddingAndBorder = [&layout](PhysicalEdge edge) {
      return layout.padding(edge) + layout.border(edge);
    };

    node->setLayoutMeasuredDimension(
        yoga::maxOrDefined(
            boundAxisWithinMinAndMax(
                node,
                direction,
                FlexDirection::Row,
                FloatOptional{
                    yoga::isUndefined(availableWidth) ||
                            (widthSizingMode == SizingMode::FitContent &&
                             availableWidth < 0.0f)
                        ? 0.0f
                        : availableWidth},
                ownerWidth,
                ownerWidth)
                .unwrap(),
            paddingAndBorder(PhysicalEdge::Left) +
                paddingAndBorder(PhysicalEdge::Right)),
        Dimension::Width);

    node->setLayoutMeasuredDimension(
        yoga::maxOrDefined(
            boundAxisWithinMinAndMax(
                node,
                direction,
                FlexDirection::Column,
                FloatOptional{
                    yoga::isUndefined(availableHeight) ||
                            (heightSizingMode == SizingMode::FitContent &&
                             availableHeight < 0.0f)
                        ? 0.0f
                        : availableHeight},
                ownerHeight,
                ownerWidth)
                .unwrap(),
            paddingAndBorder(PhysicalEdge::Top) +
                paddingAndBorder(PhysicalEdge::Bottom)),
        Dimension::Height);
    return true;
  }

  return false;
}

static bool isLayoutZeroedOutRecursively(const yoga::Node* const node) {
  // A dirty node must be visited, so that zeroing out clears its dirty flag.
  if (node->isDirty() || !node->getHasNewLayout()) {
    return false;
  }
  // `configVersion` only validates the layout cache, which is empty after
  // zeroing out.
  LayoutResults zeroedOutLayout;
  zeroedOutLayout.setDimension(Dimension::Width, 0);
  zeroedOutLayout.setDimension(Dimension::Height, 0);
  zeroedOutLayout.configVersion = node->getLayout().configVersion;
  if (!(node->getLayout() == zeroedOutLayout) ||
      node->depthSource() != DepthSource::None) {
    return false;
  }
  for (const auto child : node->getChildren()) {
    if (!isLayoutZeroedOutRecursively(child)) {
      return false;
    }
  }
  return true;
}

void zeroOutLayoutRecursively(yoga::Node* const node) {
  node->setDirty(false);
  node->setLayout({});
  node->setLayoutDimension(0, Dimension::Width);
  node->setLayoutDimension(0, Dimension::Height);
  node->setHasNewLayout(true);

  // A display: none subtree is zeroed out on every layout pass of its parent.
  // Most of it is usually still zeroed out from an earlier pass, but owned by
  // an earlier tree, so cloning it to zero it out again changes nothing. Only
  // clone and recurse into the children whose subtree needs it.
  //
  // This relies on the embedder leaving `hasNewLayout` set under display: none
  // nodes. Children that are skipped keep their owner from the earlier tree.
  for (size_t i = 0; i < node->getChildCount(); i++) {
    if (isLayoutZeroedOutRecursively(node->getChild(i))) {
      continue;
    }
    node->cloneChildIfNeeded(i);
    zeroOutLayoutRecursively(node->getChild(i));
  }
}

void cleanupContentsNodesRecursively(
    yoga::Node* const node,
    bool didPerformLayout) {
  if (node->hasContentsChildren()) [[unlikely]] {
    node->cloneContentsChildrenIfNeeded();
    for (auto child : node->getChildren()) {
      if (child->style().display() == Display::Contents) {
        child->setLayout({});
        child->setLayoutDimension(0, Dimension::Width);
        child->setLayoutDimension(0, Dimension::Height);
        if (didPerformLayout) {
          child->setHasNewLayout(true);
        }
        child->setDirty(false);
        child->cloneChildrenIfNeeded();

        cleanupContentsNodesRecursively(child, didPerformLayout);
      }
    }
  }
}

float calculateAvailableInnerDimension(
    const yoga::Node* const node,
    const Direction direction,
    const Dimension dimension,
    const float availableDim,
    const float paddingAndBorder,
    const float ownerDim,
    const float ownerWidth) {
  float availableInnerDim = availableDim - paddingAndBorder;
  // Max dimension overrides predefined dimension value; Min dimension in turn
  // overrides both of the above
  if (yoga::isDefined(availableInnerDim)) {
    // We want to make sure our available height does not violate min and max
    // constraints
    const FloatOptional minDimensionOptional =
        node->style().resolvedMinDimension(
            direction, dimension, ownerDim, ownerWidth);
    const float minInnerDim = minDimensionOptional.isUndefined()
        ? 0.0f
        : minDimensionOptional.unwrap() - paddingAndBorder;

    const FloatOptional maxDimensionOptional =
        node->style().resolvedMaxDimension(
            direction, dimension, ownerDim, ownerWidth);

    const float maxInnerDim = maxDimensionOptional.isUndefined()
        ? FLT_MAX
        : maxDimensionOptional.unwrap() - paddingAndBorder;
    availableInnerDim = yoga::maxOrDefined(
        yoga::minOrDefined(availableInnerDim, maxInnerDim), minInnerDim);
  }

  return availableInnerDim;
}

// Returns the min-content size of `node` along `requestedAxis`, used by CSS
// Flexbox §4.5 automatic minimum sizing.
//
// Mirrors RenderCore FlexLayout's `AlgorithmBase::computeMinContentSize` /
// `measureMinContentMainSize` pair (see `xplat/flexlayout/flexlayout/
// FlexboxAlgorithm.h`). Unlike FlexLayout, which crosses a JNI/bridge
// boundary for nested flex containers via thread-local min-content markers,
// Yoga's flex containers are native nodes — so this function recurses
// directly into containers rather than going through a measure callback.
//
// Algorithm:
//   * Leaf with measure function: invoke it with no limit on its height,
//     and with an `AtMost 0` width when probing a width or the leaf's
//     content width when probing a height. Text measure-funcs respond with
//     longest-word width and with the height of their wrapped lines;
//     image/collection-like measures respond with 0 along their scroll
//     axis.
//   * Empty leaf: return 0.
//   * Container: iterate in-flow children. For each, take its
//     min-content contribution along `requestedAxis` plus its margins:
//     the sum of them where that is the container's main axis, the
//     largest where it is its cross axis or the container is a
//     wrapping row. Add the gaps between the children that add up, and
//     the container's own padding and border on both ends of the axis.
//
// Container-level recursion does no layout writes (no positions, no
// alignment, no flex distribution); only the descendant leaf measure
// callbacks observe state changes (the same ones a normal layout pass
// would invoke). A child the container does not own is cloned before the walk
// measures or walks it, since the measure callbacks and the memoized results
// write to it; a child the walk skips, or only reads, stays shared, unless a
// display: contents node holds it, which is cloned with its children.
//
// Results are memoized per node and axis (see `LayoutResults::minContent`) for
// as long as the node's cached measurements hold, so a later layout walks only
// the subtrees that changed: a leaf's measure callback runs again only once the
// leaf is marked dirty or, for its height, given a new `ownerWidth`, and a
// container is walked again for a new `ownerWidth` only for its height, when a
// percentage padding or margin or a measured leaf below it is read at the
// content width that `ownerWidth` gives it. Below a box whose width is being
// found, percentages of that width count as zero (css-sizing-3 §5.2.1).
// Out of line: a flattened caller does not take in the min-content walk
YOGA_NOINLINE
static MinContentSize computeMinContentMainSize(
    yoga::Node* const node,
    const FlexDirection requestedAxis,
    const Direction ownerDirection,
    const float ownerWidth,
    const float ownerHeight,
    const uint32_t generationCount) {
  const std::optional<MinContentSize> read = readMinContentMainSize(
      node, requestedAxis, ownerDirection, ownerWidth, generationCount);
  if (read.has_value()) {
    return *read;
  }
  return measureOrWalkMinContentMainSize(
      node,
      requestedAxis,
      ownerDirection,
      ownerWidth,
      ownerHeight,
      generationCount);
}

// Sum each in-flow item at its bounded outer size, including the gaps between
// items. A wrapping row needs the contributions across all of its lines.
static float wrappingRowContentWidth(
    const yoga::Node* node,
    FlexDirection mainAxis,
    Direction direction,
    float itemOwnerMainSize,
    float itemOwnerWidth,
    float availableInnerWidth,
    float availableInnerMainDim) {
  float width = 0;
  size_t itemCount = 0;
  for (const yoga::Node* const child : node->getLayoutChildren()) {
    if (child->style().display() == Display::None ||
        child->style().positionType() == PositionType::Absolute) {
      continue;
    }
    width += boundAxisWithinMinAndMax(
                 child,
                 direction,
                 mainAxis,
                 child->getLayout().computedFlexBasis,
                 itemOwnerMainSize,
                 itemOwnerWidth)
                 .unwrap() +
        child->style().computeMarginForAxis(mainAxis, availableInnerWidth);
    itemCount++;
  }
  if (itemCount > 1) {
    width += node->style().computeGapForAxis(mainAxis, availableInnerMainDim) *
        static_cast<float>(itemCount - 1);
  }
  return width;
}

// The min-content inner width of a single-line row whose items take
// contributions: the sum of its items' min-content contributions, each capped
// and floored by a length flex basis as its max-content contribution is, with
// their margins and the gaps between them. Yoga's general min-content width
// does not apply the cap and the floor. Undefined where the row states its
// own min-content width.
// Out of line: a flattened caller does not take in the min-content walk
YOGA_NOINLINE
static float computeMinContentInnerWidthOfFlexedRow(
    yoga::Node* const node,
    const FlexDirection mainAxis,
    const Direction direction,
    const float ownerHeight,
    const float availableInnerWidth,
    const uint32_t generationCount) {
  if (node->getMinContentWidth().isDefined()) {
    return YGUndefined;
  }
  float minContentInnerWidth = 0;
  size_t itemCount = 0;
  for (size_t i = 0; i < node->getChildCount(); i++) {
    const Style& childStyle = node->getChild(i)->style();
    if (childStyle.display() == Display::None ||
        childStyle.positionType() == PositionType::Absolute) {
      continue;
    }
    float contribution = computeChildMinContentContribution<false>(
        node,
        i,
        mainAxis,
        direction,
        YGUndefined,
        ownerHeight,
        generationCount);
    // Read the child again because measuring it may have cloned it
    const yoga::Node* const child = node->getChild(i);
    const auto styleFlexBasis = child->processFlexBasis();
    if (styleFlexBasis.isPoints() && child->getConfig()->useWebFlexBasis()) {
      const float flexBasis = child
                                  ->resolveProcessedFlexBasis(
                                      styleFlexBasis,
                                      direction,
                                      mainAxis,
                                      availableInnerWidth,
                                      YGUndefined)
                                  .unwrap();
      if (child->resolveFlexGrow() == 0) {
        contribution = yoga::minOrDefined(contribution, flexBasis);
      }
      if (child->resolveFlexShrink() == 0) {
        contribution = yoga::maxOrDefined(contribution, flexBasis);
      }
      contribution = boundAxis(
          child, mainAxis, direction, contribution, YGUndefined, YGUndefined);
    }
    minContentInnerWidth += contribution +
        child->style().computeMarginForAxis(mainAxis, YGUndefined);
    itemCount++;
  }
  // A percentage gap resolves against the size being found, so it counts as
  // zero, as the items' percentage padding and margins do above (css-sizing-3
  // §5.2.1)
  if (itemCount > 1) {
    minContentInnerWidth += node->style().computeGapForAxis(mainAxis, 0.0f) *
        static_cast<float>(itemCount - 1);
  }
  return minContentInnerWidth;
}

// Computes the CSS Flexbox §4.5 automatic minimum main-axis size for
// `child`. Returns Undefined when no auto-min applies (feature off, explicit
// `min-{w,h}` already set, or `display:none`); 0 when the item's own
// `overflow != visible` (the spec's per-item escape hatch); or a concrete
// floor otherwise.
//
// Floor = min(content-size, specified-size) capped by max-size, with the
// transferred (aspect-ratio × cross-size) suggestion replacing the
// specified-size leg when the item has an aspect ratio but no specified
// main size. See https://www.w3.org/TR/css-flexbox-1/#min-size-auto.
// Out of line: a flattened caller does not take in the min-content walk
YOGA_NOINLINE
static FloatOptional computeAutoMinMainSize(
    yoga::Node* const child,
    const FlexDirection mainAxis,
    const Direction direction,
    const float ownerMainAxisSize,
    const float ownerWidth,
    const float ownerHeight,
    const uint32_t generationCount) {
  if (child->hasErrata(Errata::MinSizeUndefinedInsteadOfAuto)) {
    return FloatOptional{};
  }
  if (child->style().display() == Display::None) {
    return FloatOptional{};
  }
  // Explicit `min-{w,h}` (including `0`) wins over auto. This is the
  // CSS-spec opt-out (§4.5).
  if (child->style().minDimension(dimension(mainAxis)).isDefined()) {
    return FloatOptional{};
  }
  // Per CSS §4.5: a flex item that is a scroll container gets auto-min = 0
  // (let scrolling handle overflow rather than enforce a content-based
  // minimum). `overflow: clip` clips without making a scroll container
  // (css-overflow-3 §3.1), so it keeps its content-based minimum.
  const Overflow overflow = child->style().overflow();
  if (overflow == Overflow::Hidden || overflow == Overflow::Scroll) {
    return FloatOptional{0.0f};
  }

  const Dimension mainDim = dimension(mainAxis);
  const Dimension crossDim =
      isRow(mainAxis) ? Dimension::Height : Dimension::Width;
  const bool isMainAxisRow = isRow(mainAxis);

  // Specified size suggestion: the resolved main-axis style dimension.
  const FloatOptional specifiedMain = child->getResolvedDimension(
      direction, mainDim, ownerMainAxisSize, ownerWidth);

  // Transferred size suggestion: cross × aspect-ratio, if both are definite.
  FloatOptional transferredMain;
  const FloatOptional aspectRatio = child->style().aspectRatio();
  if (aspectRatio.isDefined()) {
    const float crossOwner = isMainAxisRow ? ownerHeight : ownerWidth;
    const FloatOptional crossResolved = child->getResolvedDimension(
        direction, crossDim, crossOwner, ownerWidth);
    if (crossResolved.isDefined()) {
      const float ratio = aspectRatio.unwrap();
      const float crossValue = crossResolved.unwrap();
      transferredMain = FloatOptional{
          usesContentBoxAspectRatio(child)
              ? transferBoundedContentBoxCrossSize(
                    child,
                    crossValue,
                    isMainAxisRow ? FlexDirection::Column : FlexDirection::Row,
                    direction,
                    crossOwner,
                    ownerWidth)
              : (isMainAxisRow ? crossValue * ratio : crossValue / ratio)};
    }
  }

  // Content size suggestion: probe via min-content recursion.
  const FloatOptional contentMain = FloatOptional{
      computeMinContentMainSize(
          child, mainAxis, direction, ownerWidth, ownerHeight, generationCount)
          .size};

  // Combine per §4.5: floor = min(content, specified) when specified is
  // definite; otherwise floor = min(content, transferred) when transferred
  // applies (item has aspect-ratio + definite cross + no specified main);
  // else floor = content.
  FloatOptional floor = contentMain;
  if (specifiedMain.isDefined()) {
    if (floor.isUndefined() || specifiedMain < floor) {
      floor = specifiedMain;
    }
  } else if (transferredMain.isDefined()) {
    if (floor.isUndefined() || transferredMain < floor) {
      floor = transferredMain;
    }
  }

  // §4.5: cap by the max main size.
  const FloatOptional maxMain = child->style().resolvedMaxDimension(
      direction, mainDim, ownerMainAxisSize, ownerWidth);
  if (maxMain.isDefined() && floor > maxMain) {
    floor = maxMain;
  }

  if (floor.isUndefined() || floor.unwrap() < 0.0f) {
    floor = FloatOptional{0.0f};
  }
  return floor;
}

// boundAxis with an additional lower bound from `child`'s CSS §4.5 automatic
// minimum main size, applied on the main axis only. Used inside the flex
// distribution to honor auto-min while preserving the existing
// min/max/padding-and-border clamping.
//
// The floor is computed on first use and cached on the child until
// `resolveFlexibleLength` resets it for the next line, so only items that
// actually grow or shrink run the min-content probe.
static float boundAxisWithAutoMin(
    yoga::Node* const child,
    const FlexDirection axis,
    const Direction direction,
    const float value,
    const float axisSize,
    const float ownerMainAxisSize,
    const float ownerWidth,
    const float ownerHeight,
    const uint32_t generationCount) {
  float bounded =
      boundAxis(child, axis, direction, value, axisSize, ownerWidth);
  LayoutResults& layout = child->getLayout();
  if (!layout.computedAutoMinMainSizeResolved()) {
    layout.computedAutoMinMainSize = computeAutoMinMainSize(
        child,
        axis,
        direction,
        ownerMainAxisSize,
        ownerWidth,
        ownerHeight,
        generationCount);
    layout.setComputedAutoMinMainSizeResolved(true);
  }
  const FloatOptional autoMin = layout.computedAutoMinMainSize;
  if (autoMin.isDefined() && bounded < autoMin.unwrap()) {
    bounded = autoMin.unwrap();
  }
  return bounded;
}

// Whether an item that can flex in the line's direction starts frozen at its
// hypothetical main size all the same, because its minimum or maximum already
// holds it on the far side of its flex base size (css-flexbox-1 §9.7, step 2).
// It then takes no part in the distribution: its flex factor leaves the line's
// total.
static bool isHeldByBound(
    const yoga::Node* const node,
    const yoga::Node* const child,
    const FlexDirection mainAxis,
    const Direction direction,
    const FlexFactorInUse flexFactorInUse,
    const float mainAxisOwnerSize,
    const float ownerWidth) {
  if (flexFactorInUse == FlexFactorInUse::None ||
      node->hasErrata(Errata::FlexFromClampedFlexBasis)) {
    return false;
  }
  const bool grows = flexFactorInUse == FlexFactorInUse::Grow;
  const float flexFactor =
      grows ? child->resolveFlexGrow() : child->resolveFlexShrink();
  if (yoga::isUndefined(flexFactor) || flexFactor == 0) {
    return false;
  }
  const FloatOptional flexBaseSize = child->getLayout().computedFlexBasis;
  const FloatOptional hypotheticalMainSize = boundAxisWithinMinAndMax(
      child, direction, mainAxis, flexBaseSize, mainAxisOwnerSize, ownerWidth);
  return grows ? flexBaseSize > hypotheticalMainSize
               : flexBaseSize < hypotheticalMainSize;
}

// The same, without resolving anything on a line where no limit changes a size
YOGA_ALWAYS_INLINE static inline bool startsFrozenWithFlexFactor(
    const yoga::Node* const node,
    const yoga::Node* const child,
    const FlexDirection mainAxis,
    const Direction direction,
    const FlexLine& flexLine,
    const float mainAxisOwnerSize,
    const float ownerWidth) {
  return flexLine.hasClampedItem &&
      isHeldByBound(
             node,
             child,
             mainAxis,
             direction,
             flexLine.layout.flexFactorInUse,
             mainAxisOwnerSize,
             ownerWidth);
}

// The size an item starts to grow or shrink from. An item that cannot flex in
// the direction the line flexes, or whose minimum or maximum already holds it
// on the far side of its flex base size, starts frozen at its hypothetical main
// size, which is its flex basis clamped by its minimum and maximum. Any other
// item starts from its flex base size (css-flexbox-1 §9.7, steps 2 and 3). The
// errata FlexFromClampedFlexBasis starts every item from the clamped size.
// Copied into its callers: runs for every item of a flexed line
YOGA_ALWAYS_INLINE static inline float flexStartSize(
    const yoga::Node* const node,
    const yoga::Node* const child,
    const FlexDirection mainAxis,
    const Direction direction,
    const FlexLine& flexLine,
    const float mainAxisOwnerSize,
    const float ownerWidth) {
  const FloatOptional flexBaseSize = child->getLayout().computedFlexBasis;
  if (!flexLine.hasClampedItem) {
    return flexBaseSize.unwrap();
  }
  const FlexFactorInUse flexFactorInUse = flexLine.layout.flexFactorInUse;
  const FloatOptional hypotheticalMainSize = boundAxisWithinMinAndMax(
      child, direction, mainAxis, flexBaseSize, mainAxisOwnerSize, ownerWidth);
  if (flexFactorInUse == FlexFactorInUse::None ||
      node->hasErrata(Errata::FlexFromClampedFlexBasis)) {
    return hypotheticalMainSize.unwrap();
  }
  const bool grows = flexFactorInUse == FlexFactorInUse::Grow;
  const float flexFactor =
      grows ? child->resolveFlexGrow() : child->resolveFlexShrink();
  const bool isFrozen = yoga::isUndefined(flexFactor) || flexFactor == 0 ||
      (grows ? flexBaseSize > hypotheticalMainSize
             : flexBaseSize < hypotheticalMainSize);
  return isFrozen ? hypotheticalMainSize.unwrap() : flexBaseSize.unwrap();
}

// Return whether a definite or stretched cross size takes precedence over the
// ratio
YOGA_NOINLINE
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
static bool resolveCrossSizeBeforeAspectRatio(
    const yoga::Node* node,
    yoga::Node* child,
    const FlexDirection crossAxis,
    const Direction direction,
    const float ownerCrossSize,
    const float availableInnerCrossDim,
    const float availableInnerWidth,
    const float marginCross,
    const bool isNodeFlexWrap,
    const SizingMode sizingModeCrossDim,
    float& childCrossSize,
    SizingMode& childCrossSizingMode) {
  if (!isNodeFlexWrap && yoga::isDefined(availableInnerCrossDim) &&
      sizingModeCrossDim == SizingMode::StretchFit &&
      hasStretchableAspectRatioCrossSize(child, crossAxis, ownerCrossSize) &&
      resolveChildAlignment(node, child) == Align::Stretch &&
      !hasAutoMarginOnAxis(node, child, crossAxis, direction)) {
    childCrossSize = availableInnerCrossDim;
    childCrossSizingMode = SizingMode::StretchFit;
    return true;
  }
  const auto crossDimension = dimension(crossAxis);
  if (!child->hasDefiniteLength(crossDimension, ownerCrossSize) ||
      (child->getProcessedDimension(crossDimension).isPercent() &&
       sizingModeCrossDim != SizingMode::StretchFit)) {
    return false;
  }
  childCrossSize =
      child
          ->getResolvedDimension(
              direction, crossDimension, ownerCrossSize, availableInnerWidth)
          .unwrap() +
      marginCross;
  childCrossSizingMode = yoga::isUndefined(childCrossSize)
      ? SizingMode::MaxContent
      : SizingMode::StretchFit;
  return true;
}

// Whether a definite cross size of `child` moves across its aspect ratio to a
// main size that is not a size, which leaves the ratio nothing to override the
// cross size with
static bool aspectRatioTransferOverflows(
    yoga::Node* const child,
    const FlexDirection mainAxis,
    const FlexDirection crossAxis,
    const Direction direction,
    const float ownerCrossSize,
    const float ownerMainSize,
    const float ownerWidth) {
  const Dimension crossDimension = dimension(crossAxis);
  if (!child->hasDefiniteLength(crossDimension, ownerCrossSize)) {
    return false;
  }
  const float crossSize =
      child
          ->getResolvedDimension(
              direction, crossDimension, ownerCrossSize, ownerWidth)
          .unwrap();
  // A percentage of a huge owner can overflow: that is no size to keep
  if (yoga::isinf(crossSize)) {
    return false;
  }
  const float transferred = transferAspectRatio(
      child, crossSize, crossDimension, direction, ownerWidth);
  return yoga::isinf(transferred) &&
      yoga::isUndefined(boundTransferredSize(
          child,
          mainAxis,
          direction,
          transferred,
          0.0f,
          ownerMainSize,
          ownerWidth));
}

// Resolves the `max-content` cross size of a flex item in the line loop, kept
// out of line so that the loop's common path stays small.
YOGA_NOINLINE
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
static void resolveMaxContentCrossSizeOfItem(
    yoga::Node* const child,
    const FlexDirection crossAxis,
    const float childMainSize,
    const Direction direction,
    const float availableInnerWidth,
    const float ownerHeightForChildren,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount,
    float& childCrossSize,
    SizingMode& childCrossSizingMode) {
  const SizedAxis crossSize = resolveMaxContentCrossSize(
      child,
      crossAxis,
      childMainSize,
      direction,
      availableInnerWidth,
      ownerHeightForChildren,
      layoutMarkerData,
      depth,
      generationCount);
  childCrossSize = crossSize.size;
  childCrossSizingMode = crossSize.sizingMode;
}

// Recomputes the processed sizes that the line loop replaced, which hold for
// one pass only. Out of line, as resolveMaxContentCrossSizeOfItem is.
YOGA_NOINLINE
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
static void resetMaxContentCrossSizes(yoga::Node* const node) {
  for (auto child : node->getLayoutChildren()) {
    if (child->style().hasMaxContentSize()) {
      child->resetProcessedDimensions();
    }
  }
}

// It distributes the free space to the flexible items and ensures that the size
// of the flex items abide the min and max constraints. At the end of this
// function the child nodes would have proper size. Prior using this function
// please ensure that distributeFreeSpaceFirstPass is called.
// Flattened: runs for every item of a flexed line
YOGA_FLATTEN
static float distributeFreeSpaceSecondPass(
    FlexLine& flexLine,
    yoga::Node* const node,
    const FlexDirection mainAxis,
    const FlexDirection crossAxis,
    const Direction direction,
    const float itemOwnerWidth,
    const float itemOwnerMainSize,
    const float availableInnerCrossDim,
    const float ownerMainDimForChildren,
    const float availableInnerWidth,
    const float ownerHeightForChildren,
    const bool mainAxisOverflows,
    const SizingMode sizingModeCrossDim,
    const bool performLayout,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount,
    const bool keepsFreezes) {
  float childFlexBasis = 0;
  float flexShrinkScaledFactor = 0;
  float flexGrowFactor = 0;
  float deltaFreeSpace = 0;
  const bool isMainAxisRow = isRow(mainAxis);
  const bool isNodeFlexWrap = node->style().flexWrap() != Wrap::NoWrap;
  const float ownerCrossDimForChildren =
      isMainAxisRow ? ownerHeightForChildren : availableInnerCrossDim;

  for (auto currentLineChild : flexLine.itemsInFlow) {
    childFlexBasis = flexStartSize(
        node,
        currentLineChild,
        mainAxis,
        direction,
        flexLine,
        itemOwnerMainSize,
        itemOwnerWidth);
    float updatedMainSize = childFlexBasis;

    // An initially frozen item has already left the totals. Its percentage
    // bound may resolve differently here than during line collection.
    const bool startsFrozen = startsFrozenWithFlexFactor(
        node,
        currentLineChild,
        mainAxis,
        direction,
        flexLine,
        itemOwnerMainSize,
        itemOwnerWidth);
    if (keepsFreezes &&
        currentLineChild->getLayout().flexFreeze() != FlexFreeze::None) {
      // Keep an item at the bound the first pass froze it at, which an
      // infinite size bounds to
      updatedMainSize = boundAxisWithAutoMin(
          currentLineChild,
          mainAxis,
          direction,
          currentLineChild->getLayout().flexFreeze() == FlexFreeze::AtMaximum
              ? std::numeric_limits<float>::infinity()
              : -std::numeric_limits<float>::infinity(),
          ownerMainDimForChildren,
          itemOwnerMainSize,
          availableInnerWidth,
          ownerHeightForChildren,
          generationCount);
    } else if (
        !startsFrozen && yoga::isDefined(flexLine.layout.remainingFreeSpace) &&
        flexLine.layout.remainingFreeSpace < 0) {
      flexShrinkScaledFactor =
          -currentLineChild->resolveFlexShrink() * childFlexBasis;
      // Is this child able to shrink?
      if (flexShrinkScaledFactor != 0) {
        float childSize = YGUndefined;

        // Use a relative epsilon guard instead of exact equality: after the
        // first pass removes all constrained items,
        // totalFlexShrinkScaledFactors may be near-zero rather than exactly 0
        // due to floating-point cancellation. Dividing by a near-zero value
        // produces a gigantic childSize that overwhelms the min/max clamp.
        // A positive total is always such a residual: with non-negative
        // flexShrink a real total is never positive
        // (https://github.com/react/yoga/issues/2038). A total summed afresh
        // for flex factors that sum below one has no such residual, so only an
        // empty one falls back there.
        const float shrinkFactorMagnitude =
            std::abs(flexLine.layout.totalFlexShrinkScaledFactors);
        if (yoga::isDefined(flexLine.layout.totalFlexShrinkScaledFactors) &&
            ((!keepsFreezes && shrinkFactorMagnitude < 1e-6f) ||
             flexLine.layout.totalFlexShrinkScaledFactors >= 0)) {
          childSize = childFlexBasis + flexShrinkScaledFactor;
        } else {
          childSize = childFlexBasis +
              (flexLine.layout.remainingFreeSpace /
               flexLine.layout.totalFlexShrinkScaledFactors) *
                  flexShrinkScaledFactor;
        }

        updatedMainSize = boundAxisWithAutoMin(
            currentLineChild,
            mainAxis,
            direction,
            childSize,
            ownerMainDimForChildren,
            itemOwnerMainSize,
            availableInnerWidth,
            ownerHeightForChildren,
            generationCount);
      }
    } else if (
        !startsFrozen && yoga::isDefined(flexLine.layout.remainingFreeSpace) &&
        flexLine.layout.remainingFreeSpace > 0) {
      flexGrowFactor = currentLineChild->resolveFlexGrow();

      // Is this child able to grow?
      if (!std::isnan(flexGrowFactor) && flexGrowFactor != 0) {
        updatedMainSize = boundAxisWithAutoMin(
            currentLineChild,
            mainAxis,
            direction,
            childFlexBasis +
                flexLine.layout.remainingFreeSpace /
                    flexLine.layout.totalFlexGrowFactors * flexGrowFactor,
            ownerMainDimForChildren,
            itemOwnerMainSize,
            availableInnerWidth,
            ownerHeightForChildren,
            generationCount);
      }
    }

    deltaFreeSpace += updatedMainSize - childFlexBasis;

    const float marginMain = currentLineChild->style().computeMarginForAxis(
        mainAxis, availableInnerWidth);
    const float marginCross = currentLineChild->style().computeMarginForAxis(
        crossAxis, availableInnerWidth);

    float childCrossSize = YGUndefined;
    float childMainSize = updatedMainSize + marginMain;
    SizingMode childCrossSizingMode;
    SizingMode childMainSizingMode = SizingMode::StretchFit;

    const auto& childStyle = currentLineChild->style();
    const Align alignItem = resolveChildAlignment(node, currentLineChild);
    bool hasDefiniteCrossSize = currentLineChild->hasDefiniteLength(
        dimension(crossAxis), availableInnerCrossDim);
    const FloatOptional aspectRatio = childStyle.aspectRatio();
    const bool respectCrossSize = aspectRatio.isDefined() &&
        !currentLineChild->hasErrata(Errata::FlexAspectRatioOverridesCrossSize);
    // Sizes the cross axis by the ratio, or keeps a cross size that it
    // respects. A transfer that is not a size leaves it to the rules below.
    const auto sizeCrossByAspectRatio = [&]() {
      if ((respectCrossSize ||
           aspectRatioTransferOverflows(
               currentLineChild,
               mainAxis,
               crossAxis,
               direction,
               ownerCrossDimForChildren,
               ownerMainDimForChildren,
               availableInnerWidth)) &&
          resolveCrossSizeBeforeAspectRatio(
              node,
              currentLineChild,
              crossAxis,
              direction,
              ownerCrossDimForChildren,
              availableInnerCrossDim,
              availableInnerWidth,
              marginCross,
              isNodeFlexWrap,
              sizingModeCrossDim,
              childCrossSize,
              childCrossSizingMode)) {
        return true;
      }
      float transferred = YGUndefined;
      if (usesContentBoxAspectRatio(currentLineChild)) [[unlikely]] {
        transferred = transferContentBoxAspectRatio(
            childStyle,
            childMainSize - marginMain,
            dimension(mainAxis),
            direction,
            availableInnerWidth);
      } else {
        transferred = isMainAxisRow
            ? (childMainSize - marginMain) / aspectRatio.unwrap()
            : (childMainSize - marginMain) * aspectRatio.unwrap();
      }
      const float size = boundTransferredSize(
          currentLineChild,
          crossAxis,
          direction,
          transferred,
          marginCross,
          ownerCrossDimForChildren,
          availableInnerWidth);
      if (yoga::isUndefined(size) && yoga::isDefined(transferred)) {
        return false;
      }
      childCrossSize = size;
      childCrossSizingMode = SizingMode::StretchFit;
      return true;
    };
    if (!hasDefiniteCrossSize && childStyle.hasMaxContentSize() &&
        currentLineChild->getProcessedDimension(dimension(crossAxis))
            .isMaxContent()) [[unlikely]] {
      // A `max-content` cross size is the item's content size, which is not
      // stretched (css-sizing-3 §3.2) and is definite once resolved here
      resolveMaxContentCrossSizeOfItem(
          currentLineChild,
          crossAxis,
          childMainSize,
          direction,
          availableInnerWidth,
          ownerHeightForChildren,
          layoutMarkerData,
          depth,
          generationCount,
          childCrossSize,
          childCrossSizingMode);
      flexLine.layout.hasMaxContentCrossSize = true;
      hasDefiniteCrossSize = true;
    } else if (aspectRatio.isDefined() && sizeCrossByAspectRatio()) {
      // The ratio, or a cross size that it respects, sized the cross axis
    } else if (
        !std::isnan(availableInnerCrossDim) && !hasDefiniteCrossSize &&
        sizingModeCrossDim == SizingMode::StretchFit &&
        !(isNodeFlexWrap && mainAxisOverflows) && alignItem == Align::Stretch &&
        !hasAutoMarginOnAxis(node, currentLineChild, crossAxis, direction)) {
      childCrossSize = availableInnerCrossDim;
      childCrossSizingMode = SizingMode::StretchFit;
    } else if (!hasDefiniteCrossSize) {
      childCrossSize = availableInnerCrossDim;
      childCrossSizingMode = yoga::isUndefined(childCrossSize)
          ? SizingMode::MaxContent
          : SizingMode::FitContent;
    } else {
      childCrossSize = currentLineChild
                           ->getResolvedDimension(
                               direction,
                               dimension(crossAxis),
                               ownerCrossDimForChildren,
                               availableInnerWidth)
                           .unwrap() +
          marginCross;
      const bool isLoosePercentageMeasurement =
          currentLineChild->getProcessedDimension(dimension(crossAxis))
              .isPercent() &&
          sizingModeCrossDim != SizingMode::StretchFit;
      childCrossSizingMode =
          yoga::isUndefined(childCrossSize) || isLoosePercentageMeasurement
          ? SizingMode::MaxContent
          : SizingMode::StretchFit;
    }

    constrainMaxSizeForMode(
        currentLineChild,
        direction,
        mainAxis,
        ownerMainDimForChildren,
        availableInnerWidth,
        &childMainSizingMode,
        &childMainSize);
    constrainMaxSizeForMode(
        currentLineChild,
        direction,
        crossAxis,
        ownerCrossDimForChildren,
        availableInnerWidth,
        &childCrossSizingMode,
        &childCrossSize);

    const bool requiresStretchLayout = !hasDefiniteCrossSize &&
        (respectCrossSize ? isAutomaticCrossSize(currentLineChild, crossAxis)
                          : canStretchIndefiniteCrossSize(
                                node, currentLineChild, crossAxis)) &&
        alignItem == Align::Stretch &&
        !hasAutoMarginOnAxis(node, currentLineChild, crossAxis, direction);

    const float childWidth = isMainAxisRow ? childMainSize : childCrossSize;
    const float childHeight = !isMainAxisRow ? childMainSize : childCrossSize;

    const SizingMode childWidthSizingMode =
        isMainAxisRow ? childMainSizingMode : childCrossSizingMode;
    const SizingMode childHeightSizingMode =
        !isMainAxisRow ? childMainSizingMode : childCrossSizingMode;

    // A baseline-aligned item's baseline comes from the positions of its
    // descendants, which only a layout pass sets, and the line's cross size
    // comes from that baseline. Lay the item out even when the node is only
    // measured, if the node is dirty: its own layout pass then follows in this
    // layout and visits the item again. A clean node may never get one, so its
    // items keep the layout, and the baselines, they have.
    const bool needsLayoutForBaseline = node->isDirty() &&
        alignItem == Align::Baseline && !currentLineChild->hasBaselineFunc() &&
        currentLineChild->getLayoutChildCount() != 0;
    const bool isLayoutPass =
        (performLayout && !requiresStretchLayout) || needsLayoutForBaseline;
    // Recursively call the layout algorithm for this child with the updated
    // main size.
    calculateLayoutInternal(
        currentLineChild,
        childWidth,
        childHeight,
        node->getLayout().direction(),
        childWidthSizingMode,
        childHeightSizingMode,
        availableInnerWidth,
        ownerHeightForChildren,
        isLayoutPass,
        isLayoutPass ? LayoutPassReason::kFlexLayout
                     : LayoutPassReason::kFlexMeasure,
        layoutMarkerData,
        depth,
        generationCount);
  }
  return deltaFreeSpace;
}

// It distributes the free space to the flexible items and freezes the items
// whose min and max constraints trigger at those bounds. It returns how far the
// frozen items grew or shrank, which is no longer free for the second pass.
// Flattened: runs for every item of a flexed line
YOGA_FLATTEN
static float distributeFreeSpaceFirstPass(
    yoga::Node* const node,
    FlexLine& flexLine,
    const Direction direction,
    const FlexDirection mainAxis,
    const float itemOwnerWidth,
    const float itemOwnerMainSize,
    const float ownerMainDimForChildren,
    const float availableInnerWidth,
    const float ownerHeightForChildren,
    const uint32_t generationCount,
    const bool useRunningTotals) {
  float deltaFreeSpace = 0;

  // The first pass performs a single distribution of the free space over all
  // of the line's flexible items, so every item's tentative size must be
  // computed against the *original* totals. The totals are still reduced as
  // items get frozen below (so the second pass can redistribute), but those
  // reduced values must not feed back into the fair-share calculation for the
  // remaining items: doing so inflates their tentative size and can freeze
  // items that should still be able to grow/shrink (see
  // https://github.com/react/yoga/issues/2006).
  //
  // Dividing by the running totals is the pre-fix behavior, preserved for
  // existing layouts behind an errata bit that is set on new configs by
  // default.
  const float originalTotalFlexGrowFactors =
      flexLine.layout.totalFlexGrowFactors;
  const float originalTotalFlexShrinkScaledFactors =
      flexLine.layout.totalFlexShrinkScaledFactors;

  const float freeSpace = flexLine.layout.remainingFreeSpace;
  const bool shrinks = freeSpace < 0;
  const bool grows = freeSpace > 0;
  if (!shrinks && !grows) {
    return 0;
  }
  // Scaled shrink factors that sum to zero give no proportions to share a
  // deficit by, though under FlexFromClampedFlexBasis an item with a zero basis
  // starts from its minimum and has a nonzero factor of its own. With the flex
  // factor sum applied, leave such a line to the second pass, which falls back
  // for an empty total.
  const bool skipsEmptyShrinkTotal =
      !node->hasErrata(Errata::FlexFactorSumBelowOneIgnored);

  // The size an item's share of the free space gives it, and that size held
  // within the item's bounds. Empty for an item that does not flex.
  struct FlexedSizes {
    float basis;
    float proposed;
    float bounded;
  };
  const auto flexedSizes = [&](yoga::Node* const child,
                               const float totalFlexGrowFactors,
                               const float totalFlexShrinkScaledFactors)
      -> std::optional<FlexedSizes> {
    const float factor =
        shrinks ? child->resolveFlexShrink() : child->resolveFlexGrow();
    if (yoga::isUndefined(factor) || factor == 0 ||
        startsFrozenWithFlexFactor(
            node,
            child,
            mainAxis,
            direction,
            flexLine,
            itemOwnerMainSize,
            itemOwnerWidth)) {
      return std::nullopt;
    }
    const float childFlexBasis = flexStartSize(
        node,
        child,
        mainAxis,
        direction,
        flexLine,
        itemOwnerMainSize,
        itemOwnerWidth);
    if (shrinks) {
      const float flexShrinkScaledFactor = -factor * childFlexBasis;
      if (yoga::isUndefined(flexShrinkScaledFactor) ||
          flexShrinkScaledFactor == 0 ||
          (skipsEmptyShrinkTotal && totalFlexShrinkScaledFactors == 0)) {
        return std::nullopt;
      }
      const float baseMainSize = childFlexBasis +
          freeSpace / totalFlexShrinkScaledFactors * flexShrinkScaledFactor;
      return FlexedSizes{
          childFlexBasis,
          baseMainSize,
          boundAxisWithAutoMin(
              child,
              mainAxis,
              direction,
              baseMainSize,
              ownerMainDimForChildren,
              itemOwnerMainSize,
              availableInnerWidth,
              ownerHeightForChildren,
              generationCount)};
    }
    const float baseMainSize =
        childFlexBasis + freeSpace / totalFlexGrowFactors * factor;
    return FlexedSizes{
        childFlexBasis,
        baseMainSize,
        boundAxis(
            child,
            mainAxis,
            direction,
            baseMainSize,
            ownerMainDimForChildren,
            availableInnerWidth)};
  };

  // An item that starts from its flex base size can end below its minimum in
  // a line that grows, or above its maximum in one that shrinks, so a line can
  // hold violations of both kinds. Freeze only the kind that the sum of the
  // violations selects, and leave the other to the second pass
  // (css-flexbox-1 §9.7, step 4c and 4d). Under the errata every item starts
  // within its bounds, and every violation is of one kind.
  //
  // With no item that a limit changes at the start, a growing item is stopped
  // by its maximum and a shrinking one by its minimum, but for a few cases,
  // such as the floor of a percentage padding or a negative factor. Such a
  // line freezes that kind without summing, and starts again with the sum if
  // the other kind turns up. The running totals of the errata are not the ones
  // the sum divides by, so with them it always sums.
  const bool startsClamped = node->hasErrata(Errata::FlexFromClampedFlexBasis);
  for (bool assumesOneKind =
           !startsClamped && !useRunningTotals && !flexLine.hasClampedItem;
       ;
       assumesOneKind = false) {
    // 0 freezes every violation
    float totalViolation = 0;
    if (assumesOneKind) {
      totalViolation = grows ? -1.0f : 1.0f;
    } else if (!startsClamped) {
      for (auto currentLineChild : flexLine.itemsInFlow) {
        const auto sizes = flexedSizes(
            currentLineChild,
            originalTotalFlexGrowFactors,
            originalTotalFlexShrinkScaledFactors);
        // Two infinite sizes are equal, and their difference is NaN
        if (sizes.has_value() && yoga::isDefined(sizes->proposed) &&
            yoga::isDefined(sizes->bounded) &&
            sizes->proposed != sizes->bounded) {
          totalViolation += sizes->bounded - sizes->proposed;
        }
      }
      // The spec freezes all items when the total violation is zero
      // (https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths, "Freeze
      // over-flexed items"). The clamped sizes then fill the line exactly, so
      // freeze nothing here and let the second pass clamp each item to its
      // bound.
      if (totalViolation == 0) {
        return 0;
      }
    }

    bool hasOtherKind = false;
    for (auto currentLineChild : flexLine.itemsInFlow) {
      const auto sizes = flexedSizes(
          currentLineChild,
          useRunningTotals ? flexLine.layout.totalFlexGrowFactors
                           : originalTotalFlexGrowFactors,
          useRunningTotals ? flexLine.layout.totalFlexShrinkScaledFactors
                           : originalTotalFlexShrinkScaledFactors);
      // Compare the sizes, not their difference to zero: two infinite sizes are
      // equal, and their difference is NaN
      if (!sizes.has_value() || yoga::isUndefined(sizes->proposed) ||
          yoga::isUndefined(sizes->bounded) ||
          !(sizes->proposed != sizes->bounded)) {
        continue;
      }
      const float violation = sizes->bounded - sizes->proposed;
      if (violation * totalViolation < 0) {
        if (assumesOneKind) {
          hasOtherKind = true;
          break;
        }
        continue;
      }

      // By excluding this item's size and flex factor from remaining, this
      // item's min/max constraints should also trigger in the second pass
      // resulting in the item's size calculation being identical in the
      // first and second passes. Limiting the free space for flex factors that
      // sum below one breaks this, so mark the item for the second pass.
      deltaFreeSpace += sizes->bounded - sizes->basis;
      currentLineChild->getLayout().setFlexFreeze(
          violation > 0 ? FlexFreeze::AtMinimum : FlexFreeze::AtMaximum);
      if (shrinks) {
        flexLine.layout.totalFlexShrinkScaledFactors -=
            (-currentLineChild->resolveFlexShrink() *
             currentLineChild->getLayout().computedFlexBasis.unwrap());
      } else {
        flexLine.layout.totalFlexGrowFactors -=
            currentLineChild->resolveFlexGrow();
      }
    }
    if (!hasOtherKind) {
      break;
    }

    deltaFreeSpace = 0;
    flexLine.layout.totalFlexGrowFactors = originalTotalFlexGrowFactors;
    flexLine.layout.totalFlexShrinkScaledFactors =
        originalTotalFlexShrinkScaledFactors;
    for (auto currentLineChild : flexLine.itemsInFlow) {
      currentLineChild->getLayout().setFlexFreeze(FlexFreeze::None);
    }
  }
  return deltaFreeSpace;
}

// When the flex factors of the items that can still flex sum below one, limit
// the free space to that fraction of the initial free space (css-flexbox-1
// §9.7, "Calculate the remaining free space"). Grow shares then divide by the
// sum rather than by the line's total, which line collection floors to one,
// and shrink shares by the scaled factors of the same items, which a running
// total loses to rounding once a far larger factor leaves it. Returns whether
// such factors sum below one.
static bool limitFreeSpaceToFlexFactorSum(
    const yoga::Node* const node,
    FlexLine& flexLine,
    const float initialFreeSpace,
    const FlexDirection mainAxis,
    const Direction direction,
    const float itemOwnerMainSize,
    const float itemOwnerWidth) {
  const FlexFactorInUse flexFactorInUse = flexLine.layout.flexFactorInUse;
  float sum = 0;
  float scaledSum = 0;
  for (const auto child : flexLine.itemsInFlow) {
    const float flexFactor = flexFactorInUse == FlexFactorInUse::Grow
        ? child->resolveFlexGrow()
        : child->resolveFlexShrink();
    if (flexFactor > 0 && child->getLayout().flexFreeze() == FlexFreeze::None &&
        !startsFrozenWithFlexFactor(
            node,
            child,
            mainAxis,
            direction,
            flexLine,
            itemOwnerMainSize,
            itemOwnerWidth)) {
      sum += flexFactor;
      if (sum >= 1) {
        return false;
      }
      scaledSum -= flexFactor * child->getLayout().computedFlexBasis.unwrap();
    }
  }
  if (sum == 0) {
    return false;
  }
  if (flexFactorInUse == FlexFactorInUse::Grow) {
    flexLine.layout.totalFlexGrowFactors = sum;
  } else {
    flexLine.layout.totalFlexShrinkScaledFactors = scaledSum;
  }
  const float limit = initialFreeSpace * sum;
  if (std::abs(limit) < std::abs(flexLine.layout.remainingFreeSpace)) {
    flexLine.layout.remainingFreeSpace = limit;
  }
  return true;
}

// The second pass divides the free space by the grow factors that the first
// pass left. Once every growing item is frozen, that total is 0 or what
// rounding left of it, and an item without a maximum gets an infinite or a huge
// size. Then freeze items and share the space as the spec does (css-flexbox-1
// §9.7), until no item is violated, and leave the second pass a total and the
// frozen items. Return whether it did.
YOGA_NOINLINE
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
static bool resolveFlexGrowWithoutTotal(
    const yoga::Node* const node,
    FlexLine& flexLine,
    const float initialFreeSpace,
    const bool appliesFlexFactorSum,
    const bool keepsFreezes,
    const FlexDirection mainAxis,
    const Direction direction,
    const float itemOwnerWidth,
    const float itemOwnerMainSize,
    const float ownerMainDimForChildren,
    const float availableInnerWidth,
    const float ownerHeightForChildren,
    const uint32_t generationCount) {
  constexpr float kInfinity = std::numeric_limits<float>::infinity();
  const auto growFactor = [&](const yoga::Node* const child) {
    return startsFrozenWithFlexFactor(
               node,
               child,
               mainAxis,
               direction,
               flexLine,
               itemOwnerMainSize,
               itemOwnerWidth)
        ? 0.0f
        : child->resolveFlexGrow();
  };

  // With a total of 0 or nothing left to flex, only maximums bound the
  // division, which the second pass skips for an item it keeps at its bound
  bool hasUnfrozen = false;
  bool hasUnbounded = false;
  float unfrozenTotal = 0;
  for (const auto child : flexLine.itemsInFlow) {
    const float factor = growFactor(child);
    if (factor != 0) {
      const bool isFrozen = child->getLayout().flexFreeze() != FlexFreeze::None;
      hasUnfrozen |= !isFrozen;
      unfrozenTotal += isFrozen ? 0.0f : factor;
      hasUnbounded |= !(keepsFreezes && isFrozen) &&
          !std::isfinite(boundAxis(
              child,
              mainAxis,
              direction,
              kInfinity,
              ownerMainDimForChildren,
              availableInnerWidth));
    }
  }
  // The total the second pass would divide by is sound where it is the sum of
  // the factors left to flex. Otherwise it is what rounding left of the others
  const float runningTotal = flexLine.layout.totalFlexGrowFactors;
  if (!hasUnbounded ||
      (hasUnfrozen && runningTotal != 0 && runningTotal == unfrozenTotal)) {
    return false;
  }
  for (const auto child : flexLine.itemsInFlow) {
    child->getLayout().setFlexFreeze(FlexFreeze::None);
  }
  const auto basisOf = [&](const yoga::Node* const child) {
    return flexStartSize(
        node,
        child,
        mainAxis,
        direction,
        flexLine,
        itemOwnerMainSize,
        itemOwnerWidth);
  };
  const auto bounded = [&](yoga::Node* const child, const float size) {
    return boundAxisWithAutoMin(
        child,
        mainAxis,
        direction,
        size,
        ownerMainDimForChildren,
        itemOwnerMainSize,
        availableInnerWidth,
        ownerHeightForChildren,
        generationCount);
  };

  float total = 0;
  float freeSpace = 0;
  for (bool froze = true; froze;) {
    total = 0;
    freeSpace = initialFreeSpace;
    for (const auto child : flexLine.itemsInFlow) {
      const float factor = growFactor(child);
      const FlexFreeze freeze = child->getLayout().flexFreeze();
      if (factor != 0 && freeze == FlexFreeze::None) {
        total += factor;
      } else if (factor != 0) {
        freeSpace -=
            bounded(
                child,
                freeze == FlexFreeze::AtMaximum ? kInfinity : -kInfinity) -
            basisOf(child);
      }
    }
    if (appliesFlexFactorSum && total < 1) {
      freeSpace = std::min(freeSpace, initialFreeSpace * total);
    }
    // A line that grows takes no space back from an item
    if (!(total > 0 && freeSpace > 0)) {
      freeSpace = 0;
    } else if (!std::isfinite(freeSpace / total)) {
      // Factors near 0 count as the line counted them, floored to 1
      total = 1;
    }

    const auto proposedSize = [&](const yoga::Node* const child,
                                  const float factor) {
      return freeSpace == 0 ? basisOf(child)
                            : basisOf(child) + freeSpace / total * factor;
    };
    float totalViolation = 0;
    for (const auto child : flexLine.itemsInFlow) {
      const float factor = growFactor(child);
      if (factor != 0 && child->getLayout().flexFreeze() == FlexFreeze::None) {
        const float proposed = proposedSize(child, factor);
        const float size = bounded(child, proposed);
        if (proposed != size) {
          totalViolation += size - proposed;
        }
      }
    }
    froze = false;
    for (const auto child : flexLine.itemsInFlow) {
      const float factor = growFactor(child);
      if (factor != 0 && child->getLayout().flexFreeze() == FlexFreeze::None) {
        const float proposed = proposedSize(child, factor);
        const float size = bounded(child, proposed);
        const float violation = size - proposed;
        // A total violation of 0 selects every violation
        if (proposed != size && !(violation * totalViolation < 0)) {
          child->getLayout().setFlexFreeze(
              violation > 0 ? FlexFreeze::AtMinimum : FlexFreeze::AtMaximum);
          froze = true;
        }
      }
    }
  }

  flexLine.layout.totalFlexGrowFactors = total;
  flexLine.layout.remainingFreeSpace = freeSpace;
  return true;
}

// Whether an item of the line has a grow factor, whatever the line's total
static bool hasGrowingItem(const FlexLine& flexLine) {
  // A plain loop: std::any_of unrolls into the caller
  for (const auto child : flexLine.itemsInFlow) {
    if (child->resolveFlexGrow() != 0) {
      return true;
    }
  }
  return false;
}

// Do two passes over the flex items to figure out how to distribute the
// remaining space.
//
// The first pass finds the items whose min/max constraints trigger, freezes
// them at those sizes, and excludes those sizes from the remaining space.
//
// The second pass sets the size of each flexible item. It distributes the
// remaining space amongst the items whose min/max constraints didn't trigger in
// the first pass. For the other items, it sets their sizes by forcing their
// min/max constraints to trigger again, or, after the free space was limited
// for flex factors that sum below one, keeps them at the bounds the first pass
// recorded.
//
// This two pass approach for resolving min/max constraints deviates from the
// spec. The spec
// (https://www.w3.org/TR/CSS-flexbox-1/#resolve-flexible-lengths) describes a
// process that needs to be repeated a variable number of times. The algorithm
// implemented here won't handle all cases but it was simpler to implement and
// it mitigates performance concerns because we know exactly how many passes
// it'll do.
//
// At the end of this function the child nodes would have the proper size
// assigned to them.
//
static void resolveFlexibleLength(
    yoga::Node* const node,
    FlexLine& flexLine,
    const FlexDirection mainAxis,
    const FlexDirection crossAxis,
    const Direction direction,
    const float itemOwnerWidth,
    const float itemOwnerMainSize,
    const float availableInnerCrossDim,
    const float ownerMainDimForChildren,
    const float availableInnerWidth,
    const float ownerHeightForChildren,
    const bool mainAxisOverflows,
    const SizingMode sizingModeCrossDim,
    const bool performLayout,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount) {
  const float originalFreeSpace = flexLine.layout.remainingFreeSpace;
  const float originalTotalFlexGrowFactors =
      flexLine.layout.totalFlexGrowFactors;

  // CSS Flexbox §4.5: `boundAxisWithAutoMin` computes each item's automatic
  // minimum main size the first time the item flexes on this line. With the
  // feature off, the floor starts out resolved as Undefined and the helper
  // reduces to `boundAxis`.
  const bool autoMinResolved =
      node->hasErrata(Errata::MinSizeUndefinedInsteadOfAuto);
  for (auto currentLineChild : flexLine.itemsInFlow) {
    LayoutResults& childLayout = currentLineChild->getLayout();
    childLayout.computedAutoMinMainSize = FloatOptional{};
    childLayout.setComputedAutoMinMainSizeResolved(autoMinResolved);
    childLayout.setFlexFreeze(FlexFreeze::None);
  }

  const bool appliesFlexFactorSum =
      !node->hasErrata(Errata::FlexFactorSumBelowOneIgnored) &&
      flexLine.layout.flexFactorInUse != FlexFactorInUse::None;
  // Whether the totals were summed afresh and the second pass keeps the items
  // frozen before it at their bounds
  bool keepsFreezes = false;
  if (appliesFlexFactorSum &&
      limitFreeSpaceToFlexFactorSum(
          node,
          flexLine,
          originalFreeSpace,
          mainAxis,
          direction,
          itemOwnerMainSize,
          itemOwnerWidth)) {
    keepsFreezes = true;
  }

  // First pass: detect the flex items whose min/max constraints trigger. With
  // the flex factor sum applied, it divides against one snapshot of the totals:
  // running totals can freeze an item too early, or leave one free that the
  // pass froze, and a second pass limited by the sum keeps those freezes.
  const bool useRunningTotals =
      node->hasErrata(Errata::FlexFirstPassUsesRunningTotals) &&
      !appliesFlexFactorSum;
  // Most lists have free space and no grow factor total. Where no item has a
  // factor either, the pass would freeze nothing
  const bool hasNoGrowTotal = originalTotalFlexGrowFactors == 0;
  const bool skipsFirstPass =
      originalFreeSpace > 0 && hasNoGrowTotal && !hasGrowingItem(flexLine);
  const float frozenItemsFlex = skipsFirstPass
      ? 0.0f
      : distributeFreeSpaceFirstPass(
            node,
            flexLine,
            direction,
            mainAxis,
            itemOwnerWidth,
            itemOwnerMainSize,
            ownerMainDimForChildren,
            availableInnerWidth,
            ownerHeightForChildren,
            generationCount,
            useRunningTotals);
  flexLine.layout.remainingFreeSpace = originalFreeSpace - frozenItemsFlex;

  // Limit the free space again for the items that the first pass left to flex.
  // The second pass then keeps the items that the first pass froze at their
  // bounds, which a limited free space need not take them to again.
  if (appliesFlexFactorSum &&
      limitFreeSpaceToFlexFactorSum(
          node,
          flexLine,
          originalFreeSpace,
          mainAxis,
          direction,
          itemOwnerMainSize,
          itemOwnerWidth)) {
    keepsFreezes = true;
  }

  // A line ends without the grow factor total of its items only where the first
  // pass froze some, or where it came without one: negative factors cancel, or
  // the items with a factor start frozen. Then the total never equals `kept`
  const float kept = hasNoGrowTotal && !skipsFirstPass
      ? std::numeric_limits<float>::quiet_NaN()
      : originalTotalFlexGrowFactors;
  if (flexLine.layout.totalFlexGrowFactors != kept) [[unlikely]] {
    // If the single distribution of the first pass froze every growing item,
    // no grow factor is left for the second pass to divide the free space by,
    // and an item with no maximum would get an infinite size. Repeat the first
    // pass's distribution instead, which gives each item the size it was frozen
    // at.
    if (originalTotalFlexGrowFactors != 0 &&
        flexLine.layout.totalFlexGrowFactors == 0 && !useRunningTotals) {
      flexLine.layout.remainingFreeSpace = originalFreeSpace;
      flexLine.layout.totalFlexGrowFactors = originalTotalFlexGrowFactors;
    }

    // A total no larger than what rounding can leave of the line's may be none
    if (flexLine.layout.remainingFreeSpace > 0 &&
        (flexLine.layout.totalFlexGrowFactors == 0 ||
         std::abs(flexLine.layout.totalFlexGrowFactors) <=
             std::abs(originalTotalFlexGrowFactors) *
                 std::numeric_limits<float>::epsilon() *
                 static_cast<float>(flexLine.itemsInFlow.size())) &&
        resolveFlexGrowWithoutTotal(
            node,
            flexLine,
            originalFreeSpace,
            appliesFlexFactorSum,
            keepsFreezes,
            mainAxis,
            direction,
            itemOwnerWidth,
            itemOwnerMainSize,
            ownerMainDimForChildren,
            availableInnerWidth,
            ownerHeightForChildren,
            generationCount)) {
      keepsFreezes = true;
    }
  }

  // Second pass: resolve the sizes of the flexible items
  const float distributedFreeSpace = distributeFreeSpaceSecondPass(
      flexLine,
      node,
      mainAxis,
      crossAxis,
      direction,
      itemOwnerWidth,
      itemOwnerMainSize,
      availableInnerCrossDim,
      ownerMainDimForChildren,
      availableInnerWidth,
      ownerHeightForChildren,
      mainAxisOverflows,
      sizingModeCrossDim,
      performLayout,
      layoutMarkerData,
      depth,
      generationCount,
      keepsFreezes);

  flexLine.layout.remainingFreeSpace = originalFreeSpace - distributedFreeSpace;
}

// Flattened: runs for every flex line
YOGA_FLATTEN
static void justifyMainAxis(
    yoga::Node* const node,
    FlexLine& flexLine,
    const FlexDirection mainAxis,
    const FlexDirection crossAxis,
    const Direction direction,
    const SizingMode sizingModeMainDim,
    const SizingMode sizingModeCrossDim,
    const float mainAxisOwnerSize,
    const float ownerWidth,
    const float availableInnerMainDim,
    const float availableInnerCrossDim,
    const float availableInnerWidth,
    const float itemOwnerMainSize,
    const float itemOwnerWidth,
    const bool performLayout,
    const bool isNodeBaselineLayout) {
  const auto& style = node->style();

  const float leadingPaddingAndBorderMain =
      node->style().computeFlexStartPaddingAndBorder(
          mainAxis, direction, ownerWidth);
  const float trailingPaddingAndBorderMain =
      node->style().computeFlexEndPaddingAndBorder(
          mainAxis, direction, ownerWidth);

  const float gap =
      node->style().computeGapForAxis(mainAxis, availableInnerMainDim);
  // If we are using "at most" rules in the main axis, make sure that
  // remainingFreeSpace is 0 when min main dimension is not given
  if (sizingModeMainDim == SizingMode::FitContent &&
      flexLine.layout.remainingFreeSpace > 0) {
    if (style.minDimension(dimension(mainAxis)).isDefined() &&
        style
            .resolvedMinDimension(
                direction, dimension(mainAxis), mainAxisOwnerSize, ownerWidth)
            .isDefined()) {
      // This condition makes sure that if the size of main dimension(after
      // considering child nodes main dim, leading and trailing padding etc)
      // falls below min dimension, then the remainingFreeSpace is reassigned
      // considering the min dimension

      // `minAvailableMainDim` denotes minimum available space in which child
      // can be laid out, it will exclude space consumed by padding and border.
      const float minAvailableMainDim =
          style
              .resolvedMinDimension(
                  direction, dimension(mainAxis), mainAxisOwnerSize, ownerWidth)
              .unwrap() -
          leadingPaddingAndBorderMain - trailingPaddingAndBorderMain;
      const float occupiedSpaceByChildNodes =
          availableInnerMainDim - flexLine.layout.remainingFreeSpace;
      flexLine.layout.remainingFreeSpace = yoga::maxOrDefined(
          0.0f, minAvailableMainDim - occupiedSpaceByChildNodes);
    } else {
      flexLine.layout.remainingFreeSpace = 0;
    }
  }

  // In order to position the elements in the main axis, we have two controls.
  // The space between the beginning and the first element and the space between
  // each two elements.
  float leadingMainDim = 0;
  float betweenMainDim = gap;
  const Justify justifyContent = flexLine.layout.remainingFreeSpace >= 0
      ? node->style().justifyContent()
      : fallbackAlignment(node->style().justifyContent());

  if (flexLine.numberOfAutoMargins == 0) {
    switch (justifyContent) {
      case Justify::Center:
        leadingMainDim = flexLine.layout.remainingFreeSpace / 2;
        break;
      case Justify::FlexEnd:
        leadingMainDim = flexLine.layout.remainingFreeSpace;
        break;
      case Justify::SpaceBetween:
        if (flexLine.itemsInFlow.size() > 1) {
          betweenMainDim += flexLine.layout.remainingFreeSpace /
              static_cast<float>(flexLine.itemsInFlow.size() - 1);
        }
        break;
      case Justify::SpaceEvenly:
        // Space is distributed evenly across all elements
        leadingMainDim = flexLine.layout.remainingFreeSpace /
            static_cast<float>(flexLine.itemsInFlow.size() + 1);
        betweenMainDim += leadingMainDim;
        break;
      case Justify::SpaceAround:
        // Space on the edges is half of the space between elements. Without
        // items in flow there is no space to distribute.
        if (!flexLine.itemsInFlow.empty()) {
          leadingMainDim = 0.5f * flexLine.layout.remainingFreeSpace /
              static_cast<float>(flexLine.itemsInFlow.size());
          betweenMainDim += leadingMainDim * 2;
        }
        break;
      default:
        break;
    }
  }

  flexLine.layout.mainDim = leadingPaddingAndBorderMain + leadingMainDim;
  flexLine.layout.crossDim = 0;

  float maxAscentForCurrentLine = 0;
  float maxDescentForCurrentLine = 0;
  // Classic's legacy count can miss a margin that this loop sees, so a positive
  // count also guards the division
  const bool fillsAutoMargins = flexLine.numberOfAutoMargins > 0 &&
      flexLine.layout.remainingFreeSpace > 0.0f;
  for (auto child : flexLine.itemsInFlow) {
    const LayoutResults& childLayout = child->getLayout();
    if (fillsAutoMargins &&
        child->style().flexStartMarginIsAuto(
            mainAxis, resolveAutoMarginDirection(node, child, direction))) {
      flexLine.layout.mainDim += flexLine.layout.remainingFreeSpace /
          static_cast<float>(flexLine.numberOfAutoMargins);
    }

    if (performLayout) {
      child->setLayoutPosition(
          childLayout.position(flexStartEdge(mainAxis)) +
              flexLine.layout.mainDim,
          flexStartEdge(mainAxis));
    }

    if (child != flexLine.itemsInFlow.back()) {
      flexLine.layout.mainDim += betweenMainDim;
    }

    if (fillsAutoMargins &&
        child->style().flexEndMarginIsAuto(
            mainAxis, resolveAutoMarginDirection(node, child, direction))) {
      flexLine.layout.mainDim += flexLine.layout.remainingFreeSpace /
          static_cast<float>(flexLine.numberOfAutoMargins);
    }
    bool canSkipFlex =
        !performLayout && sizingModeCrossDim == SizingMode::StretchFit;
    if (canSkipFlex) {
      // If we skipped the flex step, then we can't rely on the measuredDims
      // because they weren't computed. This means we can't call
      // dimensionWithMargin.
      flexLine.layout.mainDim +=
          child->style().computeMarginForAxis(mainAxis, availableInnerWidth) +
          boundAxisWithinMinAndMax(
              child,
              direction,
              mainAxis,
              childLayout.computedFlexBasis,
              itemOwnerMainSize,
              itemOwnerWidth)
              .unwrap();
      flexLine.layout.crossDim = availableInnerCrossDim;
    } else {
      // The main dimension is the sum of all the elements dimension plus
      // the spacing.
      flexLine.layout.mainDim +=
          child->dimensionWithMargin(mainAxis, availableInnerWidth);

      if (isNodeBaselineLayout &&
          resolveChildAlignment(node, child) == Align::Baseline) {
        // If the child is baseline aligned then the cross dimension is
        // calculated by adding maxAscent and maxDescent from the baseline.
        const float ascent = calculateBaseline(child) +
            child->style().computeFlexStartMargin(
                FlexDirection::Column, direction, availableInnerWidth);
        const float descent =
            child->getLayout().measuredDimension(Dimension::Height) +
            child->style().computeMarginForAxis(
                FlexDirection::Column, availableInnerWidth) -
            ascent;

        maxAscentForCurrentLine =
            yoga::maxOrDefined(maxAscentForCurrentLine, ascent);
        maxDescentForCurrentLine =
            yoga::maxOrDefined(maxDescentForCurrentLine, descent);
      } else {
        // The cross dimension is the max of the elements dimension since
        // there can only be one element in that cross dimension in the case
        // when the item is not baseline aligned
        flexLine.layout.crossDim = yoga::maxOrDefined(
            flexLine.layout.crossDim,
            child->dimensionWithMargin(crossAxis, availableInnerWidth));
      }
    }
  }
  flexLine.layout.mainDim += trailingPaddingAndBorderMain;

  if (isNodeBaselineLayout) {
    // The line fits both its baseline-aligned items, placed on their shared
    // baseline, and its largest other item (css-flexbox-1 §9.4, step 8).
    flexLine.layout.crossDim = yoga::maxOrDefined(
        flexLine.layout.crossDim,
        maxAscentForCurrentLine + maxDescentForCurrentLine);
  }
}

//
// Update the space a line can fill. Return whether the line sizes itself from
// its content when distributing free space.
template <bool useRowContributions>
// Flattened: runs for every flex line
YOGA_FLATTEN static bool sizeFlexLine(
    yoga::Node* node,
    Direction direction,
    FlexDirection mainAxis,
    float mainAxisOwnerSize,
    float ownerWidth,
    float paddingAndBorderAxisMain,
    SizingMode sizingModeMainDim,
    float contentMainDim,
    float totalFlexGrowFactors,
    float& availableInnerMainDim,
    Direction ownerDirection,
    float ownerHeight,
    float availableInnerWidth,
    uint32_t generationCount) {
  if (sizingModeMainDim == SizingMode::StretchFit) {
    return false;
  }
  const auto& style = node->style();
  const Dimension mainDimension = dimension(mainAxis);
  const float minInnerMainDim =
      style
          .resolvedMinDimension(
              direction, mainDimension, mainAxisOwnerSize, ownerWidth)
          .unwrap() -
      paddingAndBorderAxisMain;
  const float maxInnerMainDim =
      usedMaxDimension(
          node, direction, mainDimension, mainAxisOwnerSize, ownerWidth)
          .unwrap() -
      paddingAndBorderAxisMain;

  if (yoga::isDefined(minInnerMainDim) && contentMainDim < minInnerMainDim) {
    availableInnerMainDim = minInnerMainDim;
    return false;
  }
  if (yoga::isDefined(maxInnerMainDim) && contentMainDim > maxInnerMainDim) {
    availableInnerMainDim = maxInnerMainDim;
    return false;
  }
  if (node->hasErrata(Errata::StretchFlexBasis)) {
    return false;
  }
  if (isRow(mainAxis) && sizingModeMainDim == SizingMode::FitContent &&
      contentMainDim > availableInnerMainDim &&
      !node->hasErrata(Errata::FitContentRowKeepsMaxContentWidth)) {
    // A row sized to fit content that is wider than the space available
    // is as wide as that space, or as its min-content width if that is
    // larger, and its items shrink to fit (css-sizing-3 §2.1). A column
    // keeps its content's height, as it does in browsers.
    float minContentInnerWidth = YGUndefined;
    if constexpr (useRowContributions) {
      minContentInnerWidth = computeMinContentInnerWidthOfFlexedRow(
          node,
          mainAxis,
          direction,
          ownerHeight,
          availableInnerWidth,
          generationCount);
    }
    if (yoga::isUndefined(minContentInnerWidth)) {
      minContentInnerWidth = computeMinContentMainSize(
                                 node,
                                 mainAxis,
                                 ownerDirection,
                                 ownerWidth,
                                 ownerHeight,
                                 generationCount)
                                 .size -
          paddingAndBorderAxisMain;
    }
    availableInnerMainDim =
        yoga::maxOrDefined(availableInnerMainDim, minContentInnerWidth);
    return false;
  }
  if (totalFlexGrowFactors == 0 || node->resolveFlexGrow() == 0) {
    // A line with no growing items or a container that cannot grow uses its
    // content size
    availableInnerMainDim = contentMainDim;
  }
  return true;
}

// Out of line: a flattened caller does not take in the content sizing
YOGA_NOINLINE
static float contentSizedRowWidth(
    yoga::Node* node,
    Direction direction,
    Direction ownerDirection,
    FlexDirection mainAxis,
    SizingMode widthSizingMode,
    float ownerWidth,
    float ownerHeight,
    float itemOwnerMainSize,
    float itemOwnerWidth,
    float availableInnerWidth,
    float paddingAndBorderAxisMain,
    float marginAxisRow,
    bool isNodeFlexWrap,
    uint32_t generationCount) {
  auto sizingModeMainDim = widthSizingMode;
  auto availableInnerMainDim = availableInnerWidth;
  const float contentMainDimOfWrappingRow = isNodeFlexWrap
      ? wrappingRowContentWidth(
            node,
            mainAxis,
            direction,
            itemOwnerMainSize,
            itemOwnerWidth,
            availableInnerWidth,
            availableInnerMainDim)
      : YGUndefined;
  if (isNodeFlexWrap) {
    // The width above reads every item, the flex line below only the first ones
    recordItemOwnerReads(node, mainAxis);
  }
  if (isNodeFlexWrap && sizingModeMainDim == SizingMode::FitContent &&
      contentMainDimOfWrappingRow > availableInnerMainDim) {
    sizingModeMainDim = SizingMode::StretchFit;
  }
  const OrderedChildren children{node};
  auto first = children.begin();
  FlexLineItems lineItems{node->getLayoutChildCount()};
  const auto flexLine = calculateFlexLine(
      node,
      ownerDirection,
      itemOwnerWidth,
      itemOwnerMainSize,
      availableInnerWidth,
      availableInnerMainDim,
      first,
      children.end(),
      0,
      lineItems);
  const float contentMainDim = yoga::isDefined(contentMainDimOfWrappingRow)
      ? contentMainDimOfWrappingRow
      : flexLine.sizeConsumed;
  const bool sizeBasedOnContent = sizeFlexLine<true>(
      node,
      direction,
      mainAxis,
      ownerWidth,
      ownerWidth,
      paddingAndBorderAxisMain,
      sizingModeMainDim,
      contentMainDim,
      flexLine.layout.totalFlexGrowFactors,
      availableInnerMainDim,
      ownerDirection,
      ownerHeight,
      availableInnerWidth,
      generationCount);
  // Flex from the item bases at the exact width their contributions give the
  // row (css-flexbox-1 §9.7)
  float innerWidth = contentMainDim;
  if (!sizeBasedOnContent && yoga::isDefined(availableInnerMainDim)) {
    innerWidth = availableInnerMainDim;
  }
  if (node->style().overflow() == Overflow::Scroll) {
    // A scroll container is no wider than the inner width found above,
    // which the last step of the layout caps it at
    innerWidth = yoga::minOrDefined(innerWidth, availableInnerMainDim);
  }
  if (isNodeFlexWrap && widthSizingMode == SizingMode::FitContent) {
    // A wrapping row is no narrower than its min-content width, the width
    // of its widest item, as in browsers
    innerWidth = yoga::maxOrDefined(
        innerWidth,
        computeMinContentMainSize(
            node,
            mainAxis,
            ownerDirection,
            ownerWidth,
            ownerHeight,
            generationCount)
                .size -
            paddingAndBorderAxisMain);
  }
  return innerWidth + paddingAndBorderAxisMain + marginAxisRow;
}

// This is the main routine that implements a subset of the flexbox layout
// algorithm described in the W3C CSS documentation:
// https://www.w3.org/TR/CSS3-flexbox/.
//
// Limitations of this algorithm, compared to the full standard:
//  * Display property is always assumed to be 'flex' except for Text nodes,
//    which are assumed to be 'inline-flex'.
//  * The 'zIndex' property (or any form of z ordering) is not supported. Nodes
//    are stacked in document order.
//  * The 'order' property is not supported. The order of flex items is always
//    defined by document order.
//  * The 'visibility' property is always assumed to be 'visible'. Values of
//    'collapse' and 'hidden' are not supported.
//  * There is no support for forced breaks.
//  * It does not support vertical inline directions (top-to-bottom or
//    bottom-to-top text).
//
// Deviations from standard:
//  * Section 4.5 of the spec indicates that all flex items have a default
//    minimum main size. For text blocks, for example, this is the width of the
//    widest word. Calculating the minimum width is expensive, so we forego it
//    and assume a default minimum main size of 0.
//  * Min/Max sizes in the main axis are not honored when resolving flexible
//    lengths.
//  * The spec indicates that the default value for 'flexDirection' is 'row',
//    but the algorithm below assumes a default of 'column'.
//
// Input parameters:
//    - node: current node to be sized and laid out
//    - availableWidth & availableHeight: available size to be used for sizing
//      the node or YGUndefined if the size is not available; interpretation
//      depends on layout flags
//    - ownerDirection: the inline (text) direction within the owner
//      (left-to-right or right-to-left)
//    - widthSizingMode: indicates the sizing rules for the width (see below
//      for explanation)
//    - heightSizingMode: indicates the sizing rules for the height (see below
//      for explanation)
//    - performLayout: specifies whether the caller is interested in just the
//      dimensions of the node or it requires the entire node and its subtree to
//      be laid out (with final positions)
//
// Details:
//    This routine is called recursively to lay out subtrees of flexbox
//    elements. It uses the information in node.style, which is treated as a
//    read-only input. It is responsible for setting the layout.direction and
//    layout.measuredDimensions fields for the input node as well as the
//    layout.position and layout.lineIndex fields for its child nodes. The
//    layout.measuredDimensions field includes any border or padding for the
//    node but does not include margins.
//
//    When calling calculateLayoutImpl and calculateLayoutInternal, if the
//    caller passes an available size of undefined then it must also pass a
//    measure mode of SizingMode::MaxContent in that dimension.
//
std::optional<float> calculateLayoutImpl(
    yoga::Node* const node,
    const float availableWidth,
    const float availableHeight,
    const Direction ownerDirection,
    const SizingMode widthSizingMode,
    const SizingMode heightSizingMode,
    const float ownerWidth,
    const float ownerHeight,
    const bool hasDefiniteHeight,
    const bool performLayout,
    const LayoutPassReason reason,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount) {
  yoga::assertFatalWithNode(
      node,
      yoga::isUndefined(availableWidth)
          ? widthSizingMode == SizingMode::MaxContent
          : true,
      "availableWidth is indefinite so widthSizingMode must be "
      "SizingMode::MaxContent");
  yoga::assertFatalWithNode(
      node,
      yoga::isUndefined(availableHeight)
          ? heightSizingMode == SizingMode::MaxContent
          : true,
      "availableHeight is indefinite so heightSizingMode must be "
      "SizingMode::MaxContent");

  (performLayout ? layoutMarkerData.layouts : layoutMarkerData.measures) += 1;

  // Set the resolved resolution in the node's layout.
  const Direction direction = node->resolveDirection(ownerDirection);
  node->setLayoutDirection(direction);
  // Only the passes that place the node's content write the flag, so that it
  // goes with the boxes. A measured leaf has no content that can overflow, and
  // its layout can be answered by a measurement, which no visit follows
  if (performLayout || node->hasMeasureFunc()) {
    // Inline: every leaf comes through here
    node->getLayout().setHadOverflow(false);
  }

  const auto [marginAxisRow, marginAxisColumn] =
      setLayoutEdges(node, direction, ownerWidth);

  if (node->hasMeasureFunc()) {
    measureNodeWithMeasureFunc(
        node,
        direction,
        availableWidth - marginAxisRow,
        availableHeight - marginAxisColumn,
        widthSizingMode,
        heightSizingMode,
        ownerWidth,
        ownerHeight,
        layoutMarkerData,
        reason);

    // Clean and update all display: contents nodes with a direct path to the
    // current node as they will not be traversed
    cleanupContentsNodesRecursively(node, performLayout);
    return std::nullopt;
  }

  const auto childCount = node->getLayoutChildCount();
  // A grid or grid lanes container without children still has the size of its
  // tracks
  if (childCount == 0 && !isGridContainer(node)) {
    measureNodeWithoutChildren(
        node,
        direction,
        availableWidth - marginAxisRow,
        availableHeight - marginAxisColumn,
        widthSizingMode,
        heightSizingMode,
        ownerWidth,
        ownerHeight);

    // Clean and update all display: contents nodes with a direct path to the
    // current node as they will not be traversed
    cleanupContentsNodesRecursively(node, performLayout);
    return std::nullopt;
  }

  // If we're not being asked to perform a full layout we can skip the algorithm
  // if we already know the size
  if (!performLayout &&
      measureNodeWithFixedSize(
          node,
          direction,
          availableWidth - marginAxisRow,
          availableHeight - marginAxisColumn,
          widthSizingMode,
          heightSizingMode,
          ownerWidth,
          ownerHeight)) {
    // Clean and update all display: contents nodes with a direct path to the
    // current node as they will not be traversed
    cleanupContentsNodesRecursively(node, /* didPerformLayout */ false);
    return std::nullopt;
  }

  // At this point we know we're going to perform work. Ensure that each child
  // has a mutable copy.
  node->cloneChildrenIfNeeded();
  // The copies count a shared child that had become display: contents. Start
  // again if the number of layout children taken above was wrong for that
  if (node->hasContentsChildren() && node->getLayoutChildCount() != childCount)
      [[unlikely]] {
    return calculateLayoutImpl(
        node,
        availableWidth,
        availableHeight,
        ownerDirection,
        widthSizingMode,
        heightSizingMode,
        ownerWidth,
        ownerHeight,
        hasDefiniteHeight,
        performLayout,
        reason,
        layoutMarkerData,
        depth,
        generationCount);
  }
  // Clean and update all display: contents nodes with a direct path to the
  // current node as they will not be traversed
  cleanupContentsNodesRecursively(node, performLayout);

  if (node->style().display() == Display::GridLanes && isGridContainer(node)) {
    calculateGridLanesLayoutInternal(
        node,
        availableWidth,
        availableHeight,
        ownerDirection,
        widthSizingMode,
        heightSizingMode,
        ownerWidth,
        ownerHeight,
        performLayout,
        layoutMarkerData,
        depth,
        generationCount);
    return std::nullopt;
  }

  if (node->style().display() == Display::Grid) {
    calculateGridLayoutInternal(
        node,
        availableWidth,
        availableHeight,
        ownerDirection,
        widthSizingMode,
        heightSizingMode,
        ownerWidth,
        ownerHeight,
        performLayout,
        reason,
        layoutMarkerData,
        depth,
        generationCount);
    return std::nullopt;
  }

  // STEP 1: CALCULATE VALUES FOR REMAINDER OF ALGORITHM
  const FlexDirection mainAxis =
      resolveDirection(node->style().flexDirection(), direction);
  const FlexDirection crossAxis = resolveCrossDirection(mainAxis, direction);
  const bool isMainAxisRow = isRow(mainAxis);
  const bool isNodeFlexWrap = node->style().flexWrap() != Wrap::NoWrap;

  const float mainAxisOwnerSize = isMainAxisRow ? ownerWidth : ownerHeight;
  const float crossAxisOwnerSize = isMainAxisRow ? ownerHeight : ownerWidth;

  const float paddingAndBorderAxisMain =
      paddingAndBorderForAxis(node, mainAxis, direction, ownerWidth);
  const float leadingPaddingAndBorderCross =
      node->style().computeFlexStartPaddingAndBorder(
          crossAxis, direction, ownerWidth);
  const float paddingAndBorderAxisCross = leadingPaddingAndBorderCross +
      node->style().computeFlexEndPaddingAndBorder(
          crossAxis, direction, ownerWidth);

  SizingMode sizingModeMainDim =
      isMainAxisRow ? widthSizingMode : heightSizingMode;
  SizingMode sizingModeCrossDim =
      isMainAxisRow ? heightSizingMode : widthSizingMode;

  const float paddingAndBorderAxisRow =
      isMainAxisRow ? paddingAndBorderAxisMain : paddingAndBorderAxisCross;
  const float paddingAndBorderAxisColumn =
      isMainAxisRow ? paddingAndBorderAxisCross : paddingAndBorderAxisMain;

  // STEP 2: DETERMINE AVAILABLE SIZE IN MAIN AND CROSS DIRECTIONS

  float availableInnerWidth = calculateAvailableInnerDimension(
      node,
      direction,
      Dimension::Width,
      availableWidth - marginAxisRow,
      paddingAndBorderAxisRow,
      ownerWidth,
      ownerWidth);
  float availableInnerHeight = calculateAvailableInnerDimension(
      node,
      direction,
      Dimension::Height,
      availableHeight - marginAxisColumn,
      paddingAndBorderAxisColumn,
      ownerHeight,
      ownerWidth);

  float availableInnerMainDim =
      isMainAxisRow ? availableInnerWidth : availableInnerHeight;
  const float availableInnerCrossDim =
      isMainAxisRow ? availableInnerHeight : availableInnerWidth;

  // The height the children's percentages resolve against. Against an
  // indefinite height, a percentage height behaves as `auto` (CSS 2.1 §10.5).
  const float ownerHeightForChildren =
      hasDefiniteHeight ? availableInnerHeight : YGUndefined;
  const float ownerCrossDimForChildren =
      isMainAxisRow ? ownerHeightForChildren : availableInnerWidth;

  // The sizes that the percentages in an item's minimum and maximum main sizes
  // resolve against: the ones its own layout resolves them against. These are
  // not availableInnerMainDim, which becomes the size to fill with the items
  // when the node is sized by its content.
  float itemOwnerMainSize =
      isMainAxisRow ? availableInnerWidth : ownerHeightForChildren;
  float itemOwnerWidth = availableInnerWidth;
  const bool useLegacyItemOwnerSize =
      node->hasErrata(Errata::FlexItemPercentMinMaxAgainstContainerOwner);
  if (useLegacyItemOwnerSize) {
    itemOwnerMainSize = mainAxisOwnerSize;
    itemOwnerWidth = ownerWidth;
  }

  // STEP 3: DETERMINE FLEX BASIS FOR EACH ITEM

  // Check the row config after cloning because a clone callback can change it.
  // With the errata MaxDimensionOverridesMinDimension, a row or an item whose
  // minimum width is above its maximum width keeps the items' flex bases. So
  // does a row with a display: contents child, whose min-content width Yoga
  // does not find from its flattened items.
  const bool canTakeRowContributions = node->getConfig()->useWebFlexBasis() &&
      isMainAxisRow && sizingModeMainDim != SizingMode::StretchFit &&
      !node->holdsContentsChild() &&
      !hasConflictingWidthBounds(node, direction, ownerWidth);
  const auto computeBases = [&](auto& compute) {
    return compute(
        node,
        availableInnerWidth,
        availableInnerHeight,
        availableInnerWidth,
        ownerHeightForChildren,
        widthSizingMode,
        heightSizingMode,
        direction,
        mainAxis,
        performLayout,
        layoutMarkerData,
        depth,
        generationCount);
  };
  float totalMainDim;
  if (canTakeRowContributions) {
    const auto bases = computeBases(computeContentSizedRowFlexBases);
    if (bases.hasRowContribution) {
      return contentSizedRowWidth(
          node,
          direction,
          ownerDirection,
          mainAxis,
          widthSizingMode,
          ownerWidth,
          ownerHeight,
          itemOwnerMainSize,
          itemOwnerWidth,
          availableInnerWidth,
          paddingAndBorderAxisMain,
          marginAxisRow,
          isNodeFlexWrap,
          generationCount);
    }
    totalMainDim = bases.totalOuterFlexBasis;
  } else {
    totalMainDim =
        computeBases(computeFlexBasisForChildren<false>).totalOuterFlexBasis;
  }

  if (childCount > 1) {
    totalMainDim +=
        node->style().computeGapForAxis(mainAxis, availableInnerMainDim) *
        static_cast<float>(childCount - 1);
  }

  const bool mainAxisOverflows =
      (sizingModeMainDim != SizingMode::MaxContent) &&
      totalMainDim > availableInnerMainDim;

  if (isNodeFlexWrap && mainAxisOverflows &&
      sizingModeMainDim == SizingMode::FitContent) {
    sizingModeMainDim = SizingMode::StretchFit;
  }
  // STEP 4: COLLECT FLEX ITEMS INTO FLEX LINES

  const OrderedChildren orderedChildren{node};

  // Iterator representing the beginning of the current line
  OrderedChildren::Iterator startOfLineIterator = orderedChildren.begin();

  // Number of lines.
  size_t lineCount = 0;

  // Accumulated cross dimensions of all lines so far.
  float totalLineCrossDim = 0;

  const float crossAxisGap =
      node->style().computeGapForAxis(crossAxis, availableInnerCrossDim);

  // Max main dimension of all the lines.
  float maxLineMainDim = 0;
  bool hasMaxContentCrossSizes = false;
  const bool isNodeBaselineLayout = isBaselineLayout(node);
  const bool alignsLines = isNodeFlexWrap || isNodeBaselineLayout;
  FlexLineItems lineItems{childCount};
  for (; startOfLineIterator != orderedChildren.end(); lineCount++) {
    auto flexLine = calculateFlexLine(
        node,
        ownerDirection,
        itemOwnerWidth,
        itemOwnerMainSize,
        availableInnerWidth,
        availableInnerMainDim,
        startOfLineIterator,
        orderedChildren.end(),
        lineCount,
        lineItems);

    // If we don't need to measure the cross axis, we can skip the entire flex
    // step.
    const bool canSkipFlex =
        !performLayout && sizingModeCrossDim == SizingMode::StretchFit;

    // STEP 5: RESOLVING FLEXIBLE LENGTHS ON MAIN AXIS
    // Calculate the remaining available space that needs to be allocated. If
    // the main dimension size isn't known, it is computed based on the line
    // length, so there's no more space left to distribute.

    const bool sizeBasedOnContent = sizeFlexLine<false>(
        node,
        direction,
        mainAxis,
        mainAxisOwnerSize,
        ownerWidth,
        paddingAndBorderAxisMain,
        sizingModeMainDim,
        flexLine.sizeConsumed,
        flexLine.layout.totalFlexGrowFactors,
        availableInnerMainDim,
        ownerDirection,
        ownerHeight,
        availableInnerWidth,
        generationCount);
    if (!sizeBasedOnContent && yoga::isDefined(availableInnerMainDim)) {
      flexLine.layout.remainingFreeSpace =
          availableInnerMainDim - flexLine.sizeConsumed;
    } else if (flexLine.sizeConsumed < 0) {
      // availableInnerMainDim is indefinite which means the node is being sized
      // based on its content. sizeConsumed is negative which means
      // the node will allocate 0 points for its content. Consequently,
      // remainingFreeSpace is 0 - sizeConsumed.
      flexLine.layout.remainingFreeSpace = -flexLine.sizeConsumed;
    }

    // The hypothetical main sizes in sizeConsumed decide whether the line grows
    // or shrinks. The free space to distribute then counts each item at the
    // size it starts to flex from. A line that skips the flex step distributes
    // nothing: its items keep their hypothetical main sizes, and justification
    // needs the space those leave.
    if (flexLine.layout.remainingFreeSpace > 0) {
      flexLine.layout.flexFactorInUse = FlexFactorInUse::Grow;
    } else if (flexLine.layout.remainingFreeSpace < 0) {
      flexLine.layout.flexFactorInUse = FlexFactorInUse::Shrink;
    }
    if (!canSkipFlex && flexLine.hasClampedItem &&
        !node->hasErrata(Errata::FlexFromClampedFlexBasis)) {
      for (auto child : flexLine.itemsInFlow) {
        if (startsFrozenWithFlexFactor(
                node,
                child,
                mainAxis,
                direction,
                flexLine,
                itemOwnerMainSize,
                itemOwnerWidth)) {
          if (flexLine.layout.flexFactorInUse == FlexFactorInUse::Grow) {
            flexLine.layout.totalFlexGrowFactors -= child->resolveFlexGrow();
          } else {
            flexLine.layout.totalFlexShrinkScaledFactors -=
                -child->resolveFlexShrink() *
                child->getLayout().computedFlexBasis.unwrap();
          }
        }
        const float hypotheticalMainSize =
            boundAxisWithinMinAndMax(
                child,
                direction,
                mainAxis,
                child->getLayout().computedFlexBasis,
                itemOwnerMainSize,
                itemOwnerWidth)
                .unwrap();
        const float startSize = flexStartSize(
            node,
            child,
            mainAxis,
            direction,
            flexLine,
            itemOwnerMainSize,
            itemOwnerWidth);
        // Compare the sizes, not their difference to zero: two infinite sizes
        // are equal, and their difference is NaN
        if (startSize != hypotheticalMainSize) {
          flexLine.layout.remainingFreeSpace +=
              hypotheticalMainSize - startSize;
        }
      }
    }

    // Keep percentage bounds on the container's original inner size, even
    // when the line's size has since been derived from its items
    const float ownerMainDimForChildren = useLegacyItemOwnerSize
        ? (isMainAxisRow || hasDefiniteHeight ? availableInnerMainDim
                                              : YGUndefined)
        : itemOwnerMainSize;

    if (!canSkipFlex) {
      resolveFlexibleLength(
          node,
          flexLine,
          mainAxis,
          crossAxis,
          direction,
          itemOwnerWidth,
          itemOwnerMainSize,
          availableInnerCrossDim,
          ownerMainDimForChildren,
          availableInnerWidth,
          ownerHeightForChildren,
          mainAxisOverflows,
          sizingModeCrossDim,
          performLayout,
          layoutMarkerData,
          depth,
          generationCount);
    }

    // Float rounding can leave negative free space where the items fit, so
    // check it against the items' sizes
    if (performLayout && flexLine.layout.remainingFreeSpace < 0 &&
        !node->getLayout().hadOverflow()) {
      setFlexLineOverflow(
          node, flexLine, mainAxis, availableInnerMainDim, availableInnerWidth);
    }

    hasMaxContentCrossSizes |= flexLine.layout.hasMaxContentCrossSize;

    // STEP 6: MAIN-AXIS JUSTIFICATION & CROSS-AXIS SIZE DETERMINATION

    // At this point, all the children have their dimensions set in the main
    // axis. Their dimensions are also set in the cross axis with the exception
    // of items that are aligned "stretch". We need to compute these stretch
    // values and set the final positions.

    justifyMainAxis(
        node,
        flexLine,
        mainAxis,
        crossAxis,
        direction,
        sizingModeMainDim,
        sizingModeCrossDim,
        mainAxisOwnerSize,
        ownerWidth,
        availableInnerMainDim,
        availableInnerCrossDim,
        availableInnerWidth,
        itemOwnerMainSize,
        itemOwnerWidth,
        performLayout,
        isNodeBaselineLayout);

    float containerCrossAxis = availableInnerCrossDim;
    if (sizingModeCrossDim == SizingMode::MaxContent ||
        sizingModeCrossDim == SizingMode::FitContent) {
      // Compute the cross axis from the max cross dimension of the children.
      containerCrossAxis =
          yoga::maxOrDefined(
              boundAxisWithinMinAndMax(
                  node,
                  direction,
                  crossAxis,
                  FloatOptional{
                      flexLine.layout.crossDim + paddingAndBorderAxisCross},
                  crossAxisOwnerSize,
                  ownerWidth)
                  .unwrap(),
              paddingAndBorderAxisCross) -
          paddingAndBorderAxisCross;
    }

    // A single line uses the same clamped cross size as its container
    if (!isNodeFlexWrap) {
      flexLine.layout.crossDim = sizingModeCrossDim == SizingMode::StretchFit
          ? yoga::maxOrDefined(
                boundAxisWithinMinAndMax(
                    node,
                    direction,
                    crossAxis,
                    FloatOptional{
                        availableInnerCrossDim + paddingAndBorderAxisCross},
                    crossAxisOwnerSize,
                    ownerWidth)
                    .unwrap(),
                paddingAndBorderAxisCross) -
              paddingAndBorderAxisCross
          : containerCrossAxis;
    }

    // STEP 7: CROSS-AXIS ALIGNMENT
    // We can skip child alignment if we're just measuring the container.
    if (performLayout) {
      for (auto child : flexLine.itemsInFlow) {
        float leadingCrossDim = leadingPaddingAndBorderCross;

        // For a relative children, we're either using alignItems (owner) or
        // alignSelf (child) in order to determine the position in the cross
        // axis
        const Align alignItem = resolveChildAlignment(node, child);

        // If the child uses align stretch, we need to lay it out one more
        // time, this time forcing the cross-axis size to be the computed
        // cross size for the current line.
        if (alignItem == Align::Stretch &&
            !hasAutoMarginOnAxis(node, child, crossAxis, direction)) {
          // If the child defines a definite size for its cross axis, there's
          // no need to stretch.
          const bool canStretch = hasStretchableCrossSize(
              node, child, crossAxis, availableInnerCrossDim);
          const auto& childStyle = child->style();
          const FloatOptional aspectRatio =
              canStretch ? childStyle.aspectRatio() : FloatOptional{};
          const bool respectCrossSize = aspectRatio.isDefined() &&
              !child->hasErrata(Errata::FlexAspectRatioOverridesCrossSize);
          if (canStretch &&
              (!respectCrossSize || isAutomaticCrossSize(child, crossAxis))) {
            float childMainSize =
                child->getLayout().measuredDimension(dimension(mainAxis));
            float childCrossSize = flexLine.layout.crossDim;
            if (respectCrossSize) [[unlikely]] {
              if (isNodeFlexWrap) {
                childCrossSize =
                    child->getLayout().measuredDimension(dimension(crossAxis)) +
                    childStyle.computeMarginForAxis(
                        crossAxis, availableInnerWidth);
              }
            } else if (aspectRatio.isDefined()) {
              const float margin = childStyle.computeMarginForAxis(
                  crossAxis, availableInnerWidth);
              float transferred = YGUndefined;
              if (usesContentBoxAspectRatio(child)) [[unlikely]] {
                transferred = transferContentBoxAspectRatio(
                    childStyle,
                    childMainSize,
                    dimension(mainAxis),
                    direction,
                    availableInnerWidth);
              } else {
                transferred = isMainAxisRow
                    ? childMainSize / aspectRatio.unwrap()
                    : childMainSize * aspectRatio.unwrap();
              }
              const float size = boundTransferredSize(
                  child,
                  crossAxis,
                  direction,
                  transferred,
                  margin,
                  ownerCrossDimForChildren,
                  availableInnerWidth);
              if (yoga::isDefined(size)) {
                childCrossSize = size;
              }
            }

            childMainSize += child->style().computeMarginForAxis(
                mainAxis, availableInnerWidth);

            SizingMode childMainSizingMode = SizingMode::StretchFit;
            SizingMode childCrossSizingMode = SizingMode::StretchFit;
            constrainMaxSizeForMode(
                child,
                direction,
                mainAxis,
                ownerMainDimForChildren,
                availableInnerWidth,
                &childMainSizingMode,
                &childMainSize);
            constrainMaxSizeForMode(
                child,
                direction,
                crossAxis,
                ownerCrossDimForChildren,
                availableInnerWidth,
                &childCrossSizingMode,
                &childCrossSize);

            const float childWidth =
                isMainAxisRow ? childMainSize : childCrossSize;
            const float childHeight =
                !isMainAxisRow ? childMainSize : childCrossSize;

            auto alignContent = node->style().alignContent();
            auto crossAxisDoesNotGrow = alignContent != Align::Stretch &&
                isNodeFlexWrap && !respectCrossSize;
            const SizingMode childWidthSizingMode =
                yoga::isUndefined(childWidth) ||
                    (!isMainAxisRow && crossAxisDoesNotGrow)
                ? SizingMode::MaxContent
                : SizingMode::StretchFit;
            const SizingMode childHeightSizingMode =
                yoga::isUndefined(childHeight) ||
                    (isMainAxisRow && crossAxisDoesNotGrow)
                ? SizingMode::MaxContent
                : SizingMode::StretchFit;

            calculateLayoutInternal(
                child,
                childWidth,
                childHeight,
                direction,
                childWidthSizingMode,
                childHeightSizingMode,
                availableInnerWidth,
                ownerHeightForChildren,
                true,
                LayoutPassReason::kStretch,
                layoutMarkerData,
                depth,
                generationCount);
          }
        } else {
          const float remainingCrossDim = containerCrossAxis -
              child->dimensionWithMargin(crossAxis, availableInnerWidth);

          const FloatOptional autoMarginOffset = child->style().hasAutoMargin()
              ? crossAxisAutoMarginOffset(
                    node, child, crossAxis, direction, remainingCrossDim)
              : FloatOptional{};
          if (autoMarginOffset.isDefined()) {
            leadingCrossDim += autoMarginOffset.unwrap();
          } else if (alignItem == Align::FlexStart) {
            // No-Op
          } else if (alignItem == Align::Center) {
            leadingCrossDim += remainingCrossDim / 2;
          } else {
            leadingCrossDim += remainingCrossDim;
          }
        }
        // And we apply the position
        child->setLayoutPosition(
            child->getLayout().position(flexStartEdge(crossAxis)) +
                totalLineCrossDim + leadingCrossDim,
            flexStartEdge(crossAxis));

        // Step 8 can lay the items out again, and collects their flags then
        if (!alignsLines) {
          collectHadOverflow(node, child);
        }
      }
    }

    const float appliedCrossGap = lineCount != 0 ? crossAxisGap : 0.0f;
    totalLineCrossDim += flexLine.layout.crossDim + appliedCrossGap;
    maxLineMainDim =
        yoga::maxOrDefined(maxLineMainDim, flexLine.layout.mainDim);
  }

  // STEP 8: MULTI-LINE CONTENT ALIGNMENT
  if (performLayout && alignsLines) {
    alignFlexLines(
        node,
        orderedChildren,
        lineCount,
        mainAxis,
        crossAxis,
        direction,
        sizingModeCrossDim,
        ownerWidth,
        ownerHeightForChildren,
        crossAxisOwnerSize,
        availableInnerWidth,
        availableInnerCrossDim,
        leadingPaddingAndBorderCross,
        paddingAndBorderAxisCross,
        totalLineCrossDim,
        crossAxisGap,
        layoutMarkerData,
        depth,
        generationCount);
  }

  // STEP 9: COMPUTING FINAL DIMENSIONS
  // Reuse the padding and border resolved for these axes above

  node->setLayoutMeasuredDimension(
      yoga::maxOrDefined(
          boundAxisWithinMinAndMax(
              node,
              direction,
              FlexDirection::Row,
              FloatOptional{availableWidth - marginAxisRow},
              ownerWidth,
              ownerWidth)
              .unwrap(),
          paddingAndBorderAxisRow),
      Dimension::Width);

  node->setLayoutMeasuredDimension(
      yoga::maxOrDefined(
          boundAxisWithinMinAndMax(
              node,
              direction,
              FlexDirection::Column,
              FloatOptional{availableHeight - marginAxisColumn},
              ownerHeight,
              ownerWidth)
              .unwrap(),
          paddingAndBorderAxisColumn),
      Dimension::Height);

  // If the user didn't specify a width or height for the node, set the
  // dimensions based on the children.
  if (sizingModeMainDim == SizingMode::MaxContent ||
      (node->style().overflow() != Overflow::Scroll &&
       sizingModeMainDim == SizingMode::FitContent)) {
    // Clamp the size to the min/max size, if specified, and make sure it
    // doesn't go below the padding and border amount.
    node->setLayoutMeasuredDimension(
        yoga::maxOrDefined(
            boundAxisWithinMinAndMax(
                node,
                direction,
                mainAxis,
                FloatOptional{maxLineMainDim},
                mainAxisOwnerSize,
                ownerWidth)
                .unwrap(),
            paddingAndBorderAxisMain),
        dimension(mainAxis));

  } else if (
      sizingModeMainDim == SizingMode::FitContent &&
      node->style().overflow() == Overflow::Scroll) {
    node->setLayoutMeasuredDimension(
        yoga::maxOrDefined(
            yoga::minOrDefined(
                availableInnerMainDim + paddingAndBorderAxisMain,
                boundAxisWithinMinAndMax(
                    node,
                    direction,
                    mainAxis,
                    FloatOptional{maxLineMainDim},
                    mainAxisOwnerSize,
                    ownerWidth)
                    .unwrap()),
            paddingAndBorderAxisMain),
        dimension(mainAxis));
  }

  if (sizingModeCrossDim == SizingMode::MaxContent ||
      (node->style().overflow() != Overflow::Scroll &&
       sizingModeCrossDim == SizingMode::FitContent)) {
    // Clamp the size to the min/max size, if specified, and make sure it
    // doesn't go below the padding and border amount.
    node->setLayoutMeasuredDimension(
        yoga::maxOrDefined(
            boundAxisWithinMinAndMax(
                node,
                direction,
                crossAxis,
                FloatOptional{totalLineCrossDim + paddingAndBorderAxisCross},
                crossAxisOwnerSize,
                ownerWidth)
                .unwrap(),
            paddingAndBorderAxisCross),
        dimension(crossAxis));

  } else if (
      sizingModeCrossDim == SizingMode::FitContent &&
      node->style().overflow() == Overflow::Scroll) {
    node->setLayoutMeasuredDimension(
        yoga::maxOrDefined(
            yoga::minOrDefined(
                availableInnerCrossDim + paddingAndBorderAxisCross,
                boundAxisWithinMinAndMax(
                    node,
                    direction,
                    crossAxis,
                    FloatOptional{
                        totalLineCrossDim + paddingAndBorderAxisCross},
                    crossAxisOwnerSize,
                    ownerWidth)
                    .unwrap()),
            paddingAndBorderAxisCross),
        dimension(crossAxis));
  }

  // As we only wrapped in normal direction yet, we need to reverse the
  // positions on wrap-reverse.
  if (performLayout && node->style().flexWrap() == Wrap::WrapReverse) {
    const float trailingPaddingAndBorderCross =
        paddingAndBorderAxisCross - leadingPaddingAndBorderCross;
    for (auto child : node->getLayoutChildren()) {
      // Skip hidden children because their measured size is NaN, and their
      // position must stay zeroed out
      if (child->style().display() != Display::None &&
          child->style().positionType() != PositionType::Absolute) {
        // Mirror the item's margin box about the middle of the node's
        // content box, and keep its relative offset on the side it was on.
        const float marginStart = child->style().computeFlexStartMargin(
            crossAxis, direction, availableInnerWidth);
        const float marginEnd = child->style().computeFlexEndMargin(
            crossAxis, direction, availableInnerWidth);
        const float relativeOffset = child->relativePosition(
            crossAxis, direction, availableInnerCrossDim);
        child->setLayoutPosition(
            node->getLayout().measuredDimension(dimension(crossAxis)) -
                child->getLayout().position(flexStartEdge(crossAxis)) -
                child->getLayout().measuredDimension(dimension(crossAxis)) +
                marginStart - marginEnd + 2 * relativeOffset +
                leadingPaddingAndBorderCross - trailingPaddingAndBorderCross,
            flexStartEdge(crossAxis));
      }
    }
  }

  if (performLayout) {
    // STEP 10: SETTING TRAILING POSITIONS FOR CHILDREN
    const bool needsMainTrailingPos = needsTrailingPosition(mainAxis);
    const bool needsCrossTrailingPos = needsTrailingPosition(crossAxis);

    if (needsMainTrailingPos || needsCrossTrailingPos) {
      for (auto child : node->getLayoutChildren()) {
        // Absolute children will be handled by their containing block since we
        // cannot guarantee that their positions are set when their parents are
        // done with layout.
        if (child->style().display() == Display::None ||
            child->style().positionType() == PositionType::Absolute) {
          continue;
        }
        if (needsMainTrailingPos) {
          setChildTrailingPosition(node, child, mainAxis);
        }

        if (needsCrossTrailingPos) {
          setChildTrailingPosition(node, child, crossAxis);
        }
      }
    }

    // STEP 11: SIZING AND POSITIONING ABSOLUTE CHILDREN
    // Let the containing block layout its absolute descendants.
    if (node->style().positionType() != PositionType::Static ||
        node->alwaysFormsContainingBlock() || depth == 1) {
      layoutAbsoluteDescendants(
          node,
          node,
          isMainAxisRow ? sizingModeMainDim : sizingModeCrossDim,
          direction,
          layoutMarkerData,
          depth,
          generationCount,
          0.0f,
          0.0f,
          availableInnerWidth,
          availableInnerHeight);
    }
  }
  if (hasMaxContentCrossSizes) [[unlikely]] {
    resetMaxContentCrossSizes(node);
  }
  return std::nullopt;
}

// An item changed by the definiteness of its own height is changed by that of
// its column, which it follows from. A grid is marked too, though its items do
// not read it: the mark makes a cached layout of the grid compare it, and so
// visit again a grid whose measure pass laid out its baseline items
static void markColumnOfReader(const yoga::Node* const node) {
  auto owner = node->getOwner();
  while (owner != nullptr && owner->style().display() == Display::Contents) {
    owner = owner->getOwner();
  }
  if (owner != nullptr && isColumn(owner->style().flexDirection()) &&
      node->style().positionType() != PositionType::Absolute) {
    owner->getLayout().setReadsHeightDefiniteness(true);
  }
}

// Whether a cached result holds under this owner size and definiteness
static bool isCachedForOwnerSize(
    yoga::Node* const node,
    const CachedMeasurement& cachedMeasurement,
    const float ownerWidth,
    const float ownerHeight,
    const bool hasDefiniteHeight) {
  const uint8_t reuse = cachedMeasurement.reuse;
  constexpr uint8_t ownerSizes = CachedMeasurement::kReadsOwnerWidth |
      CachedMeasurement::kReadsOwnerHeight;
  constexpr uint8_t readsDefiniteness = CachedMeasurement::kReadsDefiniteness |
      CachedMeasurement::kReadsFlexBasisDefiniteness;
  if ((reuse & (ownerSizes | readsDefiniteness)) == 0) {
    return true;
  }
  // Each of the two bits that say a definiteness is read is four places above
  // it
  static_assert(
      CachedMeasurement::kReadsDefiniteness >> 4 ==
          CachedMeasurement::kDefiniteForPercentages &&
      CachedMeasurement::kReadsFlexBasisDefiniteness >> 4 ==
          CachedMeasurement::kDefiniteForFlexBases);
  if ((reuse & CachedMeasurement::kReadsFlexBasisDefiniteness) != 0) {
    isHeightDefiniteForFlexBases(node);
  }
  const auto now = static_cast<uint8_t>(
      static_cast<uint8_t>(hasDefiniteHeight) |
      (node->getLayout().reuse() & CachedMeasurement::kDefiniteForFlexBases));
  return ((reuse ^ now) & (reuse >> 4) &
          (CachedMeasurement::kDefiniteForPercentages |
           CachedMeasurement::kDefiniteForFlexBases)) == 0 &&
      ((reuse & CachedMeasurement::kReadsOwnerWidth) == 0 ||
       isSameCachedSize(node, cachedMeasurement.ownerWidth, ownerWidth)) &&
      ((reuse & CachedMeasurement::kReadsOwnerHeight) == 0 ||
       isSameCachedSize(node, cachedMeasurement.ownerHeight, ownerHeight));
}

//
// This is a wrapper around the calculateLayoutImpl function. It determines
// whether the layout request is redundant and can be skipped.
//
// Parameters:
//  Input parameters are the same as calculateLayoutImpl (see above)
//  Return parameter is true if layout was performed, false if skipped
//
// Out of line: a flattened caller would take in the whole engine
YOGA_NOINLINE
bool calculateLayoutInternal(
    yoga::Node* const node,
    const float availableWidth,
    const float availableHeight,
    const Direction ownerDirection,
    const SizingMode widthSizingMode,
    const SizingMode heightSizingMode,
    const float ownerWidth,
    const float ownerHeight,
    const bool performLayout,
    const LayoutPassReason reason,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    const uint32_t generationCount) {
  LayoutResults* layout = &node->getLayout();

  depth++;

  // Whether the node's height is definite, so that its children's percentage
  // heights resolve against it: the node is laid out at an exact height, which
  // is its own definite height, its stretched cross size, or its flexed main
  // size if that is definite (css-flexbox-1 §9.8).
  const bool hasDefiniteHeight =
      node->hasErrata(Errata::PercentHeightAgainstIndefiniteOwner) ||
      (heightSizingMode == SizingMode::StretchFit &&
       !isIndefiniteMainSizeOfColumnItem(node, ownerHeight));

  // Only the items of a node read whether its height is definite to their flex
  // bases: css-flexbox-1 §9.8 whatever the errata, so that a column item's
  // height is definite only where its owner's is. Every request records it, a
  // cached one too: a min-content pass measures an item without its owner's
  if (node->getChildCount() != 0) {
    if (heightSizingMode != SizingMode::StretchFit) {
      layout->setIsHeightDefinite(
          node->hasErrata(Errata::FlexBasisKeptBetweenPasses));
    } else if (yoga::isUndefined(ownerHeight)) {
      layout->deferIsHeightDefinite(LayoutResults::PendingHeight::ByItself);
    } else if (depth > 1) {
      layout->deferIsHeightDefinite(LayoutResults::PendingHeight::ByOwner);
    } else {
      // The root of a calculation has no pass of its owner
      layout->setIsHeightDefinite(true);
    }
  }

  CachedMeasurement* cachedResults = nullptr;

  // Determine whether the results are already cached. We maintain a separate
  // cache for layouts and measurements. A layout operation modifies the
  // positions and dimensions for nodes in the subtree. The algorithm assumes
  // that each node gets laid out a maximum of one time per tree layout, but
  // multiple measurements may be required to resolve all of the flex
  // dimensions. We handle nodes with measure functions specially here because
  // they are the most expensive to measure, so it's worth avoiding redundant
  // measurements if at all possible.
  // Read once: a change counted from here on leaves the stamp behind
  const uint32_t configCount = gConfigEpoch.load(std::memory_order_relaxed);
  const bool needToVisitNode =
      isCacheStale(node, ownerDirection, generationCount, configCount, true);
  // Whatever this call reuses or computes is of the configs counted so far
  layout->configVersion = configCount;

  if (needToVisitNode) {
    // Invalidate the cached results.
    layout->nextCachedMeasurementsIndex = 0;
    layout->cachedLayout.availableWidth = -1;
    layout->cachedLayout.availableHeight = -1;
    layout->cachedLayout.widthSizingMode = SizingMode::MaxContent;
    layout->cachedLayout.heightSizingMode = SizingMode::MaxContent;
    layout->cachedLayout.computedWidth = -1;
    layout->cachedLayout.computedHeight = -1;
    layout->setReadsHeightDefiniteness(false);
    layout->cachedLayout.ownerWidth = -1;
    layout->cachedLayout.ownerHeight = -1;
    // A min-content size memoized earlier in this layout already reflects the
    // change.
    for (auto& minContentGeneration : layout->minContentGeneration) {
      if (minContentGeneration != generationCount) {
        minContentGeneration = 0;
      }
    }
  } else if (node->hasMeasureFunc()) {
    const float marginAxisRow =
        node->style().computeMarginForAxis(FlexDirection::Row, ownerWidth);
    const float marginAxisColumn =
        node->style().computeMarginForAxis(FlexDirection::Column, ownerWidth);

    // First, try to use the layout cache.
    if (node->getConfig()->getCachedMeasurementTest()(
            widthSizingMode,
            availableWidth,
            heightSizingMode,
            availableHeight,
            layout->cachedLayout.widthSizingMode,
            layout->cachedLayout.availableWidth,
            layout->cachedLayout.heightSizingMode,
            layout->cachedLayout.availableHeight,
            layout->cachedLayout.computedWidth,
            layout->cachedLayout.computedHeight,
            marginAxisRow,
            marginAxisColumn,
            node->getConfig()) &&
        ((layout->cachedLayout.reuse &
          CachedMeasurement::kAnswersOnlyItsRequest) == 0 ||
         isSameRequest(
             layout->cachedLayout,
             availableWidth,
             availableHeight,
             widthSizingMode,
             heightSizingMode)) &&
        isCachedForOwnerSize(
            node,
            layout->cachedLayout,
            ownerWidth,
            ownerHeight,
            hasDefiniteHeight)) {
      cachedResults = &layout->cachedLayout;
    } else {
      // Try to use the measurement cache.
      for (size_t i = 0; i < layout->nextCachedMeasurementsIndex; i++) {
        if (node->getConfig()->getCachedMeasurementTest()(
                widthSizingMode,
                availableWidth,
                heightSizingMode,
                availableHeight,
                layout->cachedMeasurements[i].widthSizingMode,
                layout->cachedMeasurements[i].availableWidth,
                layout->cachedMeasurements[i].heightSizingMode,
                layout->cachedMeasurements[i].availableHeight,
                layout->cachedMeasurements[i].computedWidth,
                layout->cachedMeasurements[i].computedHeight,
                marginAxisRow,
                marginAxisColumn,
                node->getConfig()) &&
            ((layout->cachedMeasurements[i].reuse &
              CachedMeasurement::kAnswersOnlyItsRequest) == 0 ||
             isSameRequest(
                 layout->cachedMeasurements[i],
                 availableWidth,
                 availableHeight,
                 widthSizingMode,
                 heightSizingMode)) &&
            isCachedForOwnerSize(
                node,
                layout->cachedMeasurements[i],
                ownerWidth,
                ownerHeight,
                hasDefiniteHeight)) {
          cachedResults = &layout->cachedMeasurements[i];
          break;
        }
      }
    }
  } else if (performLayout) {
    if (layout->cachedLayout.widthSizingMode == widthSizingMode &&
        layout->cachedLayout.heightSizingMode == heightSizingMode &&
        isSameCachedSize(
            node, layout->cachedLayout.availableWidth, availableWidth) &&
        isSameCachedSize(
            node, layout->cachedLayout.availableHeight, availableHeight) &&
        isCachedForOwnerSize(
            node,
            layout->cachedLayout,
            ownerWidth,
            ownerHeight,
            hasDefiniteHeight)) {
      cachedResults = &layout->cachedLayout;
    }
  } else {
    for (uint32_t i = 0; i < layout->nextCachedMeasurementsIndex; i++) {
      auto& measurement = layout->cachedMeasurements[i];
      if (measurement.widthSizingMode == widthSizingMode &&
          measurement.heightSizingMode == heightSizingMode &&
          isSameCachedSize(node, measurement.availableWidth, availableWidth) &&
          isSameCachedSize(
              node, measurement.availableHeight, availableHeight) &&
          isCachedForOwnerSize(
              node, measurement, ownerWidth, ownerHeight, hasDefiniteHeight)) {
        cachedResults = &measurement;
        break;
      }
    }
  }

  if (cachedResults != nullptr) {
    if (node->style().hasOwnerDependentEdges()) [[unlikely]] {
      refreshCachedEdges(node, ownerDirection, ownerWidth, performLayout);
    }
    layout->setMeasuredDimension(
        Dimension::Width, cachedResults->computedWidth);
    layout->setMeasuredDimension(
        Dimension::Height, cachedResults->computedHeight);

    (performLayout ? layoutMarkerData.cachedLayouts
                   : layoutMarkerData.cachedMeasures) += 1;
  } else {
    // Before the config is read, so that a change from now on is counted
    node->getConfig()->markReadByLayout();
    // What the node's own style reads of its owner and, with items, the
    // definiteness of its height
    layout->beginVisit(
        static_cast<uint8_t>(
            (node->style().ownerReads() &
             (Style::kReadsOwnerWidth | Style::kReadsOwnerHeight)) |
            (node->getChildCount() != 0 ? CachedMeasurement::kReadsDefiniteness
                                        : 0)));
    // Cache the result of the exact pass under the constraints that requested
    // it
    float passWidth = availableWidth;
    auto passWidthMode = widthSizingMode;
    // A measure pass leaves the edges of the last layout, which a layout
    // answered from an ancestor's cache keeps. Its callbacks still read the
    // edges of this pass. A baseline callback runs after the visit, so a node
    // that has one keeps the edges of the measure pass, and is visited again if
    // they changed.
    std::optional<LayoutResults::Edges> laidOutEdges;
    if (!performLayout && node->style().hasOwnerDependentEdges()) [[unlikely]] {
      laidOutEdges = layout->edges();
    }
    while (const auto exactWidth = calculateLayoutImpl(
               node,
               passWidth,
               availableHeight,
               ownerDirection,
               passWidthMode,
               heightSizingMode,
               ownerWidth,
               ownerHeight,
               hasDefiniteHeight,
               performLayout,
               reason,
               layoutMarkerData,
               depth,
               generationCount)) {
      passWidth = *exactWidth;
      passWidthMode = SizingMode::StretchFit;
    }
    if (laidOutEdges.has_value()) [[unlikely]] {
      if (!node->hasBaselineFunc()) {
        layout->setEdges(*laidOutEdges);
      } else if (layout->edges() != *laidOutEdges) {
        invalidateOwnerLayouts(node);
      }
    }
    layout->lastOwnerDirection = ownerDirection;

    layoutMarkerData.maxMeasureCache = std::max(
        layoutMarkerData.maxMeasureCache,
        layout->nextCachedMeasurementsIndex + 1u);

    if (layout->nextCachedMeasurementsIndex ==
        LayoutResults::MaxCachedMeasurements) {
      layout->nextCachedMeasurementsIndex = 0;
    }

    CachedMeasurement* newCacheEntry = nullptr;
    if (performLayout) {
      // Use the single layout cache entry.
      newCacheEntry = &layout->cachedLayout;
      // Laying out a node writes its children, which rounding must see
      layout->markRoundingStale();
    } else {
      // Allocate a new measurement cache entry.
      newCacheEntry =
          &layout->cachedMeasurements[layout->nextCachedMeasurementsIndex];
      layout->nextCachedMeasurementsIndex++;
    }

    newCacheEntry->availableWidth = availableWidth;
    newCacheEntry->availableHeight = availableHeight;
    newCacheEntry->widthSizingMode = widthSizingMode;
    newCacheEntry->heightSizingMode = heightSizingMode;
    newCacheEntry->computedWidth = layout->measuredDimension(Dimension::Width);
    newCacheEntry->computedHeight =
        layout->measuredDimension(Dimension::Height);
    newCacheEntry->ownerWidth = ownerWidth;
    newCacheEntry->ownerHeight = ownerHeight;
    if (layout->readsHeightDefiniteness()) {
      isHeightDefiniteForFlexBases(node);
    }
    newCacheEntry->reuse = static_cast<uint8_t>(
        layout->reuse() | static_cast<uint8_t>(hasDefiniteHeight));
  }

  if (layout->readsHeightDefiniteness()) {
    markColumnOfReader(node);
  }

  if (performLayout) {
    node->setLayoutDimension(
        node->getLayout().measuredDimension(Dimension::Width),
        Dimension::Width);
    node->setLayoutDimension(
        node->getLayout().measuredDimension(Dimension::Height),
        Dimension::Height);

    node->setHasNewLayout(true);
    node->setDirty(false);
  }

  layout->generationCount = generationCount;

  LayoutType layoutType;
  if (performLayout) {
    layoutType = cachedResults == &layout->cachedLayout
        ? LayoutType::kCachedLayout
        : LayoutType::kLayout;
  } else {
    layoutType = cachedResults != nullptr ? LayoutType::kCachedMeasure
                                          : LayoutType::kMeasure;
  }
  Event::publish<Event::NodeLayout>(node, {layoutType});

  return cachedResults == nullptr;
}

// Generation 0 stands for none in `LayoutResults`, so the count skips it when
// it wraps.
static uint32_t nextGenerationCount() {
  uint32_t current = gCurrentGenerationCount.load(std::memory_order_relaxed);
  uint32_t next = 0;
  do {
    next = current + 1 == 0 ? 1 : current + 1;
  } while (!gCurrentGenerationCount.compare_exchange_weak(
      current, next, std::memory_order_relaxed));
  return next;
}

// Whether an in-flow child of `node` has a size, margin, padding or horizontal
// offset that is a percentage of the node's width.
static bool hasChildWithPercentageOfWidth(const yoga::Node* const node) {
  for (const auto child : node->getLayoutChildren()) {
    const auto& style = child->style();
    if (style.display() != Display::None &&
        style.positionType() != PositionType::Absolute &&
        (style.resolvesAgainstOwnerWidth() ||
         style.hasPercentHorizontalPosition())) {
      return true;
    }
  }
  return false;
}

// The max-content width of a root whose children have percentages of its width,
// or undefined when no child has one.
// Out of line: inlined into calculateLayout, the walk and the measurement
// change its register allocation and cost instructions even when the layout is
// answered from the cache.
YOGA_NOINLINE
static FloatOptional percentageRootWidth(
    yoga::Node* const node,
    const float ownerWidth,
    const float ownerHeight,
    const Direction ownerDirection,
    const float height,
    const SizingMode heightSizingMode,
    LayoutData& markerData,
    const uint32_t generationCount) {
  if (!hasChildWithPercentageOfWidth(node)) {
    return FloatOptional{};
  }
  calculateLayoutInternal(
      node,
      YGUndefined,
      height,
      ownerDirection,
      SizingMode::MaxContent,
      heightSizingMode,
      ownerWidth,
      ownerHeight,
      false,
      LayoutPassReason::kInitial,
      markerData,
      0, // tree root
      generationCount);
  return FloatOptional{
      node->getLayout().measuredDimension(Dimension::Width) +
      node->style().computeMarginForAxis(FlexDirection::Row, ownerWidth)};
}

void calculateLayout(
    yoga::Node* const node,
    const float ownerWidth,
    const float ownerHeight,
    const Direction ownerDirection) {
  // A destructor, as a callback may throw
  const struct ExpireCloneStamps {
    ~ExpireCloneStamps() {
      yoga::Node::expireCloneStamps();
    }
  } expireCloneStamps;

  Event::publish<Event::LayoutPassStart>(node);
  LayoutData markerData = {};

  // Increment the generation count. This will force the recursive routine to
  // visit all dirty nodes at least once. Subsequent visits will be skipped if
  // the input parameters don't change.
  const uint32_t currentGenerationCount = nextGenerationCount();
  assert(node->processedDimensionsMatchStyle());
  const Direction direction = node->resolveDirection(ownerDirection);
  float width = YGUndefined;
  SizingMode widthSizingMode = SizingMode::MaxContent;
  if (node->hasDefiniteLength(Dimension::Width, ownerWidth)) {
    width =
        (node->getResolvedDimension(
                 direction,
                 dimension(FlexDirection::Row),
                 ownerWidth,
                 ownerWidth)
             .unwrap() +
         node->style().computeMarginForAxis(FlexDirection::Row, ownerWidth));
    widthSizingMode = SizingMode::StretchFit;
  } else if (
      node->style()
          .resolvedMaxDimension(
              direction, Dimension::Width, ownerWidth, ownerWidth)
          .isDefined()) {
    width = usedMaxDimension(
                node, direction, Dimension::Width, ownerWidth, ownerWidth)
                .unwrap();
    widthSizingMode = SizingMode::FitContent;
  } else {
    width = ownerWidth;
    widthSizingMode = yoga::isUndefined(width) ? SizingMode::MaxContent
                                               : SizingMode::StretchFit;
  }

  float height = YGUndefined;
  SizingMode heightSizingMode = SizingMode::MaxContent;
  if (node->hasDefiniteLength(Dimension::Height, ownerHeight)) {
    height =
        (node->getResolvedDimension(
                 direction,
                 dimension(FlexDirection::Column),
                 ownerHeight,
                 ownerWidth)
             .unwrap() +
         node->style().computeMarginForAxis(FlexDirection::Column, ownerWidth));
    heightSizingMode = SizingMode::StretchFit;
  } else if (
      node->style()
          .resolvedMaxDimension(
              direction, Dimension::Height, ownerHeight, ownerWidth)
          .isDefined()) {
    height = usedMaxDimension(
                 node, direction, Dimension::Height, ownerHeight, ownerWidth)
                 .unwrap();
    heightSizingMode = SizingMode::FitContent;
  } else {
    height = ownerHeight;
    heightSizingMode = yoga::isUndefined(height) ? SizingMode::MaxContent
                                                 : SizingMode::StretchFit;
  }
  const uint32_t generationCount =
      node->getConfig()->isExperimentalFeatureEnabled(
          ExperimentalFeature::FixFlexBasisFitContent)
      ? currentGenerationCount
      : gCurrentGenerationCount.load(std::memory_order_relaxed);
  if (node->style().hasMaxContentSize() &&
      (node->getProcessedDimension(Dimension::Width).isMaxContent() ||
       node->getProcessedDimension(Dimension::Height).isMaxContent()))
      [[unlikely]] {
    const auto [rootWidth, rootHeight] = resolveMaxContentRootSize(
        node,
        ownerDirection,
        ownerWidth,
        ownerHeight,
        {width, widthSizingMode},
        {height, heightSizingMode},
        markerData,
        generationCount);
    width = rootWidth.size;
    widthSizingMode = rootWidth.sizingMode;
    height = rootHeight.size;
    heightSizingMode = rootHeight.sizingMode;
  }
  // A root with no width to fill takes its width from its content, to which
  // the children's percentages contribute as `auto`. The percentages then
  // resolve against that width (css-sizing-3 §5.2.1). So measure the root at
  // its max-content width first, which its own minimum and maximum bound, and
  // lay it out at the width the measurement finds, as a node inside a tree is.
  // Measuring within a maximum width would resolve the percentages against it.
  if (widthSizingMode != SizingMode::StretchFit &&
      !node->hasErrata(Errata::ContentSizedPercentWidthUnresolved)) {
    const FloatOptional contentWidth = percentageRootWidth(
        node,
        ownerWidth,
        ownerHeight,
        ownerDirection,
        height,
        heightSizingMode,
        markerData,
        generationCount);
    if (contentWidth.isDefined()) {
      width = contentWidth.unwrap();
      widthSizingMode = SizingMode::StretchFit;
    }
  }
  const float publicWidth = node->getLayout().dimension(Dimension::Width);
  const float publicHeight = node->getLayout().dimension(Dimension::Height);
  // The unrounded size, as bits
  const auto size = [node] {
    return std::array{
        std::bit_cast<uint32_t>(
            node->getLayout().rawDimension(Dimension::Width)),
        std::bit_cast<uint32_t>(
            node->getLayout().rawDimension(Dimension::Height))};
  };
  const auto previousSize = size();
  const bool didLayout = calculateLayoutInternal(
      node,
      width,
      height,
      ownerDirection,
      widthSizingMode,
      heightSizingMode,
      ownerWidth,
      ownerHeight,
      true,
      LayoutPassReason::kInitial,
      markerData,
      0, // tree root
      generationCount);

  // A cached measurement can answer a leaf with a size other than that of its
  // last layout. Below an owner, that one is laid out like a new one
  const bool hasNewSize = node->hasOwner() && size() != previousSize;
  if (didLayout || hasNewSize) {
    node->setPosition(node->getLayout().direction(), ownerWidth, ownerHeight);
    roundLayoutResultsToPixelGrid(node, markerData.roundedNodes);
    // A layout started below the root writes nodes that the root's next layout
    // and rounding must visit
    if (node->hasOwner()) {
      markRoundingStaleUpwards(node->getOwner());
      invalidateOwnerLayouts(node);
    }
  } else if (node->hasOwner()) {
    // A node with an owner that was answered from its cache at the size it had
    // keeps the position its owner's layout gave it, and the public size: the
    // cache hit wrote the unrounded one, and only a root is rounded again
    node->getLayout().setRoundedDimension(Dimension::Width, publicWidth);
    node->getLayout().setRoundedDimension(Dimension::Height, publicHeight);
  } else {
    const float previousLeft =
        node->getLayout().unroundedPosition(PhysicalEdge::Left);
    const float previousTop =
        node->getLayout().unroundedPosition(PhysicalEdge::Top);
    node->setPosition(node->getLayout().direction(), ownerWidth, ownerHeight);
    roundCachedRootToPixelGrid(
        node,
        previousLeft !=
                node->getLayout().unroundedPosition(PhysicalEdge::Left) ||
            previousTop !=
                node->getLayout().unroundedPosition(PhysicalEdge::Top),
        markerData.roundedNodes);
  }

  Event::publish<Event::LayoutPassEnd>(node, {&markerData});
}

} // namespace facebook::yoga
