/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "util/AllocationCounter.h"

#include <cstddef>
#include <string>

using facebook::yoga::test::countAllocations;

namespace {

// A grid of one column with `areaCount` areas of one row each, row i named
// after i % `names`, and `items` items, item i placed by the name i or, without
// names, by the lines of that area
YGNodeRef gridOfRows(int areaCount, int names, int items, bool byName) {
  const YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetGridAutoRowsCount(grid, 1);
  YGNodeStyleSetGridAutoRow(grid, 0, YGGridTrackTypePoints, 10);
  YGNodeStyleSetGridTemplateAreasCount(
      grid, static_cast<size_t>(areaCount), 1, static_cast<size_t>(areaCount));
  for (int i = 0; i < areaCount; i++) {
    const std::string name = "a" + std::to_string(i % names);
    YGNodeStyleSetGridTemplateArea(
        grid, static_cast<size_t>(i), name.c_str(), i + 1, i + 2, 1, 2);
  }
  for (int i = 0; i < items; i++) {
    const YGNodeRef item = YGNodeNew();
    if (byName) {
      YGNodeStyleSetGridArea(item, ("a" + std::to_string(i)).c_str());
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

} // namespace

// Long lists of areas are searched sorted: a name listed twice still means its
// first area, and one that no area has the implicit lines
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

// The sorted list is held in the call up to 256 areas, and in one buffer above
TEST(YogaTest, grid_area_names_allocate_only_in_long_lists) {
  for (const int areaCount : {8, 100, 256}) {
    EXPECT_EQ(
        relayoutAllocations(areaCount, true),
        relayoutAllocations(areaCount, false))
        << areaCount;
  }
  EXPECT_EQ(
      relayoutAllocations(300, true), relayoutAllocations(300, false) + 1);
}

TEST(YogaTest, grid_area_can_be_unset) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetDisplay(root, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(root, 2);
  YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 40);
  YGNodeStyleSetGridTemplateColumn(root, 1, YGGridTrackTypePoints, 60);
  // grid-template-areas: "a b"
  YGNodeStyleSetGridTemplateAreasCount(root, 1, 2, 2);
  YGNodeStyleSetGridTemplateArea(root, 0, "a", 1, 2, 1, 2);
  YGNodeStyleSetGridTemplateArea(root, 1, "b", 1, 2, 2, 3);

  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetGridArea(item, "b");
  YGNodeInsertChild(root, item, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_FLOAT_EQ(40, YGNodeLayoutGetLeft(item));

  YGNodeStyleSetGridArea(item, nullptr);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetLeft(item));

  YGNodeFreeRecursive(root);
}
