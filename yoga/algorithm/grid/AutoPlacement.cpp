/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/grid/AutoPlacement.h>

#include <yoga/algorithm/Flatten.h>
#include <yoga/algorithm/OrderedChildren.h>
#include <yoga/algorithm/grid/LinePlacement.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/enums/GridAutoFlow.h>
#include <yoga/node/Node.h>
#include <yoga/style/GridLine.h>
#include <yoga/style/GridTemplateAreas.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace facebook::yoga {

namespace {

bool isPlaceable(const Node* child) {
  return child->style().positionType() != PositionType::Absolute &&
      child->style().display() != Display::None;
}

bool overlaps(
    const AutoPlacement::AutoPlacementItem& area,
    int32_t rowStart,
    int32_t rowEnd,
    int32_t columnStart,
    int32_t columnEnd) {
  return area.rowStart < rowEnd && area.rowEnd > rowStart &&
      area.columnStart < columnEnd && area.columnEnd > columnStart;
}

// The room an item needs: the columns it is locked to, or its column span as a
// range from 0, and its row span.
struct Room {
  int32_t columnStart;
  int32_t columnEnd;
  int32_t rowSpan;

  bool operator==(const Room&) const = default;
};

// A place in the order that a search visits the grid: the row, then the column
using SearchPosition = std::pair<int32_t, int32_t>;

// Where a search of dense packing starts. Each one looks for the first free
// place of the grid. Areas are only ever added, so an item cannot fit before
// the place found by an item of the same kind that needs no more room. The last
// item that needs the same room started after all of those before it, so the
// scan ends there.
SearchPosition denseSearchStart(
    const std::vector<AutoPlacement::AutoPlacementItem>& items,
    AutoPlacement::Search search,
    const Room& room,
    SearchPosition gridStart) {
  using Search = AutoPlacement::Search;
  for (auto area = items.rbegin(); area != items.rend(); ++area) {
    if (area->search != search) {
      continue;
    }
    const auto columnSpan = area->columnEnd - area->columnStart;
    const auto rowSpan = area->rowEnd - area->rowStart;
    Room areaRoom{0, columnSpan, rowSpan};
    SearchPosition found{area->rowStart, area->columnStart};
    if (search == Search::ColumnLocked) {
      areaRoom = {area->columnStart, area->columnEnd, rowSpan};
      found = {area->rowStart, 0};
    }
    if (areaRoom.columnStart >= room.columnStart &&
        areaRoom.columnEnd <= room.columnEnd &&
        areaRoom.rowSpan <= room.rowSpan) {
      gridStart = std::max(gridStart, found);
      if (areaRoom == room) {
        break;
      }
    }
  }
  return gridStart;
}

// What GridTemplateAreas::find gives, the first area of a name. When many items
// ask a long list, the names go once into a hash table held in the call
class NamedAreas {
 public:
  NamedAreas(const GridTemplateAreas& templateAreas, size_t itemCount)
      : areas_(templateAreas),
        isHashed_(
            templateAreas.areas.size() >= kFewest &&
            templateAreas.areas.size() <= kMost && itemCount >= kFewest) {}

  const GridNamedArea* find(const std::string& name) {
    if (isHashed_) {
      return findHashed(name);
    }
    // As GridTemplateAreas::find, which compiled in here takes one instruction
    // more for each area
    const auto found =
        std::ranges::find(areas_.areas, name, &GridNamedArea::name);
    return found != areas_.areas.end() ? &*found : nullptr;
  }

 private:
  // With fewer areas or items, filling the table costs more than it saves
  static constexpr size_t kFewest = 16;
  // What the table holds without allocating, in 2 KB
  static constexpr size_t kMost = 512;

  // Out of line, so that a list that is not hashed pays nothing for the table
  YOGA_NOINLINE const GridNamedArea* findHashed(const std::string& name) {
    if (mask_ == 0) {
      fill();
    }
    const uint16_t number = slotOf(name);
    return number != 0 ? &areas_.areas[number - 1U] : nullptr;
  }

  // The slot of the name, or the free one where it goes. A slot holds the place
  // of an area in the list, counted from 1, and 0 while it is free
  uint16_t& slotOf(const std::string& name) {
    const size_t hash = std::hash<std::string>{}(name);
    size_t at = hash & mask_;
    while (slots_[at] != 0 && areas_.areas[slots_[at] - 1U].name != name) {
      at = (at + 1) & mask_;
    }
    return slots_[at];
  }

  void fill() {
    // At most half of the slots are taken, so every search ends
    const size_t size = std::bit_ceil(2 * areas_.areas.size());
    mask_ = size - 1;
    std::fill_n(slots_.begin(), size, uint16_t{0});
    uint16_t number = 0;
    for (const GridNamedArea& area : areas_.areas) {
      number++;
      // The first area of a name keeps its slot
      if (uint16_t& slot = slotOf(area.name); slot == 0) {
        slot = number;
      }
    }
  }

  const GridTemplateAreas& areas_;
  bool isHashed_;
  size_t mask_ = 0;
  std::array<uint16_t, 2 * kMost> slots_;
};

} // namespace

// 8.5. Grid Item Placement Algorithm
// https://www.w3.org/TR/css-grid-1/#auto-placement-algo
AutoPlacement AutoPlacement::performAutoPlacement(
    Node* node,
    size_t explicitColumnCount,
    size_t explicitRowCount) {
  std::vector<AutoPlacementItem> items;
  items.reserve(node->getChildCount());

  int32_t minColumnStart = 0;
  int32_t minRowStart = 0;
  // Column flow is row flow with the axes exchanged. In column flow the
  // algorithm below runs on the transposed grid: what it calls a column is a
  // row of the grid, and the placements are transposed back at the end.
  const GridAutoFlow autoFlow = node->style().gridAutoFlow();
  const bool isColumnFlow =
      autoFlow == GridAutoFlow::Column || autoFlow == GridAutoFlow::ColumnDense;
  // The lines of an item's placement. An item placed by name has the lines of
  // its area (css-grid-1 §8.3). A name that no area has refers to implicit
  // lines of that name, which every implicit line is taken to have. The first
  // one is the line after the explicit grid's last, so the item goes in the
  // second track past the explicit grid.
  struct ItemLines {
    GridLine columnStart;
    GridLine columnEnd;
    GridLine rowStart;
    GridLine rowEnd;
  };
  NamedAreas namedAreas{
      node->style().gridTemplateAreas(), node->getChildCount()};
  const auto firstImplicitColumnLine =
      static_cast<int32_t>(explicitColumnCount) + 2;
  const auto firstImplicitRowLine = static_cast<int32_t>(explicitRowCount) + 2;
  const auto linesOf = [&](const Node* child) {
    const auto& style = child->style();
    ItemLines lines{
        .columnStart = style.gridColumnStart(),
        .columnEnd = style.gridColumnEnd(),
        .rowStart = style.gridRowStart(),
        .rowEnd = style.gridRowEnd()};
    if (!style.gridArea().empty()) {
      const auto* area = namedAreas.find(style.gridArea());
      lines = area != nullptr
          ? ItemLines{.columnStart = GridLine::fromInteger(area->columnStart), .columnEnd = GridLine::fromInteger(area->columnEnd), .rowStart = GridLine::fromInteger(area->rowStart), .rowEnd = GridLine::fromInteger(area->rowEnd)}
          : ItemLines{
                .columnStart = GridLine::fromInteger(firstImplicitColumnLine),
                .columnEnd = GridLine::fromInteger(firstImplicitColumnLine + 1),
                .rowStart = GridLine::fromInteger(firstImplicitRowLine),
                .rowEnd = GridLine::fromInteger(firstImplicitRowLine + 1)};
    }
    if (isColumnFlow) {
      std::swap(lines.columnStart, lines.rowStart);
      std::swap(lines.columnEnd, lines.rowEnd);
    }
    return lines;
  };
  if (isColumnFlow) {
    std::swap(explicitColumnCount, explicitRowCount);
  }

  auto maxColumnEnd = static_cast<int32_t>(explicitColumnCount);
  auto maxRowEnd = static_cast<int32_t>(explicitRowCount);

  // Dense packing places each item in the first free area, and sparse packing
  // in the first one after the items placed before it
  // https://www.w3.org/TR/css-grid-1/#auto-placement-algo
  const bool isDense = autoFlow == GridAutoFlow::RowDense ||
      autoFlow == GridAutoFlow::ColumnDense;

  // Records a placed grid area and updates the running grid bounds.
  const auto recordGridArea = [&](Node* child,
                                  Search search,
                                  int32_t columnStart,
                                  int32_t columnEnd,
                                  int32_t rowStart,
                                  int32_t rowEnd) {
    yoga::assertFatal(
        columnEnd > columnStart,
        "Grid item column end must be greater than column start");
    yoga::assertFatal(
        rowEnd > rowStart, "Grid item row end must be greater than row start");
    items.push_back(
        AutoPlacementItem{
            .columnStart = columnStart,
            .columnEnd = columnEnd,
            .rowStart = rowStart,
            .rowEnd = rowEnd,
            .node = child,
            .search = search});
    minColumnStart = std::min(minColumnStart, columnStart);
    minRowStart = std::min(minRowStart, rowStart);
    maxColumnEnd = std::max(maxColumnEnd, columnEnd);
    maxRowEnd = std::max(maxRowEnd, rowEnd);
  };

  const auto explicitColumnLineCount =
      static_cast<int32_t>(explicitColumnCount + 1);
  const auto explicitRowLineCount = static_cast<int32_t>(explicitRowCount + 1);

  // An item has a definite position in an axis when its start or end is a line
  // number. In the other axis only the span of its placement has a meaning.
  struct ItemPlacement {
    bool hasDefiniteColumn;
    bool hasDefiniteRow;
    LinePlacement column;
    LinePlacement row;
  };
  const auto placementOf = [&](const Node* child) {
    const auto lines = linesOf(child);
    return ItemPlacement{
        .hasDefiniteColumn = isDefiniteLine(lines.columnStart) ||
            isDefiniteLine(lines.columnEnd),
        .hasDefiniteRow =
            isDefiniteLine(lines.rowStart) || isDefiniteLine(lines.rowEnd),
        .column = resolveLinePlacement(
            lines.columnStart, lines.columnEnd, explicitColumnLineCount),
        .row = resolveLinePlacement(
            lines.rowStart, lines.rowEnd, explicitRowLineCount)};
  };

  // Every step takes the items in order-modified document order
  // https://www.w3.org/TR/css-grid-1/#order-property
  const OrderedChildren children{
      node, !node->hasErrata(Errata::GridIgnoresOrder)};

  // Step 1: Position anything that is not auto-positioned. The grid also
  // extends to every definite column before step 2, because an item locked to a
  // row starts its search at the first implicit column.
  size_t rowLockedItemCount = 0;
  size_t columnLockedItemCount = 0;
  size_t freeItemCount = 0;
  int32_t largestColumnSpan = 0;
  // The least room that an item free in both axes needs
  int32_t smallestFreeColumnSpan = std::numeric_limits<int32_t>::max();
  int32_t smallestFreeRowSpan = std::numeric_limits<int32_t>::max();
  for (Node* child : children) {
    if (!isPlaceable(child)) {
      continue;
    }

    const auto [hasDefiniteColumn, hasDefiniteRow, column, row] =
        placementOf(child);
    if (hasDefiniteColumn && hasDefiniteRow) {
      recordGridArea(
          child, Search::None, column.start, column.end, row.start, row.end);
    } else if (hasDefiniteColumn) {
      columnLockedItemCount++;
      minColumnStart = std::min(minColumnStart, column.start);
      maxColumnEnd = std::max(maxColumnEnd, column.end);
    } else {
      largestColumnSpan = std::max(largestColumnSpan, column.span);
      if (hasDefiniteRow) {
        rowLockedItemCount++;
      } else {
        freeItemCount++;
        smallestFreeColumnSpan = std::min(smallestFreeColumnSpan, column.span);
        smallestFreeRowSpan = std::min(smallestFreeRowSpan, row.span);
      }
    }
  }

  // Without items there is no implicit column, so no line past the explicit
  // grid. GridAbsoluteLegacyStaticPosition keeps the one column of before. An
  // item with a definite column has its tracks already
  if (largestColumnSpan == 0 &&
      node->hasErrata(Errata::GridAbsoluteLegacyStaticPosition)) {
    largestColumnSpan = 1;
  }

  // Step 2: Process the items locked to a given row (definite row, no definite
  // column), placing each into the first non-overlapping slot to its right.
  if (rowLockedItemCount > 0) {
    // The column after the last item this step placed in each row, sorted by
    // row: in sparse packing a later item in the same row goes past it.
    std::vector<std::pair<int32_t, int32_t>> nextColumnByRow;
    if (!isDense) {
      nextColumnByRow.reserve(rowLockedItemCount);
    }
    // In sparse packing an item of one row starts after those placed before it
    // in that row, so it can meet only the areas of step 1 until this step
    // places an item of several rows
    const size_t definiteItemCount = items.size();
    bool meetsOnlyDefiniteItems = !isDense;
    for (Node* child : children) {
      if (!isPlaceable(child)) {
        continue;
      }
      const auto [hasDefiniteColumn, hasDefiniteRow, column, row] =
          placementOf(child);
      if (hasDefiniteColumn || !hasDefiniteRow) {
        continue;
      }

      auto nextColumn = nextColumnByRow.end();
      int32_t columnStart = minColumnStart;
      if (!isDense) {
        nextColumn = std::lower_bound(
            nextColumnByRow.begin(),
            nextColumnByRow.end(),
            row.start,
            [](const auto& entry, int32_t start) {
              return entry.first < start;
            });
        if (nextColumn == nextColumnByRow.end() ||
            nextColumn->first != row.start) {
          nextColumn = nextColumnByRow.insert(
              nextColumn, std::pair{row.start, minColumnStart});
        }
        columnStart = nextColumn->second;
      }

      // The areas of a row were mostly placed from left to right, so one pass
      // moves past them all and a second one confirms the place
      const auto areas = std::span{items}.first(
          meetsOnlyDefiniteItems && row.span == 1 ? definiteItemCount
                                                  : items.size());
      for (bool moved = true; moved;) {
        moved = false;
        for (const auto& area : areas) {
          if (overlaps(
                  area,
                  row.start,
                  row.end,
                  columnStart,
                  columnStart + column.span)) {
            columnStart = area.columnEnd;
            moved = true;
          }
        }
      }
      meetsOnlyDefiniteItems = meetsOnlyDefiniteItems && row.span == 1;

      const auto columnEnd = columnStart + column.span;
      recordGridArea(
          child, Search::None, columnStart, columnEnd, row.start, row.end);
      if (!isDense) {
        nextColumn->second = columnEnd;
      }
    }
  }

  // Step 3: Make the implicit grid at least as wide as the widest span of an
  // item without a definite column. If the largest span is wider than the
  // current grid, extend the end.
  const auto currentGridWidth = maxColumnEnd - minColumnStart;
  if (largestColumnSpan > currentGridWidth) {
    maxColumnEnd = minColumnStart + largestColumnSpan;
  }

  // Step 4: Position the remaining grid items using the auto-placement cursor.
  if (columnLockedItemCount + freeItemCount > 0) {
    // The areas that a search can still meet, linked through `items`, so that
    // the cost of a search does not grow with the items already placed. A
    // search unlinks the areas that end at or before the row where every later
    // one starts.
    constexpr int32_t kNoArea = -1;
    int32_t firstReachable = kNoArea;
    int32_t firstReachableRow = std::numeric_limits<int32_t>::min();
    const auto linkArea = [&](size_t index) {
      items[index].nextReachable = firstReachable;
      firstReachable = static_cast<int32_t>(index);
    };
    for (size_t index = 0; index < items.size(); index++) {
      linkArea(index);
    }
    const auto findOverlap =
        [&](int32_t rowStart,
            int32_t rowEnd,
            int32_t columnStart,
            int32_t columnEnd) -> const AutoPlacementItem* {
      for (int32_t* link = &firstReachable; *link != kNoArea;) {
        auto& area = items[static_cast<size_t>(*link)];
        if (area.rowEnd <= firstReachableRow) {
          *link = area.nextReachable;
          continue;
        }
        if (overlaps(area, rowStart, rowEnd, columnStart, columnEnd)) {
          return &area;
        }
        link = &area.nextReachable;
      }
      return nullptr;
    };

    const SearchPosition gridStart{minRowStart, minColumnStart};
    auto [cursorRow, cursorColumn] = gridStart;
    for (Node* child : children) {
      if (!isPlaceable(child)) {
        continue;
      }
      const auto [hasDefiniteColumn, hasDefiniteRow, column, row] =
          placementOf(child);
      // Steps 1 and 2 placed every item with a definite row
      if (hasDefiniteRow) {
        continue;
      }

      // If the item has a definite column position, keep it and search downward
      // for a row where it does not overlap an occupied cell.
      if (hasDefiniteColumn) {
        // Set the cursor to the item's column-start line. In dense packing the
        // search starts from the first row; in sparse packing, if that moves
        // the cursor backwards, advance to the next row.
        if (isDense) {
          cursorRow = denseSearchStart(
                          items,
                          Search::ColumnLocked,
                          Room{column.start, column.end, row.span},
                          gridStart)
                          .first;
        } else {
          if (column.start < cursorColumn) {
            cursorRow++;
          }
          firstReachableRow = cursorRow;
        }
        cursorColumn = column.start;

        while (const auto* overlap = findOverlap(
                   cursorRow, cursorRow + row.span, column.start, column.end)) {
          cursorRow = overlap->rowEnd;
        }
      }
      // If the item has an automatic position in both axes, sweep the cursor
      // left-to-right then top-to-bottom until it fits.
      else {
        if (isDense) {
          std::tie(cursorRow, cursorColumn) = denseSearchStart(
              items, Search::Free, Room{0, column.span, row.span}, gridStart);
        }
        // In dense packing no later search starts before this one only when
        // every later item is free and needs at least this one's room
        if (!isDense ||
            (columnLockedItemCount == 0 &&
             column.span == smallestFreeColumnSpan &&
             row.span == smallestFreeRowSpan)) {
          firstReachableRow = cursorRow;
        }

        while (true) {
          if (cursorColumn + column.span > maxColumnEnd) {
            // Cursor overflowed the grid width; move to the next row.
            cursorRow++;
            cursorColumn = minColumnStart;
          } else if (
              const auto* overlap = findOverlap(
                  cursorRow,
                  cursorRow + row.span,
                  cursorColumn,
                  cursorColumn + column.span)) {
            cursorColumn = overlap->columnEnd;
          } else {
            break;
          }
        }
      }

      recordGridArea(
          child,
          hasDefiniteColumn ? Search::ColumnLocked : Search::Free,
          cursorColumn,
          cursorColumn + column.span,
          cursorRow,
          cursorRow + row.span);
      linkArea(items.size() - 1);
    }
  }

  if (isColumnFlow) {
    for (auto& item : items) {
      std::swap(item.columnStart, item.rowStart);
      std::swap(item.columnEnd, item.rowEnd);
    }
    std::swap(minColumnStart, minRowStart);
    std::swap(maxColumnEnd, maxRowEnd);
  }

  return AutoPlacement{
      .gridItems = std::move(items),
      .minColumnStart = minColumnStart,
      .minRowStart = minRowStart,
      .maxColumnEnd = maxColumnEnd,
      .maxRowEnd = maxRowEnd};
}

ResolvedAutoPlacement ResolvedAutoPlacement::resolveGridItemPlacements(
    Node* node,
    size_t explicitColumnCount,
    size_t explicitRowCount) {
  return resolveGridItemPlacements(
      AutoPlacement::performAutoPlacement(
          node, explicitColumnCount, explicitRowCount));
}

ResolvedAutoPlacement ResolvedAutoPlacement::resolveGridItemPlacements(
    const AutoPlacement& autoPlacement) {
  const int32_t minColumnStart = autoPlacement.minColumnStart;
  const int32_t minRowStart = autoPlacement.minRowStart;

  ResolvedAutoPlacement resolved;
  resolved.minColumnStart = minColumnStart;
  resolved.minRowStart = minRowStart;
  resolved.maxColumnEnd = autoPlacement.maxColumnEnd;
  resolved.maxRowEnd = autoPlacement.maxRowEnd;

  resolved.gridItems.reserve(autoPlacement.gridItems.size());

  for (const auto& placement : autoPlacement.gridItems) {
    resolved.gridItems.emplace_back(
        static_cast<size_t>(placement.columnStart - minColumnStart),
        static_cast<size_t>(placement.columnEnd - minColumnStart),
        static_cast<size_t>(placement.rowStart - minRowStart),
        static_cast<size_t>(placement.rowEnd - minRowStart),
        placement.node);
  }

  return resolved;
}

} // namespace facebook::yoga
