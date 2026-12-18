/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <yoga/style/GridStyle.h>
#include <yoga/style/GridTrackSize.h>

#include "util/AllocationCounter.h"

// Allocation counts of the public API, on the default config, one thread.
//
// Each count is exact for the code as it is. The `DISABLED_` twins assert the
// target of the performance plan (nacar/perf-plan.md, item 3): a relayout that
// allocates nothing. Phase B enables them by removing the prefix.
//
// STL-specific values are asserted only where the standard fixes the count
// (one allocation per growing vector, one per `make_unique`). The byte totals
// that depend on the STL's growth policy, or on its sort buffer, are asserted
// under libstdc++ only, and the test says so where it applies.

namespace {

using facebook::yoga::Event;
using facebook::yoga::GridStyle;
using facebook::yoga::GridTrackSize;
using facebook::yoga::Node;
using facebook::yoga::test::AllocationCount;
using facebook::yoga::test::countAllocations;

constexpr std::size_t kPointer = sizeof(void*);

YGNodeRef leaf(float height = 10.0f) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetHeight(node, height);
  return node;
}

// A column of `count` leaves, the way a feed lays out its rows.
YGNodeRef column(std::size_t count) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 200);
  YGNodeStyleSetHeight(root, 1000);
  for (std::size_t i = 0; i < count; ++i) {
    YGNodeInsertChild(root, leaf(), i);
  }
  return root;
}

// `count` leaves of 40 by 10 in a row that wraps at 100 points: two per line.
YGNodeRef wrappedRow(std::size_t count) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 300);
  for (std::size_t i = 0; i < count; ++i) {
    YGNodeRef child = YGNodeNew();
    YGNodeStyleSetWidth(child, 40);
    YGNodeStyleSetHeight(child, 10);
    YGNodeInsertChild(root, child, i);
  }
  return root;
}

void layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

YGSize measureFixed(
    YGNodeConstRef /*node*/,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  return YGSize{.width = 10.0f, .height = 10.0f};
}

class YGAllocationTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Event::reset();
  }

  void TearDown() override {
    Event::reset();
  }
};

} // namespace

// Lifecycle

TEST_F(YGAllocationTest, node_new_allocates_one_node) {
  YGNodeRef node = nullptr;
  const AllocationCount count = countAllocations([&] { node = YGNodeNew(); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, sizeof(Node));
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, node_new_with_config_allocates_one_node) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef node = nullptr;
  const AllocationCount count =
      countAllocations([&] { node = YGNodeNewWithConfig(config); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, sizeof(Node));
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(node);
  YGConfigFree(config);
}

TEST_F(YGAllocationTest, config_new_allocates_one_config) {
  YGConfigRef config = nullptr;
  const AllocationCount count =
      countAllocations([&] { config = YGConfigNew(); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, sizeof(facebook::yoga::Config));
  EXPECT_EQ(count.deallocations, 0u);
  YGConfigFree(config);
}

TEST_F(YGAllocationTest, free_of_a_leaf_frees_one_node) {
  YGNodeRef node = leaf();
  const AllocationCount count = countAllocations([&] { YGNodeFree(node); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 1u);
}

TEST_F(YGAllocationTest, free_recursive_frees_every_node_and_child_list) {
  // root has three children; the third has two. Six nodes, and two child lists
  // (of root and of the third child) that are freed with their owners.
  YGNodeRef root = YGNodeNew();
  for (std::size_t i = 0; i < 3; ++i) {
    YGNodeInsertChild(root, leaf(), i);
  }
  YGNodeRef third = YGNodeGetChild(root, 2);
  YGNodeInsertChild(third, leaf(), 0);
  YGNodeInsertChild(third, leaf(), 1);

  const AllocationCount count =
      countAllocations([&] { YGNodeFreeRecursive(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 6u + 2u);
}

// Building the tree

TEST_F(YGAllocationTest, insert_into_empty_parent_allocates_one_slot) {
  YGNodeRef parent = YGNodeNew();
  YGNodeRef child = YGNodeNew();
  const AllocationCount count =
      countAllocations([&] { YGNodeInsertChild(parent, child, 0); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, kPointer);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(parent);
}

TEST_F(YGAllocationTest, second_and_third_insert_grow_the_child_list) {
  YGNodeRef parent = YGNodeNew();
  YGNodeRef first = YGNodeNew();
  YGNodeRef second = YGNodeNew();
  YGNodeRef third = YGNodeNew();
  YGNodeInsertChild(parent, first, 0);

  // Capacity 1 to 2: one allocation of two slots, the old block is freed.
  const AllocationCount grow =
      countAllocations([&] { YGNodeInsertChild(parent, second, 1); });
  EXPECT_EQ(grow.allocations, 1u);
  EXPECT_EQ(grow.bytes, 2 * kPointer);
  EXPECT_EQ(grow.deallocations, 1u);

  // Capacity 2 to 3 or more: one allocation. Its size is the STL's growth
  // policy (4 slots for libstdc++ and libc++, 3 for MSVC), so the bytes are
  // not asserted here.
  const AllocationCount third_insert =
      countAllocations([&] { YGNodeInsertChild(parent, third, 2); });
  EXPECT_EQ(third_insert.allocations, 1u);
  EXPECT_EQ(third_insert.deallocations, 1u);
  YGNodeFreeRecursive(parent);
}

TEST_F(YGAllocationTest, remove_child_allocates_and_frees_nothing) {
  YGNodeRef parent = column(4);
  YGNodeRef child = YGNodeGetChild(parent, 1);
  const AllocationCount count =
      countAllocations([&] { YGNodeRemoveChild(parent, child); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(child);
  YGNodeFreeRecursive(parent);
}

// Style setters

TEST_F(YGAllocationTest, integer_points_are_stored_inline) {
  YGNodeRef node = leaf();
  const AllocationCount count = countAllocations([&] {
    YGNodeStyleSetWidth(node, 10);
    YGNodeStyleSetMinWidth(node, 2);
    YGNodeStyleSetMaxWidth(node, 90);
    YGNodeStyleSetPadding(node, YGEdgeAll, 3);
    YGNodeStyleSetMargin(node, YGEdgeAll, 4);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, first_four_fractional_values_are_stored_inline) {
  YGNodeRef node = leaf();
  const AllocationCount count = countAllocations([&] {
    YGNodeStyleSetWidth(node, 10.5f);
    YGNodeStyleSetHeight(node, 10.5f);
    YGNodeStyleSetMinWidth(node, 10.5f);
    YGNodeStyleSetMaxWidth(node, 10.5f);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, fifth_fractional_value_allocates_the_style_overflow) {
  YGNodeRef node = leaf();
  YGNodeStyleSetWidth(node, 10.5f);
  YGNodeStyleSetHeight(node, 10.5f);
  YGNodeStyleSetMinWidth(node, 10.5f);
  YGNodeStyleSetMaxWidth(node, 10.5f);
  const AllocationCount count =
      countAllocations([&] { YGNodeStyleSetMaxHeight(node, 10.5f); });
  // The overflow block, its value list and its wide-element list.
  EXPECT_EQ(count.allocations, 3u);
  EXPECT_EQ(count.deallocations, 0u);
#if defined(__GLIBCXX__)
  // libstdc++: a 64-byte overflow block (two vectors, one of them a 40-byte
  // vector<bool>), a 4-byte value list and an 8-byte bit list.
  EXPECT_EQ(count.bytes, 64u + 4u + 8u);
#endif
  YGNodeFree(node);
}

TEST_F(
    YGAllocationTest,
    fractional_padding_on_four_edges_then_width_allocates_the_overflow) {
  // The four padding edges fill the inline buffer, so the width is the fifth
  // fractional value and it allocates the overflow block.
  YGNodeRef node = leaf();
  YGNodeStyleSetPadding(node, YGEdgeTop, 1.5f);
  YGNodeStyleSetPadding(node, YGEdgeRight, 1.5f);
  YGNodeStyleSetPadding(node, YGEdgeBottom, 1.5f);
  YGNodeStyleSetPadding(node, YGEdgeLeft, 1.5f);
  const AllocationCount count =
      countAllocations([&] { YGNodeStyleSetWidth(node, 10.25f); });
  EXPECT_EQ(count.allocations, 3u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, percent_and_auto_allocate_nothing) {
  YGNodeRef node = leaf();
  const AllocationCount count = countAllocations([&] {
    YGNodeStyleSetWidthPercent(node, 50);
    YGNodeStyleSetHeightPercent(node, 50.5f);
    YGNodeStyleSetWidthAuto(node);
    YGNodeStyleSetMarginAuto(node, YGEdgeLeft);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, gap_allocates_nothing) {
  YGNodeRef node = leaf();
  const AllocationCount count = countAllocations([&] {
    YGNodeStyleSetGap(node, YGGutterAll, 2);
    YGNodeStyleSetGap(node, YGGutterRow, 2.5f);
    YGNodeStyleSetGapPercent(node, YGGutterColumn, 3.5f);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, first_grid_column_setter_allocates_style_and_list) {
  YGNodeRef node = leaf();
  const AllocationCount count = countAllocations(
      [&] { YGNodeStyleSetGridTemplateColumnsCount(node, 3); });
  // The grid style block, then the three-entry track list.
  EXPECT_EQ(count.allocations, 2u);
  EXPECT_EQ(count.bytes, sizeof(GridStyle) + 3 * sizeof(GridTrackSize));
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, grid_track_setters_after_the_count_allocate_nothing) {
  YGNodeRef node = leaf();
  YGNodeStyleSetGridTemplateColumnsCount(node, 3);
  const AllocationCount count = countAllocations([&] {
    YGNodeStyleSetGridTemplateColumn(node, 0, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridTemplateColumn(node, 1, YGGridTrackTypeFr, 1);
    YGNodeStyleSetGridTemplateColumnMinMax(
        node, 2, YGGridTrackTypePoints, 10, YGGridTrackTypeFr, 1);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, grid_rows_after_grid_columns_allocate_one_list) {
  YGNodeRef node = leaf();
  YGNodeStyleSetGridTemplateColumnsCount(node, 3);
  const AllocationCount count =
      countAllocations([&] { YGNodeStyleSetGridTemplateRowsCount(node, 2); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, 2 * sizeof(GridTrackSize));
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(node);
}

// Layout

TEST_F(YGAllocationTest, first_layout_of_one_flex_line_allocates_one_list) {
  YGNodeRef root = column(10);
  const AllocationCount count = countAllocations([&] { layout(root); });
  // One flex line, and its item list is freed when the line is done.
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, 10 * kPointer);
  EXPECT_EQ(count.deallocations, 1u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, first_layout_of_wrapped_row_allocates_once_per_line) {
  YGNodeRef root = wrappedRow(12);
  const AllocationCount count = countAllocations([&] { layout(root); });
  // Twelve items, two per line: six lines of twelve slots each.
  EXPECT_EQ(count.allocations, 6u);
  EXPECT_EQ(count.bytes, 6 * 12 * kPointer);
  EXPECT_EQ(count.deallocations, 6u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, DISABLED_first_layout_allocates_nothing) {
  // Target for Phase B: the list is reserved when the child is inserted
  // (nacar/perf-plan.md item 3, patch 0002), so the first layout allocates
  // nothing either.
  YGNodeRef root = wrappedRow(12);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, relayout_without_change_allocates_nothing) {
  YGNodeRef root = wrappedRow(12);
  layout(root);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    relayout_after_leaf_restyle_allocates_one_list_per_line) {
  YGNodeRef root = wrappedRow(12);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  // Issue react/yoga#2232: the flex line list is allocated again for each line.
  EXPECT_EQ(count.allocations, 6u);
  EXPECT_EQ(count.bytes, 6 * 12 * kPointer);
  EXPECT_EQ(count.deallocations, 6u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    DISABLED_relayout_after_leaf_restyle_allocates_nothing) {
  YGNodeRef root = wrappedRow(12);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    relayout_after_single_line_leaf_restyle_allocates_one_list) {
  YGNodeRef root = column(3);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 1), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, 3 * kPointer);
  EXPECT_EQ(count.deallocations, 1u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    DISABLED_relayout_after_single_line_leaf_restyle_allocates_nothing) {
  YGNodeRef root = column(3);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 1), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, mark_dirty_allocates_nothing) {
  YGNodeRef root = wrappedRow(4);
  YGNodeRef text = YGNodeNew();
  YGNodeSetMeasureFunc(text, measureFixed);
  YGNodeInsertChild(root, text, 4);
  layout(root);
  const AllocationCount count =
      countAllocations([&] { YGNodeMarkDirty(text); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    relayout_after_leaf_remeasure_allocates_one_list_per_line) {
  // Four leaves of 40 and one text leaf of 10: the first line holds two leaves
  // and the second holds two leaves and the text, so two lines of five slots.
  YGNodeRef root = wrappedRow(4);
  YGNodeRef text = YGNodeNew();
  YGNodeSetMeasureFunc(text, measureFixed);
  YGNodeInsertChild(root, text, 4);
  layout(root);
  YGNodeMarkDirty(text);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 2u);
  EXPECT_EQ(count.bytes, 2 * 5 * kPointer);
  EXPECT_EQ(count.deallocations, 2u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    DISABLED_relayout_after_leaf_remeasure_allocates_nothing) {
  YGNodeRef root = wrappedRow(4);
  YGNodeRef text = YGNodeNew();
  YGNodeSetMeasureFunc(text, measureFixed);
  YGNodeInsertChild(root, text, 4);
  layout(root);
  YGNodeMarkDirty(text);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, unsorted_order_copies_the_children_on_every_layout) {
  // Children in reverse `order`: the container keeps a sorted copy of its
  // child list (OrderedChildren::copy_), built again on every layout pass.
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);
  for (std::size_t i = 0; i < 4; ++i) {
    YGNodeRef child = leaf(20);
    YGNodeStyleSetWidth(child, 20);
    YGNodeStyleSetOrder(child, static_cast<int32_t>(3 - i));
    YGNodeInsertChild(root, child, i);
  }
  const AllocationCount first = countAllocations([&] { layout(root); });
  // The copy, the flex line of four items, and (libstdc++) the buffer of the
  // stable sort. Other STLs may sort without a buffer.
  EXPECT_GE(first.allocations, 2u);
#if defined(__GLIBCXX__)
  EXPECT_EQ(first.allocations, 3u);
  EXPECT_EQ(first.bytes, 4 * kPointer + 16u + 4 * kPointer);
#endif

  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 21);
  const AllocationCount relayout = countAllocations([&] { layout(root); });
  EXPECT_GE(relayout.allocations, 2u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, DISABLED_unsorted_order_relayout_allocates_nothing) {
  // Target for Phase B: keep the sorted list with the node, rebuilt only when
  // the order of the children changes.
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);
  for (std::size_t i = 0; i < 4; ++i) {
    YGNodeRef child = leaf(20);
    YGNodeStyleSetWidth(child, 20);
    YGNodeStyleSetOrder(child, static_cast<int32_t>(3 - i));
    YGNodeInsertChild(root, child, i);
  }
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 21);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, grid_relayout_after_item_restyle_allocates_tracks) {
  // Six items in a three-column grid. A grid pass builds its track, item and
  // placement lists, which are freed at the end of the pass. The sites are
  // in TrackSizing, AutoPlacement, GridLayout and createGridTracks.
  YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetWidth(grid, 300);
  YGNodeStyleSetHeight(grid, 200);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 3);
  for (std::size_t i = 0; i < 3; ++i) {
    YGNodeStyleSetGridTemplateColumn(grid, i, YGGridTrackTypeFr, 1);
  }
  for (std::size_t i = 0; i < 6; ++i) {
    YGNodeInsertChild(grid, leaf(20 + static_cast<float>(i)), i);
  }
  layout(grid);
  YGNodeStyleSetHeight(YGNodeGetChild(grid, 1), 33);
  const AllocationCount count = countAllocations([&] { layout(grid); });
  EXPECT_EQ(count.allocations, 17u);
  EXPECT_EQ(count.deallocations, 17u);
  YGNodeFreeRecursive(grid);
}

TEST_F(
    YGAllocationTest,
    DISABLED_grid_relayout_after_item_restyle_allocates_nothing) {
  YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetWidth(grid, 300);
  YGNodeStyleSetHeight(grid, 200);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 3);
  for (std::size_t i = 0; i < 3; ++i) {
    YGNodeStyleSetGridTemplateColumn(grid, i, YGGridTrackTypeFr, 1);
  }
  for (std::size_t i = 0; i < 6; ++i) {
    YGNodeInsertChild(grid, leaf(20 + static_cast<float>(i)), i);
  }
  layout(grid);
  YGNodeStyleSetHeight(YGNodeGetChild(grid, 1), 33);
  const AllocationCount count = countAllocations([&] { layout(grid); });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFreeRecursive(grid);
}

// Clone

TEST_F(YGAllocationTest, clone_of_a_leaf_allocates_one_node) {
  YGNodeRef node = leaf();
  YGNodeRef clone = nullptr;
  const AllocationCount count =
      countAllocations([&] { clone = YGNodeClone(node); });
  EXPECT_EQ(count.allocations, 1u);
  EXPECT_EQ(count.bytes, sizeof(Node));
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(clone);
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, clone_of_a_container_copies_its_child_list) {
  YGNodeRef parent = column(12);
  YGNodeRef clone = nullptr;
  const AllocationCount count =
      countAllocations([&] { clone = YGNodeClone(parent); });
  // The node, and a copy of the child list. The children stay shared with the
  // original until a layout clones them (YGPersistentNodeCloningTest).
  EXPECT_EQ(count.allocations, 2u);
  EXPECT_EQ(count.bytes, sizeof(Node) + 12 * kPointer);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFree(clone);
  YGNodeFreeRecursive(parent);
}

TEST_F(YGAllocationTest, free_of_a_shared_clone_frees_its_child_list) {
  YGNodeRef parent = column(12);
  YGNodeRef clone = YGNodeClone(parent);
  const AllocationCount count = countAllocations([&] { YGNodeFree(clone); });
  // The node and its child list. The children belong to the original.
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 2u);
  YGNodeFreeRecursive(parent);
}
