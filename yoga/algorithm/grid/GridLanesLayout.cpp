/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cassert>

#include <yoga/algorithm/Flatten.h>
#include <yoga/algorithm/grid/GridLanesLayout.h>

#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/OrderedChildren.h>
#include <yoga/algorithm/grid/GridLayout.h>
#include <yoga/algorithm/grid/LinePlacement.h>
#include <yoga/algorithm/grid/TrackSizing.h>
#include <yoga/numeric/Comparison.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace facebook::yoga {

namespace {

// An item's placement in the grid axis. `start` counts tracks from the first
// one of the implicit grid.
struct LaneItem {
  yoga::Node* node;
  size_t start;
  size_t span;
  bool isAutoPlaced;
  // Whether the tracks are as large without the item as with it
  bool isCovered = false;
};

struct ItemLinePlacement {
  yoga::Node* node;
  LinePlacement placement;
  bool isAutoPlaced;
};

// The in-flow items with what their lines say in the grid axis, and the lines
// the tracks have to reach.
struct LinePlacements {
  std::vector<ItemLinePlacement> items;
  int32_t minStart;
  int32_t maxEnd;
};

// Never inlined: the view of the children by `order` must not be in the frame
// that recurses into the items.
YOGA_NOINLINE
LinePlacements placeItemsByLines(
    const yoga::Node* node,
    bool lanesAreColumns,
    int32_t explicitLineCount) {
  std::vector<ItemLinePlacement> linePlacements;
  linePlacements.reserve(node->getChildCount());
  int32_t minStart = 0;
  auto maxEnd = explicitLineCount - 1;
  // As in grid layout, no track is made for items that are not there
  int32_t largestAutoPlacedSpan =
      node->hasErrata(Errata::GridAbsoluteLegacyStaticPosition) ? 1 : 0;
  // Items are placed along the stacking axis in order-modified document order
  // (css-grid-3 §4.4)
  const OrderedChildren children{
      node, !node->hasErrata(Errata::GridIgnoresOrder)};
  for (auto child : children) {
    assert(child->processedDimensionsMatchStyle());
    const auto& childStyle = child->style();
    if (childStyle.display() == Display::None ||
        childStyle.positionType() == PositionType::Absolute) {
      continue;
    }
    const GridLine& startLine = lanesAreColumns ? childStyle.gridColumnStart()
                                                : childStyle.gridRowStart();
    const GridLine& endLine =
        lanesAreColumns ? childStyle.gridColumnEnd() : childStyle.gridRowEnd();
    const auto placement =
        resolveLinePlacement(startLine, endLine, explicitLineCount);
    const bool isAutoPlaced =
        !isDefiniteLine(startLine) && !isDefiniteLine(endLine);
    if (isAutoPlaced) {
      largestAutoPlacedSpan = std::max(largestAutoPlacedSpan, placement.span);
    } else {
      minStart = std::min(minStart, placement.start);
      maxEnd = std::max(maxEnd, placement.end);
    }
    linePlacements.push_back({child, placement, isAutoPlaced});
  }
  maxEnd = std::max(maxEnd, minStart + largestAutoPlacedSpan);
  return {std::move(linePlacements), minStart, maxEnd};
}

// The first track of the `span` tracks where the largest running position is
// smallest. Among those equally good it is the first one from `cursor` on, and
// past the last track the first of all. Writes to `scratch`.
size_t findLane(
    std::span<const float> runningPositions,
    size_t span,
    size_t cursor,
    std::span<float> scratch) {
  if (span >= runningPositions.size()) {
    return 0;
  }
  auto largest = runningPositions;
  // Each entry becomes the largest of `width` tracks from it on, for twice as
  // many tracks each time
  for (size_t width = 1; width < span;) {
    const size_t step = std::min(width, span - width);
    width += step;
    const size_t count = runningPositions.size() - width + 1;
    for (size_t i = 0; i < count; i++) {
      scratch[i] = std::max(largest[i], largest[i + step]);
    }
    largest = scratch.first(count);
  }
  const float smallest = *std::ranges::min_element(largest);
  const auto isTied = [&](float position) {
    return yoga::inexactEquals(position, smallest);
  };
  const auto fromCursor = largest.subspan(std::min(cursor, largest.size()));
  auto lane = std::ranges::find_if(fromCursor, isTied);
  if (lane != fromCursor.end()) {
    return cursor + static_cast<size_t>(lane - fromCursor.begin());
  }
  lane = std::ranges::find_if(largest, isTied);
  // A position that is not a number is equal to none
  return lane != largest.end() ? static_cast<size_t>(lane - largest.begin())
                               : 0;
}

// Finds the unplaced items that the tracks can be sized without. Every track
// takes the largest contribution of each kind, and an unplaced item contributes
// the same to every track. So an item does not count if another one of the same
// span contributes as much (css-grid-3 §3.4.2 groups the items in this way).
class CoveredItems {
 public:
  void add(
      LaneItem& item,
      const TrackSizing::AnyTrackContributions& contributions) {
    for (auto& entry : std::span{entries_}.first(size_)) {
      if (entry.item->span != item.span) {
        continue;
      }
      if (entry.contributions.cover(contributions)) {
        item.isCovered = true;
        return;
      }
      if (contributions.cover(entry.contributions)) {
        entry.item->isCovered = true;
        entry = {&item, contributions};
        return;
      }
    }
    if (size_ < entries_.size()) {
      entries_[size_++] = {&item, contributions};
    }
  }

 private:
  struct Entry {
    LaneItem* item;
    TrackSizing::AnyTrackContributions contributions;
  };

  // More kinds of item than this are not worth following: each one counts
  std::array<Entry, 8> entries_;
  size_t size_ = 0;
};

// Adds the items that the tracks are sized with. One that is not placed yet
// contributes to every track it could be placed in.
void addSizingItems(
    std::span<LaneItem> items,
    bool lanesAreColumns,
    size_t trackCount,
    TrackSizing& trackSizing,
    std::vector<GridItem>& sizingItems) {
  const auto dimension = lanesAreColumns ? Dimension::Width : Dimension::Height;
  const auto sizingItem = [&](const LaneItem& item, size_t start) {
    return lanesAreColumns
        ? GridItem(start, start + item.span, 0, 1, item.node)
        : GridItem(0, 1, start, start + item.span, item.node);
  };
  // With one track every item has one place, so none can be left out
  size_t count = items.size();
  if (trackCount > 1) {
    // Only an item with another of its span can cover one or be covered, and
    // one with a single place saves less than its measurement costs. The others
    // count everywhere, and nothing is measured for them here. Spans from 63 on
    // share a bit.
    const auto spanBit = [](const LaneItem& item) {
      return uint64_t{1} << std::min<size_t>(item.span, 63);
    };
    const auto canMove = [&](const LaneItem& item) {
      return item.isAutoPlaced && item.span < trackCount;
    };
    uint64_t spans = 0;
    uint64_t repeatedSpans = 0;
    for (const auto& item : items) {
      if (canMove(item)) {
        repeatedSpans |= spans & spanBit(item);
        spans |= spanBit(item);
      }
    }

    if (repeatedSpans != 0) {
      CoveredItems coveredItems;
      // For the last item of one track, and the last one of several
      std::array<TrackSizing::TakenContributions, 2> takenBySpan;
      for (auto& item : items) {
        if (!canMove(item) || (repeatedSpans & spanBit(item)) == 0) {
          continue;
        }
        auto& taken = takenBySpan[item.span == 1 ? 0 : 1];
        if (taken.span != item.span) {
          taken = trackSizing.takenContributions(dimension, item.span);
        }
        if (taken.any) {
          coveredItems.add(
              item,
              trackSizing.contributionsToAnyTrack(
                  sizingItem(item, 0), dimension, taken));
        } else {
          item.isCovered = true;
        }
      }
    }

    count = 0;
    for (const auto& item : items) {
      if (!item.isCovered) {
        count += item.isAutoPlaced ? trackCount - item.span + 1 : 1;
      }
    }
  }
  sizingItems.reserve(count);
  for (const auto& item : items) {
    if (item.isCovered) {
      continue;
    }
    const size_t last = item.isAutoPlaced ? trackCount - item.span : item.start;
    for (size_t start = item.isAutoPlaced ? 0 : item.start; start <= last;
         start++) {
      sizingItems.push_back(sizingItem(item, start));
    }
  }
}

} // namespace

void calculateGridLanesLayoutInternal(
    Node* node,
    float availableWidth,
    float availableHeight,
    Direction ownerDirection,
    SizingMode widthSizingMode,
    SizingMode heightSizingMode,
    float ownerWidth,
    float ownerHeight,
    bool performLayout,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount) {
  const auto& style = node->style();
  const Direction direction = node->resolveDirection(ownerDirection);
  const float paddingAndBorderInline =
      paddingAndBorderForAxis(node, FlexDirection::Row, direction, ownerWidth);
  const float paddingAndBorderBlock = paddingAndBorderForAxis(
      node, FlexDirection::Column, direction, ownerWidth);
  const float availableInnerWidth = calculateAvailableInnerDimension(
      node,
      direction,
      Dimension::Width,
      availableWidth -
          style.computeMarginForAxis(FlexDirection::Row, ownerWidth),
      paddingAndBorderInline,
      ownerWidth,
      ownerWidth);
  const float availableInnerHeight = calculateAvailableInnerDimension(
      node,
      direction,
      Dimension::Height,
      availableHeight -
          style.computeMarginForAxis(FlexDirection::Column, ownerWidth),
      paddingAndBorderBlock,
      ownerHeight,
      ownerWidth);
  const bool widthIsDefinite = widthSizingMode == SizingMode::StretchFit &&
      yoga::isDefined(availableWidth);
  const bool heightIsDefinite = heightSizingMode == SizingMode::StretchFit &&
      yoga::isDefined(availableHeight);

  // The grid axis has the tracks, and items stack along the other axis. The
  // tracks are columns unless only rows are given.
  const bool lanesAreColumns =
      !style.gridTemplateColumns().empty() || style.gridTemplateRows().empty();
  const Dimension gridDimension =
      lanesAreColumns ? Dimension::Width : Dimension::Height;
  const Dimension stackingDimension =
      lanesAreColumns ? Dimension::Height : Dimension::Width;

  // Step 1: Place the items in the grid axis by their lines, as far as those
  // say, and create the tracks.
  const GridTrackList explicitTracks = lanesAreColumns
      ? explicitGridTracks(
            node,
            direction,
            Dimension::Width,
            widthIsDefinite,
            availableInnerWidth,
            paddingAndBorderInline,
            ownerWidth,
            ownerWidth)
      : explicitGridTracks(
            node,
            direction,
            Dimension::Height,
            heightIsDefinite,
            availableInnerHeight,
            paddingAndBorderBlock,
            ownerHeight,
            ownerWidth);
  const auto explicitLineCount =
      static_cast<int32_t>(explicitTracks.size() + 1);

  auto [linePlacements, minStart, maxEnd] =
      placeItemsByLines(node, lanesAreColumns, explicitLineCount);
  const auto trackCount = static_cast<size_t>(maxEnd - minStart);

  std::vector<LaneItem> items;
  items.reserve(linePlacements.size());
  for (const auto& [child, placement, isAutoPlaced] : linePlacements) {
    items.push_back(
        {child,
         isAutoPlaced ? 0 : static_cast<size_t>(placement.start - minStart),
         static_cast<size_t>(placement.span),
         isAutoPlaced});
  }

  // createGridTracks() makes the implicit tracks around the explicit ones.
  // The stacking axis gets one `auto` track, which is never sized.
  ResolvedAutoPlacement gridBounds{};
  (lanesAreColumns ? gridBounds.minColumnStart : gridBounds.minRowStart) =
      minStart;
  (lanesAreColumns ? gridBounds.maxColumnEnd : gridBounds.maxRowEnd) = maxEnd;
  (lanesAreColumns ? gridBounds.maxRowEnd : gridBounds.maxColumnEnd) = 1;
  auto gridTracks = lanesAreColumns
      ? createGridTracks(node, gridBounds, explicitTracks, {})
      : createGridTracks(node, gridBounds, {}, explicitTracks);
  auto& laneTracks =
      lanesAreColumns ? gridTracks.columnTracks : gridTracks.rowTracks;

  // Step 2: Size the tracks, as grid layout does. An item that is not placed
  // yet contributes to every track it could be placed in.
  std::vector<GridItem> sizingItems;
  float containerInnerWidth =
      widthIsDefinite ? availableInnerWidth : YGUndefined;
  float containerInnerHeight =
      heightIsDefinite ? availableInnerHeight : YGUndefined;
  auto trackSizing = TrackSizing(
      node,
      gridTracks.columnTracks,
      gridTracks.rowTracks,
      containerInnerWidth,
      containerInnerHeight,
      sizingItems,
      widthSizingMode,
      heightSizingMode,
      direction,
      layoutMarkerData,
      depth,
      generationCount);
  addSizingItems(items, lanesAreColumns, trackCount, trackSizing, sizingItems);
  // An item's size in the stacking axis is not known while the tracks are
  // sized
  trackSizing.runTrackSizingInOneAxis(gridDimension);

  float& containerGridAxisSize =
      lanesAreColumns ? containerInnerWidth : containerInnerHeight;
  if (yoga::isUndefined(containerGridAxisSize)) {
    const float tracksSize = trackSizing.getTotalBaseSize(gridDimension);
    containerGridAxisSize = lanesAreColumns ? boundContentBoxAxis(
                                                  node,
                                                  FlexDirection::Row,
                                                  direction,
                                                  tracksSize,
                                                  paddingAndBorderInline,
                                                  ownerWidth,
                                                  ownerWidth)
                                            : boundContentBoxAxis(
                                                  node,
                                                  FlexDirection::Column,
                                                  direction,
                                                  tracksSize,
                                                  paddingAndBorderBlock,
                                                  ownerHeight,
                                                  ownerWidth);
    if (lanesAreColumns) {
      trackSizing.setContainerInnerWidth(containerGridAxisSize);
    } else {
      trackSizing.setContainerInnerHeight(containerGridAxisSize);
    }
    // Size the tracks again, as grid layout does, when a minimum or maximum
    // size changed the container's size, and when there are percentage
    // tracks, which were sized as `auto` to find it
    if (containerGridAxisSize != tracksSize ||
        trackSizing.hasPercentageTracks(gridDimension)) {
      trackSizing.runTrackSizingInOneAxis(gridDimension);
    }
  }

  const auto distribution = trackSizing.calculateContentDistribution(
      gridDimension,
      containerGridAxisSize - trackSizing.getTotalBaseSize(gridDimension));
  std::vector<float> trackOffsets(trackCount);
  float trackOffset = distribution.startOffset;
  for (size_t i = 0; i < trackCount; i++) {
    trackOffsets[i] = trackOffset;
    trackOffset += laneTracks[i].baseSize + distribution.effectiveGap;
  }
  // The size of the grid area that `span` tracks from `start` make
  const auto areaSize = [&](size_t start, size_t span) {
    const size_t last = start + span - 1;
    return trackOffsets[last] + laneTracks[last].baseSize - trackOffsets[start];
  };

  // Step 3: Place the items along the stacking axis. Each track has a
  // running position, where its last item ends. An item goes at the largest
  // running position of the tracks it spans, and one that is not placed in
  // the grid axis takes the tracks where that is smallest. Among tracks
  // that are equally good it takes the first after the item before it, so
  // that items fill a row of equal tracks in order.
  const float stackingGap = style.computeGapForDimension(
      stackingDimension,
      lanesAreColumns ? containerInnerHeight : containerInnerWidth);
  // The second half is for the largest position of each span of tracks
  std::vector<float> positions(2 * trackCount, 0.0f);
  const auto runningPositions = std::span{positions}.first(trackCount);
  std::vector<float> itemPositions;
  itemPositions.reserve(items.size());
  std::vector<float> itemEnds;
  itemEnds.reserve(items.size());
  size_t cursor = 0;
  float stackingSize = 0.0f;
  const auto positionAt = [&](size_t start, size_t span) {
    return *std::max_element(
        runningPositions.begin() + static_cast<ptrdiff_t>(start),
        runningPositions.begin() + static_cast<ptrdiff_t>(start + span));
  };
  for (auto& item : items) {
    if (item.isAutoPlaced) {
      item.start = findLane(
          runningPositions,
          item.span,
          cursor,
          std::span{positions}.last(trackCount));
      cursor = item.start + item.span;
    }
    const float position = positionAt(item.start, item.span);
    itemPositions.push_back(position);

    const float gridAxisAreaSize = areaSize(item.start, item.span);
    const auto constraints = trackSizing.calculateItemConstraints(
        GridItem(0, 1, 0, 1, item.node),
        lanesAreColumns ? gridAxisAreaSize : YGUndefined,
        lanesAreColumns ? YGUndefined : gridAxisAreaSize);
    calculateLayoutInternal(
        item.node,
        constraints.width,
        constraints.height,
        direction,
        constraints.widthSizingMode,
        constraints.heightSizingMode,
        constraints.containingBlockWidth,
        constraints.containingBlockHeight,
        false,
        LayoutPassReason::kMeasureChild,
        layoutMarkerData,
        depth,
        generationCount);
    const float itemEnd = position +
        item.node->getLayout().measuredDimension(stackingDimension) +
        item.node->style().computeMarginForAxis(
            lanesAreColumns ? FlexDirection::Column : FlexDirection::Row,
            constraints.containingBlockWidth);
    std::fill(
        runningPositions.begin() + static_cast<ptrdiff_t>(item.start),
        runningPositions.begin() +
            static_cast<ptrdiff_t>(item.start + item.span),
        itemEnd + stackingGap);
    itemEnds.push_back(itemEnd);
    stackingSize = std::max(stackingSize, itemEnd);
  }

  // A container sized by its content has no definite block size while its
  // items are aligned, whatever its min-height and max-height. Its inline
  // size is resolved first, with min-width and max-width.
  float& containerStackingAxisSize =
      lanesAreColumns ? containerInnerHeight : containerInnerWidth;
  if (yoga::isUndefined(containerStackingAxisSize)) {
    containerStackingAxisSize = lanesAreColumns ? stackingSize
                                                : boundContentBoxAxis(
                                                      node,
                                                      FlexDirection::Row,
                                                      direction,
                                                      stackingSize,
                                                      paddingAndBorderInline,
                                                      ownerWidth,
                                                      ownerWidth);
  }

  node->setLayoutMeasuredDimension(
      boundAxis(
          node,
          FlexDirection::Row,
          direction,
          containerInnerWidth + paddingAndBorderInline,
          ownerWidth,
          ownerWidth),
      Dimension::Width);
  node->setLayoutMeasuredDimension(
      boundAxis(
          node,
          FlexDirection::Column,
          direction,
          containerInnerHeight + paddingAndBorderBlock,
          ownerHeight,
          ownerWidth),
      Dimension::Height);

  if (!performLayout) {
    return;
  }

  // Step 4: Align the items in the stacking axis. An item's alignment
  // container is its margin box and the empty space after it: up to the next
  // item in each of its tracks, less the container's gap. For the last item
  // of a track it is up to the end of the container's content box when the
  // size in the stacking axis is definite, and otherwise up to the end of the
  // longest track. The draft says the longest track in both cases; Chrome and
  // web-platform-tests (grid-lanes/alignment/column-align-items-003.html,
  // whose last item stretches to the end of the content box) differ for a
  // definite size. `center` and `end` move
  // the item into that space. Yoga's `stretch` is also CSS's default,
  // `normal`, which leaves the item at the start.
  std::vector<float> nextPositions(
      trackCount, containerStackingAxisSize + stackingGap);
  for (size_t i = items.size(); i-- > 0;) {
    const auto& item = items[i];
    const auto tracksBegin =
        nextPositions.begin() + static_cast<ptrdiff_t>(item.start);
    const auto tracksEnd = tracksBegin + static_cast<ptrdiff_t>(item.span);
    const float spaceAfter = std::max(
        0.0f,
        *std::min_element(tracksBegin, tracksEnd) - stackingGap - itemEnds[i]);
    std::fill(tracksBegin, tracksEnd, itemPositions[i]);

    const auto& itemStyle = item.node->style();
    const FlexDirection stackingAxis =
        lanesAreColumns ? FlexDirection::Column : FlexDirection::Row;
    const bool startMarginIsAuto =
        itemStyle.inlineStartMarginIsAuto(stackingAxis, direction);
    const bool endMarginIsAuto =
        itemStyle.inlineEndMarginIsAuto(stackingAxis, direction);
    // Auto margins take the space before alignment does
    bool isCentered = startMarginIsAuto && endMarginIsAuto;
    bool isAtEnd = startMarginIsAuto && !endMarginIsAuto;
    const bool hasAutoMargin = startMarginIsAuto || endMarginIsAuto;
    if (!hasAutoMargin && lanesAreColumns) {
      const Align align = resolveChildAlignment(node, item.node);
      isCentered = align == Align::Center;
      isAtEnd = align == Align::FlexEnd || align == Align::End;
    } else if (!hasAutoMargin) {
      const Justify justify = resolveChildJustification(node, item.node);
      isCentered = justify == Justify::Center;
      isAtEnd = justify == Justify::FlexEnd || justify == Justify::End;
    }
    if (isCentered) {
      itemPositions[i] += spaceAfter / 2.0f;
    } else if (isAtEnd) {
      itemPositions[i] += spaceAfter;
    }
  }

  // Step 5: Lay out each item in its grid area, which in the stacking axis
  // starts at the item's position and has no definite size.
  const float leadingPaddingAndBorderInline =
      style.computeInlineStartPaddingAndBorder(
          FlexDirection::Row, direction, ownerWidth);
  const float leadingPaddingAndBorderBlock =
      style.computeInlineStartPaddingAndBorder(
          FlexDirection::Column, direction, ownerWidth);
  for (size_t i = 0; i < items.size(); i++) {
    const auto& item = items[i];
    const float gridAxisStart = trackOffsets[item.start];
    const float gridAxisAreaSize = areaSize(item.start, item.span);
    layoutGridItemInArea(
        node,
        GridItem(0, 1, 0, 1, item.node),
        trackSizing,
        direction,
        leadingPaddingAndBorderInline +
            (lanesAreColumns ? gridAxisStart : itemPositions[i]),
        leadingPaddingAndBorderBlock +
            (lanesAreColumns ? itemPositions[i] : gridAxisStart),
        lanesAreColumns ? gridAxisAreaSize : YGUndefined,
        lanesAreColumns ? YGUndefined : gridAxisAreaSize,
        layoutMarkerData,
        depth,
        generationCount);
    collectHadOverflow(node, item.node);
  }

  if (zeroOutHiddenGridChildren(node, depth)) {
    layoutGridAbsoluteDescendants(
        node,
        direction,
        widthSizingMode,
        availableInnerWidth,
        availableInnerHeight,
        layoutMarkerData,
        depth,
        generationCount,
        nullptr);
  }
}

} // namespace facebook::yoga
