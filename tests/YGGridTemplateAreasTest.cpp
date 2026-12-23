/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "util/AllocationCounter.h"

#include <array>
#include <cstddef>
#include <string>

using facebook::yoga::test::countAllocations;

namespace {

// A grid of one column with `areaCount` areas of one row each, row i named
// after i % `names`, and `items` items, item i placed by the name i or, without
// names, by the lines of that area. A name is `prefix` and a number
YGNodeRef gridOfRows(
    int areaCount,
    int names,
    int items,
    bool byName,
    const std::string& prefix = "a") {
  const YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetGridAutoRowsCount(grid, 1);
  YGNodeStyleSetGridAutoRow(grid, 0, YGGridTrackTypePoints, 10);
  YGNodeStyleSetGridTemplateAreasCount(
      grid, static_cast<size_t>(areaCount), 1, static_cast<size_t>(areaCount));
  for (int i = 0; i < areaCount; i++) {
    const std::string name = prefix + std::to_string(i % names);
    YGNodeStyleSetGridTemplateArea(
        grid, static_cast<size_t>(i), name.c_str(), i + 1, i + 2, 1, 2);
  }
  for (int i = 0; i < items; i++) {
    const YGNodeRef item = YGNodeNew();
    if (byName) {
      YGNodeStyleSetGridArea(item, (prefix + std::to_string(i)).c_str());
    } else {
      YGNodeStyleSetGridRowStart(item, i + 1);
      YGNodeStyleSetGridRowEnd(item, i + 2);
      YGNodeStyleSetGridColumnStart(item, 1);
      YGNodeStyleSetGridColumnEnd(item, 2);
    }
    YGNodeInsertChild(grid, item, static_cast<size_t>(i));
  }
  return grid;
}

size_t relayoutAllocations(int areaCount, bool byName) {
  const YGNodeRef grid = gridOfRows(areaCount, areaCount, areaCount, byName);
  YGNodeCalculateLayout(grid, 100, YGUndefined, YGDirectionLTR);
  const auto count = countAllocations(
      [&] { YGNodeCalculateLayout(grid, 200, YGUndefined, YGDirectionLTR); });
  YGNodeFreeRecursive(grid);
  return count.allocations;
}

// Each item of a grid of `areaCount` areas lands in the row of its name, and
// one whose name no area has goes past the rows
void expectItemsInTheirRows(int areaCount, const std::string& prefix) {
  const YGNodeRef grid =
      gridOfRows(areaCount, areaCount, areaCount, true, prefix);
  const YGNodeRef unknown = YGNodeNew();
  YGNodeStyleSetGridArea(unknown, (prefix + "none").c_str());
  YGNodeInsertChild(grid, unknown, static_cast<size_t>(areaCount));
  YGNodeCalculateLayout(grid, 100, YGUndefined, YGDirectionLTR);
  for (int i = 0; i < areaCount; i++) {
    ASSERT_EQ(
        YGNodeLayoutGetTop(YGNodeGetChild(grid, static_cast<size_t>(i))),
        static_cast<float>(10 * i))
        << prefix << i << " of " << areaCount;
  }
  EXPECT_EQ(
      YGNodeLayoutGetTop(unknown), static_cast<float>(10 * (areaCount + 1)));
  YGNodeFreeRecursive(grid);
}

} // namespace

// Long lists of areas are searched through a hash table: a name listed twice
// still means its first area, and one that no area has the implicit lines
TEST(YogaTest, grid_area_takes_the_first_area_of_its_name) {
  for (const int names : {4, 60, 300}) {
    const YGNodeRef grid = gridOfRows(2 * names, names, names, true);
    const YGNodeRef unknown = YGNodeNew();
    YGNodeStyleSetGridArea(unknown, "none");
    YGNodeInsertChild(grid, unknown, static_cast<size_t>(names));
    YGNodeCalculateLayout(grid, 100, YGUndefined, YGDirectionLTR);
    for (int i = 0; i < names; i++) {
      EXPECT_EQ(
          YGNodeLayoutGetTop(YGNodeGetChild(grid, static_cast<size_t>(i))),
          static_cast<float>(10 * i))
          << names << " names, item " << i;
    }
    // The second row past the explicit grid's last
    EXPECT_EQ(
        YGNodeLayoutGetTop(unknown), static_cast<float>(10 * (2 * names + 1)));
    YGNodeFreeRecursive(grid);
  }
}

// A search of the table can pass its end, and the table of a grid starts on
// what a grid before it left in memory. std::hash differs between standard
// libraries, so many names and sizes, not one name chosen to collide
TEST(YogaTest, grid_area_finds_every_name_in_grid_after_grid) {
  const std::array<std::string, 8> prefixes{
      "a",
      "b-",
      "row-",
      "cell_",
      "header-",
      "main-content-",
      "z9",
      "a-name-too-long-to-be-kept-inside-the-string-"};
  for (const std::string& prefix : prefixes) {
    for (const int areaCount : {16, 17, 100, 511, 512, 513}) {
      expectItemsInTheirRows(areaCount, prefix);
    }
  }
  // ASan gives each call a fresh frame until it has used them all, so the small
  // grids go on until they land on what the long lists wrote
  for (int i = 0; i < 1000; i++) {
    expectItemsInTheirRows(16, "a");
  }
}

// The table is held in the call, and a list too long for it is searched as a
// short one is, so naming an area never costs an allocation
TEST(YogaTest, grid_area_names_allocate_nothing) {
  for (const int areaCount : {8, 100, 512, 600}) {
    EXPECT_EQ(
        relayoutAllocations(areaCount, true),
        relayoutAllocations(areaCount, false))
        << areaCount;
  }
}
