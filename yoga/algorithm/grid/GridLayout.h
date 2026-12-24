/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>
#include <yoga/algorithm/AbsoluteLayout.h>
#include <yoga/algorithm/SizingMode.h>
#include <yoga/algorithm/grid/AutoPlacement.h>
#include <yoga/algorithm/grid/GridTrack.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <yoga/style/GridTrackSize.h>
#include <optional>
#include <vector>

namespace facebook::yoga {

void calculateGridLayoutInternal(
    yoga::Node* node,
    float availableWidth,
    float availableHeight,
    Direction ownerDirection,
    SizingMode widthSizingMode,
    SizingMode heightSizingMode,
    float ownerWidth,
    float ownerHeight,
    bool performLayout,
    LayoutPassReason reason,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount);

class TrackSizing;

// boundAxis() for a content-box size. The min and max dimensions and the
// padding and border floor that boundAxis() applies are border-box sizes.
float boundContentBoxAxis(
    const yoga::Node* node,
    FlexDirection axis,
    Direction direction,
    float contentBoxSize,
    float paddingAndBorder,
    float axisSize,
    float widthSize);

// The tracks of grid-template-columns or grid-template-rows, with the tracks
// of a `repeat(auto-fill, ...)` repeated to fill the container's definite
// size, or else its definite max size. Failing both they cover its definite
// min size, and a container with none of the three repeats them once.
// https://www.w3.org/TR/css-grid-1/#auto-repeat
GridTrackList explicitGridTracks(
    const yoga::Node* node,
    Direction direction,
    Dimension dimension,
    bool sizeIsDefinite,
    float availableInnerSize,
    float paddingAndBorder,
    float ownerSize,
    float ownerWidth);

// Lays out a grid item in its grid area, whose start is given from the
// container's border box, and positions it there by its margins and its
// self-alignment.
void layoutGridItemInArea(
    yoga::Node* node,
    const GridItem& item,
    TrackSizing& trackSizing,
    Direction direction,
    float areaInlineStart,
    float areaBlockStart,
    float containingBlockWidth,
    float containingBlockHeight,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount);

// The lines of one axis of a sized grid, for the areas of its absolute
// children. Lines are counted from 0 at the first explicit one
struct GridAxisLines {
  // The start of each track, then the end of the last one, from the start of
  // the grid
  const std::vector<float>& offsets;
  float gap;
  // From the start of the padding box, in the direction of the lines, to the
  // start of the grid
  float gridStart;
  // The ends of the implicit grid, before auto-fit tracks collapsed
  int32_t firstLine;
  int32_t lastLine;
  // Negative line numbers count back from the last line of the explicit grid
  int32_t explicitLineCount;
  // What collapseEmptyAutoFitTracks returned
  const std::vector<int32_t>& lineAfterCollapse;
};

struct GridLines {
  GridAxisLines columns;
  GridAxisLines rows;
  const GridTemplateAreas& templateAreas;
  bool rightToLeft;
};

// The grid area that the grid-placement properties of an absolutely positioned
// child select as its containing block, or nothing when the child sets none
// (css-grid-1 §9.1)
std::optional<AbsoluteArea> gridAreaOfAbsoluteChild(
    const GridLines& lines,
    const yoga::Node* child,
    float paddingBoxWidth,
    float paddingBoxHeight);

// Zeroes the layout of the hidden children of a grid container and lays out
// the absolutely positioned descendants that it is the containing block of.
// Without lines, the containing block of each one is the padding box
void layoutGridAbsoluteDescendants(
    yoga::Node* node,
    Direction direction,
    SizingMode widthSizingMode,
    float availableInnerWidth,
    float availableInnerHeight,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount,
    const GridLines* lines);

struct GridTracks {
  std::vector<GridTrack> columnTracks;
  std::vector<GridTrack> rowTracks;
};
// The tracks of the implicit grid: the explicit tracks, with any auto-fill
// repetitions expanded, and the implicit ones that placement added on either
// side
GridTracks createGridTracks(
    yoga::Node* node,
    const ResolvedAutoPlacement& autoPlacement,
    const GridTrackList& explicitColumns,
    const GridTrackList& explicitRows);

} // namespace facebook::yoga
