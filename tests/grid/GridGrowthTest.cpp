/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The cost of one grid item must not grow with the number of items.
// The benchmark compares a change with its base, so it cannot show such a cost
// when both have it.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "../util/InstructionCounter.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>

using facebook::yoga::test::countInstructions;

namespace {

using NodeOwner = std::unique_ptr<YGNode, decltype(&YGNodeFreeRecursive)>;

NodeOwner gridOf() {
  NodeOwner grid{YGNodeNew(), &YGNodeFreeRecursive};
  YGNodeStyleSetDisplay(grid.get(), YGDisplayGrid);
  return grid;
}

YGNodeRef addItem(const NodeOwner& grid) {
  const YGNodeRef item = YGNodeNew();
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
