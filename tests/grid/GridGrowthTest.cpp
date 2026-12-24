/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The cost of one grid item must not grow with the number of items or tracks.
// The benchmark compares a change with its base, so it cannot show such a cost
// when both have it.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "../util/AllocationCounter.h"
#include "../util/InstructionCounter.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

using facebook::yoga::test::countAllocations;
using facebook::yoga::test::countInstructions;

namespace {

using NodeOwner = std::unique_ptr<YGNode, decltype(&YGNodeFreeRecursive)>;

YGConfigRef lanesConfig() {
  static const std::unique_ptr<YGConfig, decltype(&YGConfigFree)> config = [] {
    const YGConfigRef lanes = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        lanes, YGExperimentalFeatureGridLanes, true);
    YGConfigSetPointScaleFactor(lanes, 0);
    return std::unique_ptr<YGConfig, decltype(&YGConfigFree)>{
        lanes, &YGConfigFree};
  }();
  return config.get();
}

NodeOwner gridOf(YGDisplay display = YGDisplayGrid) {
  NodeOwner grid{YGNodeNewWithConfig(lanesConfig()), &YGNodeFreeRecursive};
  YGNodeStyleSetDisplay(grid.get(), display);
  return grid;
}

YGNodeRef addItem(const NodeOwner& grid) {
  const YGNodeRef item = YGNodeNewWithConfig(lanesConfig());
  YGNodeInsertChild(grid.get(), item, YGNodeGetChildCount(grid.get()));
  return item;
}

void setColumns(
    const NodeOwner& grid,
    size_t count,
    YGGridTrackType type,
    float value) {
  YGNodeStyleSetGridTemplateColumnsCount(grid.get(), count);
  for (size_t i = 0; i < count; i++) {
    YGNodeStyleSetGridTemplateColumn(grid.get(), i, type, value);
  }
}

// `gridWith` builds a grid of n items. The first layout of eight times as many
// items may cost twice as much for each one.
void expectSameCostPerItem(const std::function<NodeOwner(size_t)>& gridWith) {
  const auto costPerItem = [&](size_t count) -> std::optional<double> {
    const auto grid = gridWith(count);
    const auto instructions = countInstructions([&] {
      YGNodeCalculateLayout(
          grid.get(), YGUndefined, YGUndefined, YGDirectionLTR);
    });
    if (!instructions) {
      return std::nullopt;
    }
    return static_cast<double>(*instructions) / static_cast<double>(count);
  };
  // The first count of a process also pays what is done once
  costPerItem(250);
  const auto few = costPerItem(250);
  const auto many = costPerItem(2000);
  if (!few || !many) {
    GTEST_SKIP() << "needs a counter of instructions";
  }
  EXPECT_LT(*many, 2 * *few);
}

} // namespace

TEST(GridGrowthTest, one_row_of_many_columns) {
  expectSameCostPerItem([](size_t count) {
    auto grid = gridOf();
    setColumns(grid, count, YGGridTrackTypePoints, 10);
    for (size_t i = 0; i < count; i++) {
      addItem(grid);
    }
    return grid;
  });
}

TEST(GridGrowthTest, dense_gallery_without_an_item_of_one_cell) {
  expectSameCostPerItem([](size_t count) {
    auto grid = gridOf();
    setColumns(grid, 6, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridAutoFlow(grid.get(), YGGridAutoFlowRowDense);
    for (size_t i = 0; i < count; i++) {
      const YGNodeRef item = addItem(grid);
      if (i % 3 != 0) {
        YGNodeStyleSetGridColumnEndSpan(item, 2);
      }
      if (i % 3 != 1) {
        YGNodeStyleSetGridRowEndSpan(item, 2);
      }
    }
    return grid;
  });
}

// The large item is the only one of its kind, and its search is over
TEST(GridGrowthTest, dense_items_after_a_large_one) {
  expectSameCostPerItem([](size_t count) {
    auto grid = gridOf();
    setColumns(grid, 6, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridAutoFlow(grid.get(), YGGridAutoFlowRowDense);
    for (size_t i = 0; i < count; i++) {
      const YGNodeRef item = addItem(grid);
      YGNodeStyleSetGridColumnEndSpan(item, i == 0 ? 4 : 2);
      YGNodeStyleSetGridRowEndSpan(item, i == 0 ? 1 : 2);
    }
    return grid;
  });
}

// A table whose cells give only their row, beside an item of all the rows
TEST(GridGrowthTest, cells_locked_to_rows_beside_a_tall_item) {
  constexpr size_t kColumns = 10;
  expectSameCostPerItem([](size_t count) {
    auto grid = gridOf();
    const YGNodeRef tall = addItem(grid);
    YGNodeStyleSetGridRowStart(tall, 1);
    YGNodeStyleSetGridRowEndSpan(tall, static_cast<int>(count / kColumns));
    for (size_t i = 1; i < count; i++) {
      YGNodeStyleSetGridRowStart(
          addItem(grid), static_cast<int>(i / kColumns) + 1);
    }
    return grid;
  });
}

TEST(GridGrowthTest, dense_items_locked_to_columns) {
  expectSameCostPerItem([](size_t count) {
    auto grid = gridOf();
    setColumns(grid, 7, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridAutoFlow(grid.get(), YGGridAutoFlowRowDense);
    for (size_t i = 0; i < count; i++) {
      YGNodeStyleSetGridColumnStart(
          addItem(grid), static_cast<int>(1 + i * 5 % 7));
    }
    return grid;
  });
}

// Every item can go in every lane. Counts bytes too, which every platform can.
TEST(GridGrowthTest, lanes_with_many_tracks) {
  const auto costWith = [](size_t trackCount) {
    const auto lanes = gridOf(YGDisplayGridLanes);
    setColumns(lanes, trackCount, YGGridTrackTypeFr, 1);
    for (size_t i = 0; i < 300; i++) {
      const YGNodeRef item = addItem(lanes);
      // Four kinds that do not cover each other. In each, most items cover the
      // one before, and the last ones are covered
      YGNodeStyleSetGridColumnEndSpan(item, static_cast<int>(1 + i % 4));
      YGNodeStyleSetMinWidth(item, static_cast<float>(i % 200));
      YGNodeStyleSetHeight(item, static_cast<float>(i % 11));
    }
    std::optional<uint64_t> instructions;
    const auto allocations = countAllocations([&] {
      instructions = countInstructions([&] {
        YGNodeCalculateLayout(lanes.get(), 5000, YGUndefined, YGDirectionLTR);
      });
    });
    return std::pair{instructions, allocations.bytes};
  };
  const auto [fewInstructions, fewBytes] = costWith(6);
  const auto [manyInstructions, manyBytes] = costWith(24);
  EXPECT_LT(manyBytes, 2 * fewBytes);
  if (fewInstructions && manyInstructions) {
    EXPECT_LT(*manyInstructions, 2 * *fewInstructions);
  }
}

// A content that no track takes is measured once, to lay the item out
TEST(GridGrowthTest, lanes_measure_only_what_a_track_takes) {
  // Two items of one span with several places, so that one could cover the
  // other
  const auto measuresOf = [](const NodeOwner& lanes, int span, bool isSized) {
    std::array<int, 2> measureCounts{};
    for (int& measureCount : measureCounts) {
      const YGNodeRef item = addItem(lanes);
      YGNodeStyleSetGridColumnEndSpan(item, span);
      if (isSized) {
        YGNodeStyleSetWidth(item, 40);
      }
      YGNodeSetContext(item, &measureCount);
      YGNodeSetMeasureFunc(
          item,
          [](YGNodeConstRef node, float, YGMeasureMode, float, YGMeasureMode) {
            ++*static_cast<int*>(YGNodeGetContext(node));
            return YGSize{50, 10};
          });
    }
    YGNodeCalculateLayout(lanes.get(), 300, YGUndefined, YGDirectionLTR);
    return measureCounts;
  };

  // An item of several tracks has no automatic minimum size if one of them is
  // flexible (css-grid-1 §6.6)
  const auto flexible = gridOf(YGDisplayGridLanes);
  YGNodeStyleSetGridTemplateColumnsCount(flexible.get(), 4);
  YGNodeStyleSetGridTemplateColumn(
      flexible.get(), 0, YGGridTrackTypePoints, 100);
  YGNodeStyleSetGridTemplateColumn(flexible.get(), 1, YGGridTrackTypeAuto, 0);
  YGNodeStyleSetGridTemplateColumn(flexible.get(), 2, YGGridTrackTypeFr, 1);
  YGNodeStyleSetGridTemplateColumn(
      flexible.get(), 3, YGGridTrackTypePoints, 10);
  EXPECT_EQ(measuresOf(flexible, 3, false), (std::array<int, 2>{1, 1}));

  const auto fixed = gridOf(YGDisplayGridLanes);
  setColumns(fixed, 3, YGGridTrackTypePoints, 100);
  // Not even the size that an item states
  EXPECT_EQ(measuresOf(fixed, 1, true), (std::array<int, 2>{1, 1}));
}

// The first item has the larger content, and the second one still sets the size
// of every track, by its minimum or, a float apart, by its margin
TEST(GridGrowthTest, lanes_count_an_item_that_only_looks_covered) {
  struct Item {
    float content;
    float minWidth;
    float margin;
    bool isScrollable;
  };
  struct Case {
    const char* name;
    std::array<Item, 2> items;
    float largestTrack; // or undefined
    float trackWidth;
  };
  const std::array<Case, 3> cases = {{
      {"a minimum",
       {{{80, YGUndefined, 0, true}, {40, 50, 0, true}}},
       YGUndefined,
       50},
      {"an automatic minimum",
       {{{80, YGUndefined, 0, true}, {40, YGUndefined, 0, false}}},
       YGUndefined,
       40},
      // The limit less this margin plus it is a float more than the limit
      {"another margin in a track with a limit",
       {{{80, YGUndefined, 5, false}, {60, YGUndefined, 2.1f, false}}},
       12.8f,
       12.8f - 2.1f + 2.1f},
  }};
  for (const auto& test : cases) {
    SCOPED_TRACE(test.name);
    const auto lanes = gridOf(YGDisplayGridLanes);
    YGNodeStyleSetGridTemplateColumnsCount(lanes.get(), 2);
    std::array<YGNodeRef, 2> tracks{};
    for (size_t track = 0; track < tracks.size(); track++) {
      if (YGFloatIsUndefined(test.largestTrack)) {
        YGNodeStyleSetGridTemplateColumn(
            lanes.get(), track, YGGridTrackTypeAuto, 0);
      } else {
        YGNodeStyleSetGridTemplateColumnMinMax(
            lanes.get(),
            track,
            YGGridTrackTypeAuto,
            0,
            YGGridTrackTypePoints,
            test.largestTrack);
      }
      tracks[track] = addItem(lanes);
      YGNodeStyleSetOverflow(tracks[track], YGOverflowHidden);
      YGNodeStyleSetGridColumnStart(tracks[track], static_cast<int>(track) + 1);
    }
    for (const auto& item : test.items) {
      const YGNodeRef unplaced = addItem(lanes);
      const YGNodeRef content = YGNodeNewWithConfig(lanesConfig());
      YGNodeStyleSetWidth(content, item.content);
      YGNodeInsertChild(unplaced, content, 0);
      YGNodeStyleSetMinWidth(unplaced, item.minWidth);
      YGNodeStyleSetMargin(unplaced, YGEdgeLeft, item.margin);
      if (item.isScrollable) {
        YGNodeStyleSetOverflow(unplaced, YGOverflowScroll);
      }
    }
    YGNodeCalculateLayout(lanes.get(), 20, YGUndefined, YGDirectionLTR);
    for (const YGNodeRef track : tracks) {
      EXPECT_EQ(YGNodeLayoutGetWidth(track), test.trackWidth);
    }
  }
}

// Nothing takes the content of the items of three tracks, because one of them
// is flexible, and the automatic track takes that of the items of two
TEST(GridGrowthTest, lanes_take_other_contributions_for_each_span) {
  const auto lanes = gridOf(YGDisplayGridLanes);
  YGNodeStyleSetGridTemplateColumnsCount(lanes.get(), 4);
  YGNodeStyleSetGridTemplateColumn(lanes.get(), 0, YGGridTrackTypeAuto, 0);
  YGNodeStyleSetGridTemplateColumn(lanes.get(), 1, YGGridTrackTypePoints, 10);
  YGNodeStyleSetGridTemplateColumn(lanes.get(), 2, YGGridTrackTypeFr, 1);
  YGNodeStyleSetGridTemplateColumn(lanes.get(), 3, YGGridTrackTypePoints, 10);
  const YGNodeRef track = addItem(lanes);
  YGNodeStyleSetGridColumnStart(track, 1);
  for (const auto& [span, width] :
       {std::pair{3, 90.0f},
        std::pair{3, 20.0f},
        std::pair{2, 40.0f},
        std::pair{2, 80.0f}}) {
    const YGNodeRef item = addItem(lanes);
    YGNodeStyleSetGridColumnEndSpan(item, span);
    const YGNodeRef content = YGNodeNewWithConfig(lanesConfig());
    YGNodeStyleSetWidth(content, width);
    YGNodeInsertChild(item, content, 0);
  }
  YGNodeCalculateLayout(lanes.get(), 300, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetWidth(track), 70);
}

// An item of one track sets the size of a track by itself, and one of two
// tracks shares its content between two
TEST(GridGrowthTest, lanes_compare_only_items_of_one_span) {
  const auto lanes = gridOf(YGDisplayGridLanes);
  setColumns(lanes, 3, YGGridTrackTypeAuto, 0);
  YGNodeStyleSetJustifyContent(lanes.get(), YGJustifyFlexStart);
  const YGNodeRef track = addItem(lanes);
  YGNodeStyleSetGridColumnStart(track, 1);
  for (const int span : {2, 2, 1, 1}) {
    const YGNodeRef item = addItem(lanes);
    YGNodeStyleSetGridColumnEndSpan(item, span);
    const YGNodeRef content = YGNodeNewWithConfig(lanesConfig());
    YGNodeStyleSetWidth(content, 80);
    YGNodeInsertChild(item, content, 0);
  }
  YGNodeCalculateLayout(lanes.get(), 300, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetWidth(track), 80);
}

// The first and the last track are taken, so the item of three tracks fits
// between them and starts where they do
TEST(GridGrowthTest, lanes_search_exactly_as_many_tracks_as_an_item_spans) {
  const auto lanes = gridOf(YGDisplayGridLanes);
  setColumns(lanes, 5, YGGridTrackTypePoints, 10);
  for (const auto& [track, height] : {std::pair{1, 50.0f}, {5, 20.0f}}) {
    const YGNodeRef taken = addItem(lanes);
    YGNodeStyleSetGridColumnStart(taken, track);
    YGNodeStyleSetHeight(taken, height);
  }
  const YGNodeRef item = addItem(lanes);
  YGNodeStyleSetGridColumnEndSpan(item, 3);
  YGNodeCalculateLayout(lanes.get(), 50, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetLeft(item), 10);
  EXPECT_EQ(YGNodeLayoutGetTop(item), 0);
}

// Lanes size their tracks as a grid does that has every item without a lane
// once in each place it could take (css-grid-3 §3.4). Such a grid is the slow
// way to do it. An empty item locked to each track shows its size.
TEST(GridGrowthTest, lanes_size_tracks_as_a_grid_with_every_place_taken) {
  std::mt19937 random(20261223);
  const auto below = [&](uint32_t limit) {
    return static_cast<int>(random() % limit);
  };
  const auto setTrack = [&](YGNodeRef container, size_t index, int kind) {
    const float size = 10.0f * static_cast<float>(1 + kind % 5);
    switch (kind % 7) {
      case 0:
        return YGNodeStyleSetGridTemplateColumn(
            container, index, YGGridTrackTypePoints, size);
      case 1:
        return YGNodeStyleSetGridTemplateColumn(
            container, index, YGGridTrackTypeAuto, 0);
      case 2:
        return YGNodeStyleSetGridTemplateColumn(
            container, index, YGGridTrackTypeFr, 1);
      case 3:
        return YGNodeStyleSetGridTemplateColumn(
            container, index, YGGridTrackTypeMaxContent, 0);
      case 4:
        return YGNodeStyleSetGridTemplateColumn(
            container, index, YGGridTrackTypeFitContent, size);
      case 5:
        return YGNodeStyleSetGridTemplateColumnMinMax(
            container,
            index,
            YGGridTrackTypePoints,
            size,
            YGGridTrackTypeFr,
            1);
      default:
        return YGNodeStyleSetGridTemplateColumnMinMax(
            container,
            index,
            YGGridTrackTypeAuto,
            0,
            YGGridTrackTypePoints,
            size);
    }
  };

  struct Item {
    int span;
    float content;
    float width;
    float minWidth;
    float maxWidth;
    float margin;
    float padding;
    bool isScrollable;
  };
  const auto setStyle = [](YGNodeRef node, const Item& item) {
    YGNodeSetContext(node, const_cast<Item*>(&item));
    YGNodeSetMeasureFunc(
        node,
        [](YGNodeConstRef measured,
           float width,
           YGMeasureMode mode,
           float,
           YGMeasureMode) {
          const float content =
              static_cast<const Item*>(YGNodeGetContext(measured))->content;
          return YGSize{
              mode == YGMeasureModeExactly      ? width
                  : mode == YGMeasureModeAtMost ? std::min(width, content)
                                                : content,
              10};
        });
    YGNodeStyleSetWidth(node, item.width);
    YGNodeStyleSetMinWidth(node, item.minWidth);
    YGNodeStyleSetMaxWidth(node, item.maxWidth);
    YGNodeStyleSetMargin(node, YGEdgeLeft, item.margin);
    YGNodeStyleSetPadding(node, YGEdgeRight, item.padding);
    if (item.isScrollable) {
      YGNodeStyleSetOverflow(node, YGOverflowScroll);
    }
  };

  for (int tree = 0; tree < 60; tree++) {
    SCOPED_TRACE(tree);
    const auto trackCount = static_cast<size_t>(1 + below(7));
    const auto lanes = gridOf(YGDisplayGridLanes);
    const auto grid = gridOf();
    YGNodeStyleSetGridTemplateColumnsCount(lanes.get(), trackCount);
    YGNodeStyleSetGridTemplateColumnsCount(grid.get(), trackCount);
    for (size_t track = 0; track < trackCount; track++) {
      const int kind = below(35);
      setTrack(lanes.get(), track, kind);
      setTrack(grid.get(), track, kind);
    }
    std::vector<YGNodeRef> lanesTracks;
    std::vector<YGNodeRef> gridTracks;
    for (size_t track = 0; track < trackCount; track++) {
      lanesTracks.push_back(addItem(lanes));
      gridTracks.push_back(addItem(grid));
      for (const YGNodeRef item : {lanesTracks.back(), gridTracks.back()}) {
        YGNodeStyleSetOverflow(item, YGOverflowHidden);
        YGNodeStyleSetGridColumnStart(item, static_cast<int>(track) + 1);
      }
      YGNodeStyleSetGridRowStart(gridTracks.back(), 1);
    }

    std::vector<Item> items(static_cast<size_t>(1 + below(10)));
    int row = 2;
    for (auto& item : items) {
      const auto sizeOrNone = [&](uint32_t oneIn) {
        return below(oneIn) == 0 ? static_cast<float>(below(90)) : YGUndefined;
      };
      item = {
          .span =
              below(3) == 0 ? 1 + below(static_cast<uint32_t>(trackCount)) : 1,
          .content = static_cast<float>(below(120)),
          .width = sizeOrNone(4),
          .minWidth = sizeOrNone(4),
          .maxWidth = sizeOrNone(4),
          .margin = static_cast<float>(below(3) == 0 ? below(9) - 3 : 0),
          .padding = static_cast<float>(below(4) == 0 ? below(40) : 0),
          .isScrollable = below(5) == 0};
      const YGNodeRef unplaced = addItem(lanes);
      setStyle(unplaced, item);
      YGNodeStyleSetGridColumnEndSpan(unplaced, item.span);
      for (int start = 1; start + item.span <= static_cast<int>(trackCount) + 1;
           start++) {
        const YGNodeRef placed = addItem(grid);
        setStyle(placed, item);
        YGNodeStyleSetGridColumnStart(placed, start);
        YGNodeStyleSetGridColumnEndSpan(placed, item.span);
        YGNodeStyleSetGridRowStart(placed, row++);
      }
    }

    const float width =
        below(2) == 0 ? YGUndefined : static_cast<float>(50 + below(500));
    YGNodeCalculateLayout(lanes.get(), width, YGUndefined, YGDirectionLTR);
    YGNodeCalculateLayout(grid.get(), width, YGUndefined, YGDirectionLTR);
    for (size_t track = 0; track < trackCount; track++) {
      SCOPED_TRACE(track);
      ASSERT_EQ(
          YGNodeLayoutGetLeft(lanesTracks[track]),
          YGNodeLayoutGetLeft(gridTracks[track]));
      ASSERT_EQ(
          YGNodeLayoutGetWidth(lanesTracks[track]),
          YGNodeLayoutGetWidth(gridTracks[track]));
    }
  }
}
