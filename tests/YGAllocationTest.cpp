/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/algorithm/FlexLine.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <yoga/style/GridStyle.h>
#include <yoga/style/GridTrackSize.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "util/AllocationCounter.h"

// Allocation counts of the public API, on the default config, one thread.
//
// Each expected count is Yoga's own allocations (written in the test) plus the
// cost of the standard library operations that Yoga performs there. The probes
// below measure those operations in this binary, so the counts hold on every
// standard library: MSVC's debug iterators allocate one container proxy per
// vector object, and the growth policies differ. A probe runs the STL operation
// and the control flow that selects it, never Yoga's own code, so an allocation
// added to Yoga fails the test on every platform.
//
// The `DISABLED_` twins assert the target of the performance plan
// (nacar/perf-plan.md item 3): a relayout that allocates nothing. Their
// recorded numbers are libstdc++'s. The grid pass has about thirty vector sites
// that are not enumerated, so its exact counts are asserted only where the
// standard library is verified (libstdc++ and libc++) and are skipped
// elsewhere.

namespace {

using facebook::yoga::Event;
using facebook::yoga::FlexLine;
using facebook::yoga::GridStyle;
using facebook::yoga::GridTrackList;
using facebook::yoga::GridTrackSize;
using facebook::yoga::Node;
using facebook::yoga::resolveRef;
using facebook::yoga::test::AllocationCount;
using facebook::yoga::test::countAllocations;

#if defined(__GLIBCXX__) || defined(_LIBCPP_VERSION)
constexpr bool kGridCountsVerified = true;
#else
constexpr bool kGridCountsVerified = false;
#endif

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

AllocationCount add(const AllocationCount& left, const AllocationCount& right) {
  return AllocationCount{
      .allocations = left.allocations + right.allocations,
      .bytes = left.bytes + right.bytes,
      .deallocations = left.deallocations + right.deallocations};
}

void expectSame(
    const AllocationCount& actual,
    const AllocationCount& expected) {
  EXPECT_EQ(actual.allocations, expected.allocations);
  EXPECT_EQ(actual.bytes, expected.bytes);
  EXPECT_EQ(actual.deallocations, expected.deallocations);
}

// Yoga's own allocation of one Node: `new Node`.
AllocationCount nodeAllocation() {
  return AllocationCount{
      .allocations = 1, .bytes = sizeof(Node), .deallocations = 0};
}

// Probes. Each one runs a standard library operation in this binary and
// reports what it cost on the platform under test.

// The optimizer may remove an allocation whose object nothing reads (Clang
// Release does, for the list of a flex line). Storing the address in a volatile
// sink makes the object escape, so the probe keeps the calls it measures.
void keepAlive(const void* object) {
#if defined(__GNUC__) || defined(__clang__)
  asm volatile("" : : "g"(object) : "memory");
#else
  static const volatile void* volatile sink = nullptr;
  sink = object;
#endif
}

struct Lifetime {
  AllocationCount build;
  AllocationCount destroy;
};

// A child list as Node holds it, built empty by Node's constructor.
Lifetime probeEmptyChildList() {
  std::optional<std::vector<Node*>> list;
  const AllocationCount build = countAllocations([&] {
    list.emplace();
    keepAlive(&list);
  });
  const AllocationCount destroy = countAllocations([&] { list.reset(); });
  return Lifetime{.build = build, .destroy = destroy};
}

// A child list copied by Node's copy constructor from `source`.
Lifetime probeChildListCopy(const std::vector<Node*>& source) {
  std::optional<std::vector<Node*>> copy;
  const AllocationCount build = countAllocations([&] {
    copy.emplace(source);
    keepAlive(&copy);
  });
  const AllocationCount destroy = countAllocations([&] { copy.reset(); });
  return Lifetime{.build = build, .destroy = destroy};
}

// One insert at the end of a child list that already holds `existing`
// children, as Node::insertChild does. The list is built with the same
// inserts, so its capacity is the one Yoga's list has.
AllocationCount probeInsertAtEnd(std::size_t existing) {
  Node* const child = nullptr;
  std::vector<Node*> children;
  for (std::size_t i = 0; i < existing; ++i) {
    children.insert(children.end(), child);
  }
  keepAlive(&children);
  return countAllocations([&] {
    children.insert(children.end(), child);
    keepAlive(&children);
  });
}

// The overflow block of SmallValueBuffer<4>: one heap block holding two
// vectors, each pushed to once by the fifth value of a style.
struct OverflowBlock {
  std::vector<std::uint32_t> values;
  std::vector<bool> wideElements;
};

AllocationCount probeOverflowPush() {
  std::unique_ptr<OverflowBlock> overflow;
  return countAllocations([&] {
    overflow = std::make_unique<OverflowBlock>();
    overflow->values.push_back(0u);
    overflow->wideElements.push_back(false);
    keepAlive(overflow.get());
  });
}

// The grid style block that GridStyleStorage::ensure creates on the first grid
// setter.
AllocationCount probeGridStyleBlock() {
  std::unique_ptr<GridStyle> grid;
  return countAllocations([&] {
    grid = std::make_unique<GridStyle>();
    keepAlive(grid.get());
  });
}

// The resize of a grid track list from empty to `count` tracks.
AllocationCount probeTrackResize(std::size_t count) {
  GridTrackList tracks;
  return countAllocations([&] {
    tracks.resize(count);
    keepAlive(&tracks);
  });
}

// The list that calculateFlexLine builds for one line: reserved for every
// child of the container, then moved into the FlexLine it returns.
AllocationCount probeFlexLineList(std::size_t childCount) {
  return countAllocations([&] {
    std::vector<Node*> itemsInFlow;
    itemsInFlow.reserve(childCount);
    const FlexLine line{.itemsInFlow = std::move(itemsInFlow)};
    keepAlive(&line);
  });
}

// The sorted child list of OrderedChildren: a copy, made only when the children
// are out of `order`. No test in this file uses display:contents, the case
// that OrderedChildren copies unconditionally.
AllocationCount probeSortedChildren(const Node& container) {
  return countAllocations([&] {
    const auto order = [](const Node* child) { return child->style().order(); };
    const auto& children = container.getChildren();
    std::vector<Node*> copy;
    if (!std::ranges::is_sorted(children, {}, order)) {
      copy.assign(children.begin(), children.end());
      std::ranges::stable_sort(copy, {}, order);
    }
    keepAlive(&copy);
  });
}

// One flex pass of `container` that makes `lines` flex lines.
AllocationCount probeFlexPass(const Node& container, std::size_t lines) {
  AllocationCount total = probeSortedChildren(container);
  const AllocationCount line = probeFlexLineList(container.getChildCount());
  for (std::size_t i = 0; i < lines; ++i) {
    total = add(total, line);
  }
  return total;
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
  expectSame(count, add(nodeAllocation(), probeEmptyChildList().build));
  YGNodeFree(node);
}

TEST_F(YGAllocationTest, node_new_with_config_allocates_one_node) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef node = nullptr;
  const AllocationCount count =
      countAllocations([&] { node = YGNodeNewWithConfig(config); });
  expectSame(count, add(nodeAllocation(), probeEmptyChildList().build));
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
  EXPECT_EQ(
      count.deallocations, 1u + probeEmptyChildList().destroy.deallocations);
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
  // Each node: one `delete` and its empty child list's frees. Plus the two
  // non-empty child lists, one buffer each.
  EXPECT_EQ(
      count.deallocations,
      6u * (1u + probeEmptyChildList().destroy.deallocations) + 2u);
}

// Building the tree

TEST_F(YGAllocationTest, insert_into_empty_parent_allocates_one_slot) {
  YGNodeRef parent = YGNodeNew();
  YGNodeRef child = YGNodeNew();
  const AllocationCount count =
      countAllocations([&] { YGNodeInsertChild(parent, child, 0); });
  expectSame(count, probeInsertAtEnd(0));
  YGNodeFreeRecursive(parent);
}

TEST_F(YGAllocationTest, second_and_third_insert_grow_the_child_list) {
  YGNodeRef parent = YGNodeNew();
  YGNodeRef first = YGNodeNew();
  YGNodeRef second = YGNodeNew();
  YGNodeRef third = YGNodeNew();
  YGNodeInsertChild(parent, first, 0);

  // Capacity 1 to 2 (the STL's growth policy): one allocation, and the old
  // block is freed.
  const AllocationCount grow =
      countAllocations([&] { YGNodeInsertChild(parent, second, 1); });
  expectSame(grow, probeInsertAtEnd(1));

  // Capacity 2 to the next size: one allocation. Its size is the STL's growth
  // policy (4 slots for libstdc++ and libc++, 3 for MSVC).
  const AllocationCount thirdInsert =
      countAllocations([&] { YGNodeInsertChild(parent, third, 2); });
  expectSame(thirdInsert, probeInsertAtEnd(2));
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
  expectSame(count, probeOverflowPush());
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
  expectSame(count, probeOverflowPush());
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
  expectSame(count, add(probeGridStyleBlock(), probeTrackResize(3)));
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
  expectSame(count, probeTrackResize(2));
  YGNodeFree(node);
}

// Layout

TEST_F(YGAllocationTest, first_layout_of_one_flex_line_allocates_one_list) {
  YGNodeRef root = column(10);
  const AllocationCount count = countAllocations([&] { layout(root); });
  // One flex pass with one line of ten slots, freed when the line is done.
  expectSame(count, probeFlexPass(*resolveRef(root), 1));
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, first_layout_of_wrapped_row_allocates_once_per_line) {
  YGNodeRef root = wrappedRow(12);
  const AllocationCount count = countAllocations([&] { layout(root); });
  // Twelve items, two per line: six lines of twelve slots each.
  expectSame(count, probeFlexPass(*resolveRef(root), 6));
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
  expectSame(count, probeFlexPass(*resolveRef(root), 6));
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
  expectSame(count, probeFlexPass(*resolveRef(root), 1));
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
  expectSame(count, probeFlexPass(*resolveRef(root), 2));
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
  // child list (OrderedChildren::copy_), built again on every layout pass, and
  // the sort of the copy.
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
  expectSame(first, probeFlexPass(*resolveRef(root), 1));

  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 21);
  const AllocationCount relayout = countAllocations([&] { layout(root); });
  expectSame(relayout, probeFlexPass(*resolveRef(root), 1));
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
  // The exact count is the sum of about thirty vector sites of the grid pass
  // (TrackSizing, AutoPlacement, GridLayout, GridLanesLayout, AutoRepeat), each
  // a vector object plus its buffers. Asserted where the STL is verified.
  if (!kGridCountsVerified) {
    GTEST_SKIP()
        << "grid pass counts are verified on libstdc++ and libc++ only";
  }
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
  expectSame(
      count,
      add(nodeAllocation(),
          probeChildListCopy(resolveRef(node)->getChildren()).build));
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
  expectSame(
      count,
      add(nodeAllocation(),
          probeChildListCopy(resolveRef(parent)->getChildren()).build));
  YGNodeFree(clone);
  YGNodeFreeRecursive(parent);
}

TEST_F(YGAllocationTest, free_of_a_shared_clone_frees_its_child_list) {
  YGNodeRef parent = column(12);
  YGNodeRef clone = YGNodeClone(parent);
  const AllocationCount count = countAllocations([&] { YGNodeFree(clone); });
  // The node and its child list. The children belong to the original.
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(
      count.deallocations,
      1u +
          probeChildListCopy(resolveRef(parent)->getChildren())
              .destroy.deallocations);
  YGNodeFreeRecursive(parent);
}
