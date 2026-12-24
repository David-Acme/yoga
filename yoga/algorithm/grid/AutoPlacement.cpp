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

using Area = AutoPlacement::AutoPlacementItem;

// A place in the order that a search visits the grid: the row, then the column
struct GridPosition {
  int32_t row;
  int32_t column;

  bool operator<(const GridPosition& other) const {
    return row < other.row || (row == other.row && column < other.column);
  }
};

constexpr int32_t kBeforeAnyLine = std::numeric_limits<int32_t>::min();
constexpr int32_t kAfterAnyLine = std::numeric_limits<int32_t>::max();
constexpr GridPosition kBeforeGrid{kBeforeAnyLine, kBeforeAnyLine};
constexpr GridPosition kAfterGrid{kAfterAnyLine, kAfterAnyLine};

GridPosition startOf(const Area& area) {
  return {area.rowStart, area.columnStart};
}

// The areas that a search can still meet, linked in the order of their rows. A
// search ends at the first area that starts below it, and an area that no later
// search can meet leaves the list. So a search costs no more for the items
// placed before, except those that stay within reach.
class ReachableAreas {
 public:
  // Sparse packing never goes back to a place before the last one
  ReachableAreas(std::span<Area> placed, bool isSparse) : isSparse_(isSparse) {
    for (size_t index = placed.size(); index-- > 0;) {
      if (first_ != nullptr && startOf(*first_) < startOf(placed[index])) {
        first_ = linkByStart(placed);
        break;
      }
      placed[index].nextReachable = std::exchange(first_, &placed[index]);
    }
  }

  // Tells that no later search visits a place before this one. The areas that
  // end before it leave the list.
  void passTo(GridPosition position) {
    if (!(passed_ < position)) {
      return;
    }
    passed_ = position;
    Area** link = &first_;
    while (*link != nullptr && (*link)->rowStart <= position.row) {
      if (isPassed(**link)) {
        *link = (*link)->nextReachable;
      } else {
        link = &(*link)->nextReachable;
      }
    }
  }

  // The first free row, from `row` on, for an item locked to its columns
  int32_t findRow(int32_t row, const LinePlacement& column, int32_t rowSpan) {
    // An area that ends above the item, or starts beside it, stays out of its
    // way as the item moves down, so one pass is enough
    Area** link = &first_;
    while (Area* area = *link) {
      if (area->rowStart >= row + rowSpan) {
        break;
      }
      if (area->columnStart < column.end && area->columnEnd > column.start) {
        row = std::max(row, area->rowEnd);
      }
      link = &area->nextReachable;
    }
    if (rowSpan > 1) {
      link = &first_;
      while (*link != nullptr && (*link)->rowStart <= row) {
        link = &(*link)->nextReachable;
      }
    }
    linkBefore_ = link;
    return row;
  }

  // The first free place at `place` or after it, in columns [firstColumn,
  // lastColumn), for an item free in both axes
  GridPosition find(
      GridPosition place,
      int32_t columnSpan,
      int32_t rowSpan,
      int32_t firstColumn,
      int32_t lastColumn) {
    Area** linkBefore = nullptr;
    for (bool isFree = false; !isFree;) {
      if (place.column + columnSpan > lastColumn) {
        place = {place.row + 1, firstColumn};
      }
      if (isSparse_) {
        passTo(place);
      }
      isFree = true;
      linkBefore = &first_;
      Area** link = &first_;
      while (Area* area = *link) {
        if (area->rowStart >= place.row + rowSpan) {
          break;
        }
        if (startOf(*area) < place) {
          linkBefore = &area->nextReachable;
        }
        // The areas of a row come from left to right, so one pass moves past
        // them all, and a second one confirms the place
        if (area->rowEnd > place.row && area->columnEnd > place.column &&
            area->columnStart < place.column + columnSpan) {
          place.column = area->columnEnd;
          isFree = false;
          if (place.column + columnSpan > lastColumn) {
            break;
          }
        }
        link = &area->nextReachable;
      }
    }
    linkBefore_ = linkBefore;
    return place;
  }

  // Adds the area at the place that the last search found
  void insert(Area& area) {
    area.nextReachable = std::exchange(*linkBefore_, &area);
  }

 private:
  // Whether every place that the area occupies is before `passed_`
  bool isPassed(const Area& area) const {
    return area.rowEnd <= passed_.row ||
        (area.rowEnd == passed_.row + 1 && area.columnEnd <= passed_.column);
  }

  static Area* merge(Area* left, Area* right) {
    Area* first = nullptr;
    Area** link = &first;
    while (left != nullptr && right != nullptr) {
      Area*& next = startOf(*right) < startOf(*left) ? right : left;
      *link = next;
      link = &next->nextReachable;
      next = next->nextReachable;
    }
    *link = left != nullptr ? left : right;
    return first;
  }

  // Merges lists of the same length, so a list at `index` has 2^index areas
  static Area* linkByStart(std::span<Area> areas) {
    std::array<Area*, 32> lists{};
    for (Area& area : areas) {
      area.nextReachable = nullptr;
      Area* list = &area;
      size_t index = 0;
      for (; lists[index] != nullptr; index++) {
        list = merge(std::exchange(lists[index], nullptr), list);
      }
      lists[index] = list;
    }
    Area* first = nullptr;
    for (Area* list : lists) {
      first = merge(list, first);
    }
    return first;
  }

  Area* first_ = nullptr;
  // Where the area at the place just found goes in the list
  Area** linkBefore_ = &first_;
  GridPosition passed_ = kBeforeGrid;
  bool isSparse_;
};

// The room an item needs: the columns it is locked to, or its column span as a
// range before any line, and its row span
struct Room {
  int32_t columnStart;
  int32_t columnEnd;
  int32_t rowSpan;

  Room() = default;
  Room(bool isLocked, const LinePlacement& column, const LinePlacement& row)
      : columnStart(isLocked ? column.start : kBeforeAnyLine),
        columnEnd(columnStart + column.span),
        rowSpan(row.span) {}

  bool operator==(const Room&) const = default;

  bool isWithin(const Room& other) const {
    return columnStart >= other.columnStart && columnEnd <= other.columnEnd &&
        rowSpan <= other.rowSpan;
  }
};

// Where the searches of dense packing start. Each one looks for the first free
// place of the grid. Areas are only ever added, so an item cannot fit before
// the place found for one that needs no more room.
class DenseStarts {
 public:
  // Counts an item that a search will place
  void expect(const Room& room) {
    if (Entry* entry = find(room)) {
      entry->expected++;
    } else if (size_ < kCapacity) {
      entries_[size_++] = {room, 1, kBeforeGrid};
    } else {
      untracked_++;
    }
  }

  // Where the search for one of those items starts
  GridPosition startFor(const Room& room, GridPosition gridStart) {
    current_ = find(room);
    if (current_ != nullptr) {
      return std::max(gridStart, current_->start);
    }
    for (const auto& entry : std::span{entries_, size_}) {
      if (entry.room.isWithin(room)) {
        gridStart = std::max(gridStart, entry.start);
      }
    }
    return gridStart;
  }

  // Records the place after the item that this search placed, and returns the
  // first place where a later one can start. An item that needs no less room
  // cannot start before that place either: this one is in its way.
  GridPosition placed(const Room& room, GridPosition after) {
    uint32_t& expected = current_ != nullptr ? current_->expected : untracked_;
    expected--;
    GridPosition earliest = kAfterGrid;
    for (auto& entry : std::span{entries_, size_}) {
      if (entry.start < after && room.isWithin(entry.room)) {
        entry.start = after;
      }
      if (entry.expected > 0) {
        earliest = std::min(earliest, entry.start);
      }
    }
    return untracked_ > 0 ? kBeforeGrid : earliest;
  }

 private:
  struct Entry {
    Room room;
    uint32_t expected;
    GridPosition start;
  };

  Entry* find(const Room& room) {
    for (auto& entry : std::span{entries_, size_}) {
      if (entry.room == room) {
        return &entry;
      }
    }
    return nullptr;
  }

  // More kinds of item than this are not worth following: their searches start
  // at the first place of the grid
  static constexpr size_t kCapacity = 16;
  Entry entries_[kCapacity];
  size_t size_ = 0;
  uint32_t untracked_ = 0;
  Entry* current_ = nullptr;
};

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
            .node = child});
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
  DenseStarts denseStarts;
  for (Node* child : children) {
    if (!isPlaceable(child)) {
      continue;
    }

    const auto [hasDefiniteColumn, hasDefiniteRow, column, row] =
        placementOf(child);
    if (hasDefiniteColumn && hasDefiniteRow) {
      recordGridArea(child, column.start, column.end, row.start, row.end);
      continue;
    }
    if (isDense && !hasDefiniteRow) {
      denseStarts.expect({hasDefiniteColumn, column, row});
    }
    if (hasDefiniteColumn) {
      columnLockedItemCount++;
      minColumnStart = std::min(minColumnStart, column.start);
      maxColumnEnd = std::max(maxColumnEnd, column.end);
    } else {
      largestColumnSpan = std::max(largestColumnSpan, column.span);
      if (hasDefiniteRow) {
        rowLockedItemCount++;
      } else {
        freeItemCount++;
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

  // The next steps link the areas to each other, so the list must not move
  items.reserve(
      items.size() + rowLockedItemCount + columnLockedItemCount +
      freeItemCount);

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
    // in that row. So it can meet only the areas of step 1 and the items of
    // several rows, which this step links to each other.
    const std::span<const Area> definiteAreas{items};
    Area* tallAreas = nullptr;
    Area** nextTallArea = &tallAreas;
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
      const bool meetsFewAreas = !isDense && row.span == 1;
      const auto columnPast = [&](const Area& area, int32_t start) {
        return overlaps(area, row.start, row.end, start, start + column.span)
            ? area.columnEnd
            : start;
      };
      int32_t confirmed = columnStart;
      do {
        confirmed = columnStart;
        for (const auto& area : meetsFewAreas ? definiteAreas : items) {
          columnStart = columnPast(area, columnStart);
        }
        if (meetsFewAreas) {
          for (const Area* area = tallAreas; area != nullptr;
               area = area->nextReachable) {
            columnStart = columnPast(*area, columnStart);
          }
        }
      } while (columnStart != confirmed);

      const auto columnEnd = columnStart + column.span;
      recordGridArea(child, columnStart, columnEnd, row.start, row.end);
      if (!isDense) {
        nextColumn->second = columnEnd;
        if (row.span > 1) {
          *nextTallArea = &items.back();
          nextTallArea = &items.back().nextReachable;
        }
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
    ReachableAreas areas{items, !isDense};

    const GridPosition gridStart{minRowStart, minColumnStart};
    GridPosition cursor = gridStart;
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

      if (isDense) {
        cursor =
            denseStarts.startFor({hasDefiniteColumn, column, row}, gridStart);
      }
      if (hasDefiniteColumn) {
        // Keep the item's columns and search downward for a row where it
        // overlaps nothing. In sparse packing, an item that starts before the
        // end of the last one cannot go in its row
        if (!isDense && column.start < cursor.column) {
          cursor.row++;
        }
        cursor = {areas.findRow(cursor.row, column, row.span), column.start};
      } else {
        // Sweep the cursor left-to-right then top-to-bottom until the item fits
        cursor = areas.find(
            cursor, column.span, row.span, minColumnStart, maxColumnEnd);
      }

      items.push_back(
          AutoPlacementItem{
              .columnStart = cursor.column,
              .columnEnd = cursor.column + column.span,
              .rowStart = cursor.row,
              .rowEnd = cursor.row + row.span,
              .node = child});
      // The grid can only grow downward from here
      maxRowEnd = std::max(maxRowEnd, items.back().rowEnd);
      areas.insert(items.back());
      if (isDense) {
        areas.passTo(denseStarts.placed(
            {hasDefiniteColumn, column, row},
            hasDefiniteColumn
                ? GridPosition{cursor.row + row.span, kBeforeAnyLine}
                : GridPosition{cursor.row, cursor.column + column.span}));
      } else {
        cursor.column += column.span;
        areas.passTo(cursor);
      }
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
