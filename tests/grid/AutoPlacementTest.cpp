/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/algorithm/grid/AutoPlacement.h>
#include <yoga/algorithm/grid/LinePlacement.h>
#include <yoga/node/Node.h>
#include <yoga/style/GridTrackSize.h>
#include <yoga/style/StyleLength.h>

#include <algorithm>
#include <memory>
#include <random>
#include <vector>

using namespace facebook::yoga;

class GridAutoplacementTest : public ::testing::Test {
 protected:
  void SetUp() override {
    gridContainer = new Node();
    gridContainer->style().setDisplay(Display::Grid);
  }

  void TearDown() override {
    for (auto* item : gridContainer->getChildren()) {
      delete item;
    }
    delete gridContainer;
  }

  Node* gridContainer{nullptr};

  // Places the items of a container whose track lists have no auto-repeat
  AutoPlacement performAutoPlacement() const {
    const auto& style = gridContainer->style();
    return AutoPlacement::performAutoPlacement(
        gridContainer,
        style.gridTemplateColumns().size(),
        style.gridTemplateRows().size());
  }

  Node* createGridItem(
      GridLine columnStart = GridLine::auto_(),
      GridLine columnEnd = GridLine::auto_(),
      GridLine rowStart = GridLine::auto_(),
      GridLine rowEnd = GridLine::auto_()) {
    auto item = new Node();
    item->style().setGridColumnStart(columnStart);
    item->style().setGridColumnEnd(columnEnd);
    item->style().setGridRowStart(rowStart);
    item->style().setGridRowEnd(rowEnd);
    gridContainer->insertChild(item, gridContainer->getChildren().size());
    return item;
  }
};

TEST_F(GridAutoplacementTest, places_items_with_definite_positions) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(3),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));
  createGridItem(
      GridLine::fromInteger(2),
      GridLine::fromInteger(4),
      GridLine::fromInteger(2),
      GridLine::fromInteger(3));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;
  ASSERT_EQ(placements.size(), 2);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 2);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);

  EXPECT_EQ(placements[1].columnStart, 1);
  EXPECT_EQ(placements[1].columnEnd, 3);
  EXPECT_EQ(placements[1].rowStart, 1);
  EXPECT_EQ(placements[1].rowEnd, 2);
}

TEST_F(GridAutoplacementTest, places_items_with_definite_row_auto_column) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(3),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  createGridItem(
      GridLine::auto_(),
      GridLine::auto_(),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;
  ASSERT_EQ(placements.size(), 2);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 2);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);
  EXPECT_EQ(placements[1].columnStart, 2);
  EXPECT_EQ(placements[1].columnEnd, 3);
  EXPECT_EQ(placements[1].rowStart, 0);
  EXPECT_EQ(placements[1].rowEnd, 1);
}

TEST_F(GridAutoplacementTest, handles_overlapping_definite_row_items) {
  createGridItem(
      GridLine::auto_(),
      GridLine::span(2),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));
  createGridItem(
      GridLine::auto_(),
      GridLine::span(2),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 2);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 2);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);

  EXPECT_EQ(placements[1].columnStart, 2);
  EXPECT_EQ(placements[1].columnEnd, 4);
  EXPECT_EQ(placements[1].rowStart, 0);
  EXPECT_EQ(placements[1].rowEnd, 1);
}

TEST_F(GridAutoplacementTest, places_auto_positioned_items) {
  createGridItem();
  createGridItem();

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 2);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 1);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);

  EXPECT_EQ(placements[1].columnStart, 0);
  EXPECT_EQ(placements[1].columnEnd, 1);
  EXPECT_EQ(placements[1].rowStart, 1);
  EXPECT_EQ(placements[1].rowEnd, 2);
}

TEST_F(GridAutoplacementTest, handles_large_spans) {
  createGridItem(GridLine::auto_(), GridLine::span(5));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 1);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 5);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);
}

TEST_F(GridAutoplacementTest, places_items_with_definite_column_auto_row) {
  createGridItem(
      GridLine::fromInteger(2),
      GridLine::fromInteger(4),
      GridLine::auto_(),
      GridLine::auto_());

  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(2),
      GridLine::auto_(),
      GridLine::auto_());

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 2);

  EXPECT_EQ(placements[0].columnStart, 1);
  EXPECT_EQ(placements[0].columnEnd, 3);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);

  EXPECT_EQ(placements[1].columnStart, 0);
  EXPECT_EQ(placements[1].columnEnd, 1);
  EXPECT_EQ(placements[1].rowStart, 1);
  EXPECT_EQ(placements[1].rowEnd, 2);
}

TEST_F(GridAutoplacementTest, avoids_overlaps_with_definite_column_items) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(3),
      GridLine::fromInteger(1),
      GridLine::fromInteger(3));

  createGridItem(
      GridLine::fromInteger(2),
      GridLine::fromInteger(3),
      GridLine::auto_(),
      GridLine::auto_());

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 2);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 2);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 2);

  EXPECT_EQ(placements[1].columnStart, 1);
  EXPECT_EQ(placements[1].columnEnd, 2);
  EXPECT_EQ(placements[1].rowStart, 2);
  EXPECT_EQ(placements[1].rowEnd, 3);
}

TEST_F(GridAutoplacementTest, handles_mixed_positioning_strategies) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(2),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  createGridItem(
      GridLine::auto_(),
      GridLine::span(2),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  createGridItem();

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 3);

  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 1);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);

  EXPECT_EQ(placements[1].columnStart, 1);
  EXPECT_EQ(placements[1].columnEnd, 3);
  EXPECT_EQ(placements[1].rowStart, 0);
  EXPECT_EQ(placements[1].rowEnd, 1);

  EXPECT_EQ(placements[2].columnStart, 0);
  EXPECT_EQ(placements[2].columnEnd, 1);
  EXPECT_EQ(placements[2].rowStart, 1);
  EXPECT_EQ(placements[2].rowEnd, 2);
}

TEST_F(GridAutoplacementTest, handles_negative_grid_line_references_simple) {
  std::vector<GridTrackSize> columns = {
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f)};
  gridContainer->style().setGridTemplateColumns(std::move(columns));
  createGridItem(GridLine::fromInteger(-1), GridLine::fromInteger(-2));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 1);
  EXPECT_EQ(placements[0].columnStart, 2);
  EXPECT_EQ(placements[0].columnEnd, 3);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);
}

TEST_F(GridAutoplacementTest, handles_negative_grid_line_references) {
  std::vector<GridTrackSize> columns = {
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f)};
  gridContainer->style().setGridTemplateColumns(std::move(columns));

  // .one { grid-column-start: -5; grid-column-end: -4; }
  auto node1 =
      createGridItem(GridLine::fromInteger(-5), GridLine::fromInteger(-4));

  // .two { grid-column-start: 1; grid-column-end: 2; grid-row-start: 1;
  // grid-row-end: 2; }
  auto node2 = createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(2),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto node3 = createGridItem();
  auto node4 = createGridItem();
  auto node5 = createGridItem();

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 5);

  for (auto placement : placements) {
    if (placement.node == node1) {
      EXPECT_EQ(placement.columnStart, -1);
      EXPECT_EQ(placement.columnEnd, 0);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node2) {
      EXPECT_EQ(placement.columnStart, 0);
      EXPECT_EQ(placement.columnEnd, 1);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node3) {
      EXPECT_EQ(placement.columnStart, 1);
      EXPECT_EQ(placement.columnEnd, 2);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node4) {
      EXPECT_EQ(placement.columnStart, 2);
      EXPECT_EQ(placement.columnEnd, 3);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node5) {
      EXPECT_EQ(placement.columnStart, -1);
      EXPECT_EQ(placement.columnEnd, 0);
      EXPECT_EQ(placement.rowStart, 1);
      EXPECT_EQ(placement.rowEnd, 2);
    }
  }
}

TEST_F(GridAutoplacementTest, same_start_and_end_line_spans_one_track) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(1),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 1);
  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 1);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);
}

TEST_F(
    GridAutoplacementTest,
    handles_negative_grid_lines_with_row_positioning) {
  std::vector<GridTrackSize> columns = {
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f)};
  gridContainer->style().setGridTemplateColumns(std::move(columns));

  // .one { grid-column-start: -5; grid-column-end: -4; grid-row-start: 2;
  // grid-row-end: 3; }
  auto node1 = createGridItem(
      GridLine::fromInteger(-5),
      GridLine::fromInteger(-4),
      GridLine::fromInteger(2),
      GridLine::fromInteger(3));

  // .two { grid-row-start: 1; grid-row-end: 2; }
  auto node2 = createGridItem(
      GridLine::auto_(),
      GridLine::auto_(),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto node3 = createGridItem();
  auto node4 = createGridItem();
  auto node5 = createGridItem();

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 5);

  for (auto placement : placements) {
    if (placement.node == node1) {
      EXPECT_EQ(placement.columnStart, -1);
      EXPECT_EQ(placement.columnEnd, 0);
      EXPECT_EQ(placement.rowStart, 1);
      EXPECT_EQ(placement.rowEnd, 2);
    } else if (placement.node == node2) {
      EXPECT_EQ(placement.columnStart, -1);
      EXPECT_EQ(placement.columnEnd, 0);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node3) {
      EXPECT_EQ(placement.columnStart, 0);
      EXPECT_EQ(placement.columnEnd, 1);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node4) {
      EXPECT_EQ(placement.columnStart, 1);
      EXPECT_EQ(placement.columnEnd, 2);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node5) {
      EXPECT_EQ(placement.columnStart, 2);
      EXPECT_EQ(placement.columnEnd, 3);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    }
  }
}

TEST_F(GridAutoplacementTest, skips_past_large_blocking_items) {
  auto largeItem = createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(6),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto autoItem1 = createGridItem(
      GridLine::auto_(),
      GridLine::auto_(),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));
  auto autoItem2 = createGridItem(
      GridLine::auto_(),
      GridLine::auto_(),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 3);

  for (auto placement : placements) {
    if (placement.node == largeItem) {
      EXPECT_EQ(placement.columnStart, 0);
      EXPECT_EQ(placement.columnEnd, 5);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == autoItem1) {
      EXPECT_EQ(placement.columnStart, 5);
      EXPECT_EQ(placement.columnEnd, 6);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == autoItem2) {
      EXPECT_EQ(placement.columnStart, 6);
      EXPECT_EQ(placement.columnEnd, 7);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    }
  }
}

TEST_F(GridAutoplacementTest, skips_past_large_blocking_rows) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(2),
      GridLine::fromInteger(1),
      GridLine::fromInteger(6));

  auto autoItem = createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(2),
      GridLine::auto_(),
      GridLine::auto_());

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 2);

  for (auto placement : placements) {
    if (placement.node == autoItem) {
      EXPECT_EQ(placement.columnStart, 0);
      EXPECT_EQ(placement.columnEnd, 1);
      EXPECT_EQ(placement.rowStart, 5);
      EXPECT_EQ(placement.rowEnd, 6);
    }
  }
}

TEST_F(GridAutoplacementTest, handles_nested_overlapping_items) {
  createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(8),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  createGridItem(
      GridLine::fromInteger(3),
      GridLine::fromInteger(5),
      GridLine::fromInteger(2),
      GridLine::fromInteger(3));

  auto autoItem = createGridItem(
      GridLine::auto_(),
      GridLine::auto_(),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 3);

  for (auto placement : placements) {
    if (placement.node == autoItem) {
      EXPECT_EQ(placement.columnStart, 7);
      EXPECT_EQ(placement.columnEnd, 8);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    }
  }
}

TEST_F(
    GridAutoplacementTest,
    handles_negative_and_positive_grid_lines_auto_row) {
  std::vector<GridTrackSize> columns = {
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f),
      GridTrackSize::length(20.0f)};
  gridContainer->style().setGridTemplateColumns(std::move(columns));

  // .one { grid-column-start: -5; grid-column-end: -4; grid-row-start: 1;
  // grid-row-end: 2; }
  auto node1 = createGridItem(
      GridLine::fromInteger(-5),
      GridLine::fromInteger(-4),
      GridLine::fromInteger(1),
      GridLine::fromInteger(2));

  // .two { grid-column-start: 1; grid-column-end: 2; } (auto rows)
  auto node2 = createGridItem(
      GridLine::fromInteger(1),
      GridLine::fromInteger(2),
      GridLine::auto_(),
      GridLine::auto_());

  auto node3 = createGridItem();
  auto node4 = createGridItem();
  auto node5 = createGridItem();

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;
  ASSERT_EQ(placements.size(), 5);

  for (auto placement : placements) {
    if (placement.node == node1) {
      EXPECT_EQ(placement.columnStart, -1);
      EXPECT_EQ(placement.columnEnd, 0);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node2) {
      EXPECT_EQ(placement.columnStart, 0);
      EXPECT_EQ(placement.columnEnd, 1);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node3) {
      EXPECT_EQ(placement.columnStart, 1);
      EXPECT_EQ(placement.columnEnd, 2);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node4) {
      EXPECT_EQ(placement.columnStart, 2);
      EXPECT_EQ(placement.columnEnd, 3);
      EXPECT_EQ(placement.rowStart, 0);
      EXPECT_EQ(placement.rowEnd, 1);
    } else if (placement.node == node5) {
      EXPECT_EQ(placement.columnStart, -1);
      EXPECT_EQ(placement.columnEnd, 0);
      EXPECT_EQ(placement.rowStart, 1);
      EXPECT_EQ(placement.rowEnd, 2);
    }
  }
}

// grid-column-start: 0 is an invalid line and is treated as auto, so the item
// auto-places at the first cell rather than at an implicit negative column.
TEST_F(GridAutoplacementTest, grid_line_zero_is_treated_as_auto) {
  createGridItem(GridLine::fromInteger(0), GridLine::auto_());

  auto autoPlacementResult = performAutoPlacement();
  auto& placements = autoPlacementResult.gridItems;

  ASSERT_EQ(placements.size(), 1);
  EXPECT_EQ(placements[0].columnStart, 0);
  EXPECT_EQ(placements[0].columnEnd, 1);
  EXPECT_EQ(placements[0].rowStart, 0);
  EXPECT_EQ(placements[0].rowEnd, 1);
}

// Children that are absolutely positioned or display: none are not grid items
TEST_F(GridAutoplacementTest, skips_absolute_and_hidden_children) {
  const auto automatic = GridLine::auto_();
  createGridItem();
  // Their definite columns lie outside the explicit grid and must not extend it
  createGridItem(GridLine::fromInteger(-4), automatic, automatic, automatic)
      ->style()
      .setPositionType(PositionType::Absolute);
  createGridItem(GridLine::fromInteger(4), automatic, automatic, automatic)
      ->style()
      .setDisplay(Display::None);
  createGridItem();
  gridContainer->style().setGridTemplateColumns(
      GridTrackList(2, GridTrackSize::length(10.0f)));

  auto placement = performAutoPlacement();
  ASSERT_EQ(placement.gridItems.size(), 2);
  EXPECT_EQ(placement.minColumnStart, 0);
  EXPECT_EQ(placement.maxColumnEnd, 2);
  EXPECT_EQ(placement.gridItems[0].columnStart, 0);
  EXPECT_EQ(placement.gridItems[1].columnStart, 1);
  EXPECT_EQ(placement.gridItems[1].rowStart, 0);
}

// An item locked to a row goes past the items this step already placed in that
// row, even where an earlier column is free
TEST_F(GridAutoplacementTest, row_locked_items_follow_each_other) {
  gridContainer->style().setGridTemplateColumns(
      GridTrackList(5, GridTrackSize::length(10.0f)));
  const auto row1 = GridLine::fromInteger(1);
  const auto automatic = GridLine::auto_();
  createGridItem(GridLine::fromInteger(2), automatic, row1, automatic);
  createGridItem(GridLine::span(2), automatic, row1, automatic);
  createGridItem(automatic, automatic, row1, automatic);

  auto placement = performAutoPlacement();
  ASSERT_EQ(placement.gridItems.size(), 3);
  // The definite item is placed first, at column 2
  EXPECT_EQ(placement.gridItems[0].columnStart, 1);
  // The span of two fits only after it, at columns 3 and 4
  EXPECT_EQ(placement.gridItems[1].columnStart, 2);
  EXPECT_EQ(placement.gridItems[1].columnEnd, 4);
  // The last item follows the span, although column 1 is free
  EXPECT_EQ(placement.gridItems[2].columnStart, 4);
}

// A search for a free position passes every area in its way, not only the
// first
TEST_F(GridAutoplacementTest, passes_several_areas_in_the_way) {
  const auto automatic = GridLine::auto_();
  const auto line = [](int32_t value) { return GridLine::fromInteger(value); };
  // Two items side by side in row 1, and an item locked to that row
  createGridItem(line(1), automatic, line(1), automatic);
  createGridItem(line(2), automatic, line(1), automatic);
  createGridItem(automatic, automatic, line(1), automatic);
  // Two items stacked in column 5, and an item locked to that column
  createGridItem(line(5), automatic, line(1), automatic);
  createGridItem(line(5), automatic, line(2), automatic);
  createGridItem(line(5), automatic, automatic, automatic);

  auto placement = performAutoPlacement();
  ASSERT_EQ(placement.gridItems.size(), 6);
  // Items come back in the order they are placed: the four definite ones, the
  // row-locked one, then the column-locked one
  EXPECT_EQ(placement.gridItems[4].columnStart, 2);
  EXPECT_EQ(placement.gridItems[4].rowStart, 0);
  EXPECT_EQ(placement.gridItems[5].columnStart, 4);
  EXPECT_EQ(placement.gridItems[5].rowStart, 2);
}

// The bounds are in line numbers relative to the explicit grid, and the items
// of the resolved placement are shifted so that the first implicit line is 0
TEST_F(GridAutoplacementTest, resolved_items_start_at_the_first_implicit_line) {
  gridContainer->style().setGridTemplateColumns(
      GridTrackList(3, GridTrackSize::length(10.0f)));
  gridContainer->style().setGridTemplateRows(
      GridTrackList(1, GridTrackSize::length(10.0f)));
  // Lines -5 and -3 are one track before the explicit columns and rows
  createGridItem(
      GridLine::fromInteger(-5),
      GridLine::fromInteger(-4),
      GridLine::fromInteger(-3),
      GridLine::fromInteger(-2));
  createGridItem(
      GridLine::fromInteger(3),
      GridLine::span(2),
      GridLine::fromInteger(1),
      GridLine::span(2));

  auto placement = performAutoPlacement();
  EXPECT_EQ(placement.minColumnStart, -1);
  EXPECT_EQ(placement.maxColumnEnd, 4);
  EXPECT_EQ(placement.minRowStart, -1);
  EXPECT_EQ(placement.maxRowEnd, 2);

  auto resolved = ResolvedAutoPlacement::resolveGridItemPlacements(
      gridContainer,
      gridContainer->style().gridTemplateColumns().size(),
      gridContainer->style().gridTemplateRows().size());
  ASSERT_EQ(resolved.gridItems.size(), 2);
  EXPECT_EQ(resolved.gridItems[0].columnStart, 0);
  EXPECT_EQ(resolved.gridItems[0].columnEnd, 1);
  EXPECT_EQ(resolved.gridItems[0].rowStart, 0);
  EXPECT_EQ(resolved.gridItems[0].rowEnd, 1);
  EXPECT_EQ(resolved.gridItems[1].columnStart, 3);
  EXPECT_EQ(resolved.gridItems[1].columnEnd, 5);
  EXPECT_EQ(resolved.gridItems[1].rowStart, 1);
  EXPECT_EQ(resolved.gridItems[1].rowEnd, 3);
  EXPECT_EQ(resolved.minColumnStart, -1);
  EXPECT_EQ(resolved.maxRowEnd, 2);
}

// A later item with a definite column before the explicit grid adds an
// implicit column, and an item locked to a row starts there. The later item
// gives only its end line, which is as definite as a start line.
TEST_F(GridAutoplacementTest, row_locked_item_starts_at_first_implicit_column) {
  gridContainer->style().setGridTemplateColumns(
      GridTrackList(2, GridTrackSize::length(10.0f)));
  const auto automatic = GridLine::auto_();
  createGridItem(automatic, automatic, GridLine::fromInteger(1), automatic);
  createGridItem(automatic, GridLine::fromInteger(-3), automatic, automatic);

  auto placement = performAutoPlacement();
  ASSERT_EQ(placement.gridItems.size(), 2);
  EXPECT_EQ(placement.minColumnStart, -1);
  EXPECT_EQ(placement.gridItems[0].columnStart, -1);
  EXPECT_EQ(placement.gridItems[0].rowStart, 0);
  EXPECT_EQ(placement.gridItems[1].columnStart, -1);
  EXPECT_EQ(placement.gridItems[1].rowStart, 1);
}

// A later item with a definite column after the explicit grid widens the rows
// that the cursor fills
TEST_F(GridAutoplacementTest, definite_column_widens_the_grid_for_auto_items) {
  gridContainer->style().setGridTemplateColumns(
      GridTrackList(2, GridTrackSize::length(10.0f)));
  const auto automatic = GridLine::auto_();
  createGridItem();
  createGridItem();
  createGridItem();
  createGridItem(GridLine::fromInteger(4), automatic, automatic, automatic);

  auto placement = performAutoPlacement();
  ASSERT_EQ(placement.gridItems.size(), 4);
  EXPECT_EQ(placement.maxColumnEnd, 4);
  for (int32_t i = 0; i < 3; i++) {
    EXPECT_EQ(placement.gridItems[static_cast<size_t>(i)].columnStart, i);
    EXPECT_EQ(placement.gridItems[static_cast<size_t>(i)].rowStart, 0);
  }
}

namespace {

// The placement algorithm as css-grid-1 §8.5 words it: every search starts
// where the specification says, and tries one track after another against every
// area.
std::vector<AutoPlacement::AutoPlacementItem>
placeOneTrackAtATime(const Node* container, int32_t columns, int32_t rows) {
  struct Item {
    Node* node;
    LinePlacement column;
    LinePlacement row;
    bool hasColumn;
    bool hasRow;
  };
  const auto flow = container->style().gridAutoFlow();
  const bool transposed =
      flow == GridAutoFlow::Column || flow == GridAutoFlow::ColumnDense;
  const bool dense =
      flow == GridAutoFlow::RowDense || flow == GridAutoFlow::ColumnDense;
  if (transposed) {
    std::swap(columns, rows);
  }
  std::vector<Item> items;
  for (Node* child : container->getChildren()) {
    const auto& style = child->style();
    Item item{
        child,
        resolveLinePlacement(
            transposed ? style.gridRowStart() : style.gridColumnStart(),
            transposed ? style.gridRowEnd() : style.gridColumnEnd(),
            columns + 1),
        resolveLinePlacement(
            transposed ? style.gridColumnStart() : style.gridRowStart(),
            transposed ? style.gridColumnEnd() : style.gridRowEnd(),
            rows + 1),
        isDefiniteLine(style.gridColumnStart()) ||
            isDefiniteLine(style.gridColumnEnd()),
        isDefiniteLine(style.gridRowStart()) ||
            isDefiniteLine(style.gridRowEnd())};
    if (transposed) {
      std::swap(item.hasColumn, item.hasRow);
    }
    items.push_back(item);
  }

  std::vector<AutoPlacement::AutoPlacementItem> placed;
  int32_t firstColumn = 0;
  int32_t lastColumn = columns;
  int32_t firstRow = 0;
  const auto isFree = [&](int32_t column, int32_t row, const Item& item) {
    return std::ranges::none_of(placed, [&](const auto& area) {
      return area.rowStart < row + item.row.span && area.rowEnd > row &&
          area.columnStart < column + item.column.span &&
          area.columnEnd > column;
    });
  };
  const auto place = [&](int32_t column, int32_t row, const Item& item) {
    placed.push_back(
        {.columnStart = column,
         .columnEnd = column + item.column.span,
         .rowStart = row,
         .rowEnd = row + item.row.span,
         .node = item.node});
    firstRow = std::min(firstRow, row);
  };

  int32_t widestSpan = 1;
  for (const auto& item : items) {
    if (item.hasColumn) {
      firstColumn = std::min(firstColumn, item.column.start);
      lastColumn = std::max(lastColumn, item.column.end);
    } else {
      widestSpan = std::max(widestSpan, item.column.span);
    }
    if (item.hasColumn && item.hasRow) {
      place(item.column.start, item.row.start, item);
    }
  }
  std::vector<const Item*> lockedToRow;
  for (const auto& item : items) {
    if (!item.hasColumn && item.hasRow) {
      int32_t column = firstColumn;
      if (!dense) {
        for (const auto* earlier : lockedToRow) {
          if (earlier->row.start == item.row.start) {
            const auto area = std::ranges::find(
                placed, earlier->node, &AutoPlacement::AutoPlacementItem::node);
            column = std::max(column, area->columnEnd);
          }
        }
      }
      while (!isFree(column, item.row.start, item)) {
        column++;
      }
      place(column, item.row.start, item);
      lastColumn = std::max(lastColumn, column + item.column.span);
      lockedToRow.push_back(&item);
    }
  }
  lastColumn = std::max(lastColumn, firstColumn + widestSpan);

  const int32_t gridTop = firstRow;
  int32_t column = firstColumn;
  int32_t row = gridTop;
  for (const auto& item : items) {
    if (item.hasRow) {
      continue;
    }
    if (item.hasColumn) {
      row = dense ? gridTop : item.column.start < column ? row + 1 : row;
      column = item.column.start;
      while (!isFree(column, row, item)) {
        row++;
      }
    } else {
      if (dense) {
        column = firstColumn;
        row = gridTop;
      }
      while (column + item.column.span > lastColumn ||
             !isFree(column, row, item)) {
        column++;
        if (column + item.column.span > lastColumn) {
          column = firstColumn;
          row++;
        }
      }
    }
    place(column, row, item);
  }

  if (transposed) {
    for (auto& area : placed) {
      std::swap(area.columnStart, area.rowStart);
      std::swap(area.columnEnd, area.rowEnd);
    }
  }
  return placed;
}

} // namespace

TEST_F(GridAutoplacementTest, searches_find_what_a_track_by_track_one_finds) {
  std::mt19937 random(20261223);
  const auto below = [&](uint32_t limit) {
    return static_cast<int32_t>(random() % limit);
  };
  size_t itemCount = 0;
  for (int tree = 0; tree < 3000; tree++) {
    SCOPED_TRACE(tree);
    gridContainer->style().setGridAutoFlow(static_cast<GridAutoFlow>(below(4)));
    // A large grid has more kinds of item than dense packing follows
    const bool isLarge = below(8) == 0;
    const int32_t columns = below(isLarge ? 24 : 6);
    const int32_t rows = below(5);
    const int32_t columnLocked = below(5);
    const int32_t rowLocked = below(5);
    const uint32_t largestSpan =
        1 + static_cast<uint32_t>(below(isLarge ? 8 : 4));
    const auto lines = [&](int32_t lockedOfFour) {
      const auto line = GridLine::fromInteger(below(isLarge ? 24 : 12) - 4);
      const auto span = GridLine::span(1 + below(largestSpan));
      if (below(4) >= lockedOfFour) {
        return below(2) == 0 ? std::pair{GridLine::auto_(), GridLine::auto_()}
                             : std::pair{GridLine::auto_(), span};
      }
      return below(2) == 0 ? std::pair{line, span} : std::pair{span, line};
    };
    for (int32_t count = 1 + below(isLarge ? 90 : 30); count > 0; count--) {
      const auto [columnStart, columnEnd] = lines(columnLocked);
      const auto [rowStart, rowEnd] = lines(rowLocked);
      createGridItem(columnStart, columnEnd, rowStart, rowEnd);
    }

    const auto expected = placeOneTrackAtATime(gridContainer, columns, rows);
    const auto actual = AutoPlacement::performAutoPlacement(
                            gridContainer,
                            static_cast<size_t>(columns),
                            static_cast<size_t>(rows))
                            .gridItems;
    ASSERT_EQ(actual.size(), expected.size());
    for (size_t i = 0; i < actual.size(); i++) {
      SCOPED_TRACE(i);
      ASSERT_EQ(actual[i].node, expected[i].node);
      ASSERT_EQ(actual[i].columnStart, expected[i].columnStart);
      ASSERT_EQ(actual[i].columnEnd, expected[i].columnEnd);
      ASSERT_EQ(actual[i].rowStart, expected[i].rowStart);
      ASSERT_EQ(actual[i].rowEnd, expected[i].rowEnd);
    }
    itemCount += actual.size();
    for (auto* item : gridContainer->getChildren()) {
      delete item;
    }
    gridContainer->clearChildren();
  }
  EXPECT_GT(itemCount, 50000u);
}

// The grid has one child, so the list of placed items cannot take its size from
// the number of children
TEST_F(GridAutoplacementTest, items_of_a_contents_child_go_where_children_do) {
  std::mt19937 random(20261223);
  const auto below = [&](uint32_t limit) {
    return static_cast<int32_t>(random() % limit);
  };
  for (int tree = 0; tree < 200; tree++) {
    SCOPED_TRACE(tree);
    Node direct;
    Node wrapped;
    Node wrapper;
    wrapper.style().setDisplay(Display::Contents);
    wrapped.insertChild(&wrapper, 0);
    wrapper.setOwner(&wrapped);
    const auto autoFlow = static_cast<GridAutoFlow>(below(4));
    std::vector<std::unique_ptr<Node>> items;
    for (Node* container : {&direct, &wrapped}) {
      container->style().setDisplay(Display::Grid);
      container->style().setGridAutoFlow(autoFlow);
    }
    for (size_t i = 0; i < 40; i++) {
      const auto columnStart = below(4) == 0
          ? GridLine::fromInteger(1 + below(5))
          : GridLine::auto_();
      const auto rowStart = below(4) == 0 ? GridLine::fromInteger(1 + below(9))
                                          : GridLine::auto_();
      const auto columnEnd = GridLine::span(1 + below(3));
      const auto rowEnd = GridLine::span(1 + below(3));
      for (Node* owner : {&direct, &wrapper}) {
        Node* item = items.emplace_back(std::make_unique<Node>()).get();
        item->style().setGridColumnStart(columnStart);
        item->style().setGridColumnEnd(columnEnd);
        item->style().setGridRowStart(rowStart);
        item->style().setGridRowEnd(rowEnd);
        owner->insertChild(item, i);
        item->setOwner(owner);
      }
    }

    const auto expected =
        AutoPlacement::performAutoPlacement(&direct, 5, 3).gridItems;
    const auto actual =
        AutoPlacement::performAutoPlacement(&wrapped, 5, 3).gridItems;
    ASSERT_EQ(actual.size(), expected.size());
    for (size_t i = 0; i < actual.size(); i++) {
      SCOPED_TRACE(i);
      ASSERT_EQ(actual[i].columnStart, expected[i].columnStart);
      ASSERT_EQ(actual[i].columnEnd, expected[i].columnEnd);
      ASSERT_EQ(actual[i].rowStart, expected[i].rowStart);
      ASSERT_EQ(actual[i].rowEnd, expected[i].rowEnd);
    }
    direct.clearChildren();
    wrapped.clearChildren();
    wrapper.clearChildren();
  }
}
