/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/algorithm/FlexLine.h>
#include <yoga/algorithm/OrderedChildren.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <yoga/node/NodeRareData.h>
#include <yoga/style/GridStyle.h>
#include <yoga/style/GridTrackSize.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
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
// The `DISABLED_` twin left asserts the target of the grid pass
// (nacar/docs/spikes/2026-12-17-perf-plan.md): a grid relayout with no
// allocation. Its recorded numbers are libstdc++'s. The grid pass has about
// thirty vector sites that are not enumerated, so its exact counts are asserted
// only where the standard library is verified (libstdc++ and libc++) and are
// skipped elsewhere.

namespace {

using facebook::yoga::Event;
using facebook::yoga::FlexLineItems;
using facebook::yoga::GridStyle;
using facebook::yoga::GridTrackList;
using facebook::yoga::GridTrackSize;
using facebook::yoga::Node;
using facebook::yoga::NodeRareData;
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

// A column of `count` leaves whose `order` runs against document order.
YGNodeRef unsortedColumn(std::size_t count) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 100);
  for (std::size_t i = 0; i < count; ++i) {
    YGNodeRef child = leaf(20);
    YGNodeStyleSetWidth(child, 20);
    YGNodeStyleSetOrder(child, static_cast<int32_t>(count - 1 - i));
    YGNodeInsertChild(root, child, i);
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

constexpr std::size_t kNestedNodes = 2000;
constexpr std::size_t kNestedFanout = 8;
constexpr float kCharWidth = 7.0f;
constexpr float kLineHeight = 18.0f;

// A text leaf whose context holds its length in characters, so the call
// allocates nothing.
YGSize measureText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  const float natural = static_cast<float>(reinterpret_cast<std::uintptr_t>(
                            YGNodeGetContext(node))) *
      kCharWidth;
  if (widthMode == YGMeasureModeUndefined) {
    return YGSize{.width = natural, .height = kLineHeight};
  }
  const float available =
      widthMode == YGMeasureModeExactly ? width : std::min(width, natural);
  const float lines =
      std::max(1.0f, std::ceil(natural / std::max(width, kCharWidth)));
  return YGSize{.width = available, .height = lines * kLineHeight};
}

void styleNestedLeaf(YGNodeRef node, std::size_t index, bool text) {
  if (text) {
    YGNodeSetMeasureFunc(node, measureText);
    YGNodeSetContext(
        node,
        reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(8 + (index * 37) % 60)));
    YGNodeStyleSetMargin(node, YGEdgeAll, 2.0f);
    return;
  }
  YGNodeStyleSetWidth(node, 40.0f + static_cast<float>(index % 4) * 10.0f);
  YGNodeStyleSetHeight(node, 16.0f + static_cast<float>(index % 3) * 4.0f);
  if (index % 6 == 0) {
    YGNodeStyleSetFlexGrow(node, 1.0f);
  }
}

// The shape of the bench's nested and text trees: built breadth-first, every
// container takes up to kNestedFanout children, and containers alternate
// between columns and rows by depth.
YGNodeRef nestedTree(std::size_t count, bool text) {
  struct Pending {
    YGNodeRef node;
    std::size_t depth;
  };
  YGNodeRef root = YGNodeNew();
  std::vector<Pending> queue{Pending{.node = root, .depth = 0}};
  std::size_t created = 1;
  std::size_t next = 0;
  while (created < count) {
    const Pending parent = queue[next++];
    const bool isColumn = parent.depth % 2 == 0;
    YGNodeStyleSetFlexDirection(
        parent.node, isColumn ? YGFlexDirectionColumn : YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(parent.node, isColumn ? YGWrapNoWrap : YGWrapWrap);
    YGNodeStyleSetPadding(parent.node, YGEdgeAll, 4.0f);
    YGNodeStyleSetGap(parent.node, YGGutterAll, 2.0f);
    for (std::size_t k = 0; k < kNestedFanout && created < count;
         ++k, ++created) {
      YGNodeRef child = YGNodeNew();
      YGNodeInsertChild(parent.node, child, k);
      queue.push_back(Pending{.node = child, .depth = parent.depth + 1});
    }
  }
  for (std::size_t i = next; i < queue.size(); ++i) {
    styleNestedLeaf(queue[i].node, i - next, text);
  }
  return root;
}

YGNodeRef firstLeaf(YGNodeRef root) {
  YGNodeRef node = root;
  while (YGNodeGetChildCount(node) > 0) {
    node = YGNodeGetChild(node, 0);
  }
  return node;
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
// Release does, for the buffer of a flex line). Storing the address in a
// volatile sink makes the object escape, so the probe keeps the calls it
// measures.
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

// An empty child list taken from its node, as Node::releaseChildren does.
AllocationCount probeTakenChildList() {
  std::vector<Node*> list;
  keepAlive(&list);
  return countAllocations([&] {
    const std::vector<Node*> taken = std::exchange(list, {});
    keepAlive(&taken);
  });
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

// The buffer of the flex-line items of one container, allocated once per flex
// pass when the children do not fit inline.
AllocationCount probeFlexLineBuffer(std::size_t childCount) {
  return countAllocations([&] {
    if (childCount > FlexLineItems::kInlineCapacity) {
      std::allocator<Node*> allocator;
      Node** items = allocator.allocate(childCount);
      keepAlive(items);
      allocator.deallocate(items, childCount);
    }
  });
}

// The sorted child list of OrderedChildren. Children out of `order` are sorted
// in an inline array up to 16 of them, and allocate nothing. Above 16 they are
// copied and the copy is stable_sorted. display:contents, which copies too, is
// not part of this probe.
AllocationCount probeSortedChildren(const Node& container) {
  return countAllocations([&] {
    const auto order = [](const Node* child) { return child->style().order(); };
    const auto& children = container.getChildren();
    // optional, as in OrderedChildren: a vector object that is never built
    // costs nothing, even where each vector object allocates a debug proxy.
    std::optional<std::vector<Node*>> copy;
    if (!std::ranges::is_sorted(children, {}, order) && children.size() > 16) {
      copy.emplace(children.begin(), children.end());
      std::ranges::stable_sort(*copy, {}, order);
    }
    keepAlive(&copy);
  });
}

// One flex pass of `container`: its sorted child list, then the line items.
AllocationCount probeFlexPass(const Node& container) {
  return add(
      probeSortedChildren(container),
      probeFlexLineBuffer(container.getChildCount()));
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
  // Each node: its child list is taken, then one `delete` and its empty child
  // list's frees. Plus the two non-empty child lists, one buffer each.
  const AllocationCount taken = probeTakenChildList();
  EXPECT_EQ(count.allocations, 6u * taken.allocations);
  EXPECT_EQ(
      count.deallocations,
      6u *
              (1u + probeEmptyChildList().destroy.deallocations +
               taken.deallocations) +
          2u);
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

TEST_F(YGAllocationTest, first_layout_allocates_nothing) {
  // Up to kInlineCapacity children, the items of a flex pass stay inline.
  YGNodeRef root = wrappedRow(12);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    first_layout_past_inline_capacity_allocates_one_buffer) {
  YGNodeRef root = column(20);
  const AllocationCount count = countAllocations([&] { layout(root); });
  // Twenty items do not fit inline: one buffer for the flex pass, freed with
  // it.
  expectSame(count, probeFlexPass(*resolveRef(root)));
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

TEST_F(YGAllocationTest, relayout_after_leaf_restyle_allocates_nothing) {
  // Issue react/yoga#2232: the flex line list was allocated again for each
  // line.
  YGNodeRef root = wrappedRow(12);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    relayout_after_single_line_leaf_restyle_allocates_nothing) {
  YGNodeRef root = column(3);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 1), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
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

TEST_F(YGAllocationTest, relayout_after_leaf_remeasure_allocates_nothing) {
  // Four leaves of 40 and one text leaf of 10 in a row that wraps at 100.
  YGNodeRef root = wrappedRow(4);
  YGNodeRef text = YGNodeNew();
  YGNodeSetMeasureFunc(text, measureFixed);
  YGNodeInsertChild(root, text, 4);
  layout(root);
  YGNodeMarkDirty(text);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    unsorted_order_within_inline_capacity_allocates_nothing) {
  YGNodeRef root = unsortedColumn(4);
  const AllocationCount first = countAllocations([&] { layout(root); });
  EXPECT_EQ(first.allocations, 0u);
  EXPECT_EQ(first.deallocations, 0u);

  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 21);
  const AllocationCount relayout = countAllocations([&] { layout(root); });
  EXPECT_EQ(relayout.allocations, 0u);
  EXPECT_EQ(relayout.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, unsorted_order_at_inline_capacity_allocates_nothing) {
  YGNodeRef root = unsortedColumn(16);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, unsorted_order_past_inline_capacity_copies_and_sorts) {
  // Seventeen children out of order: OrderedChildren copies them and
  // stable_sorts the copy, and the flex pass keeps one buffer for its items.
  YGNodeRef root = unsortedColumn(17);
  const AllocationCount count = countAllocations([&] { layout(root); });
  expectSame(count, probeFlexPass(*resolveRef(root)));
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, equal_order_keeps_document_order_when_sorted_inline) {
  // Orders 2, 1, 1, 0, 1 in document order. Children with equal `order` keep
  // document order: 3, then 1, 2, 4, then 0.
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetHeight(root, 200);
  const int32_t orders[] = {2, 1, 1, 0, 1};
  for (std::size_t i = 0; i < std::size(orders); ++i) {
    YGNodeRef child = leaf(20);
    YGNodeStyleSetWidth(child, 20);
    YGNodeStyleSetOrder(child, orders[i]);
    YGNodeInsertChild(root, child, i);
  }
  layout(root);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 3)), 0.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 1)), 20.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 2)), 40.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 4)), 60.0f);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetTop(YGNodeGetChild(root, 0)), 80.0f);
  YGNodeFreeRecursive(root);
}

namespace {

// The allocations of the first layout of a four-column grid of `count` leaves
AllocationCount gridLayoutAllocations(
    YGDisplay display,
    std::size_t count,
    bool reversed,
    AllocationCount* sortedChildren = nullptr) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, display);
  YGNodeStyleSetGridTemplateColumnsCount(root, 4);
  for (std::size_t i = 0; i < 4; ++i) {
    YGNodeStyleSetGridTemplateColumn(root, i, YGGridTrackTypeFr, 1);
  }
  YGNodeStyleSetWidth(root, 400);
  for (std::size_t i = 0; i < count; ++i) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetHeight(child, 10);
    YGNodeStyleSetOrder(
        child, reversed ? static_cast<int32_t>(count - 1 - i) : 0);
    YGNodeInsertChild(root, child, i);
  }

  const AllocationCount result = countAllocations([&] { layout(root); });
  if (sortedChildren != nullptr) {
    *sortedChildren = probeSortedChildren(*resolveRef(root));
  }
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return result;
}

} // namespace

// Grid and grid lanes place their items from the same sorted list. The items
// are all one cell, so `order` moves them and changes no track count.
TEST_F(YGAllocationTest, grid_order_within_inline_capacity_allocates_no_more) {
  for (const YGDisplay display : {YGDisplayGrid, YGDisplayGridLanes}) {
    // The first grid layout of the process also builds the default grid style
    gridLayoutAllocations(display, 16, false);
    expectSame(
        gridLayoutAllocations(display, 16, true),
        gridLayoutAllocations(display, 16, false));
  }
}

TEST_F(YGAllocationTest, grid_order_past_inline_capacity_copies_and_sorts) {
  for (const YGDisplay display : {YGDisplayGrid, YGDisplayGridLanes}) {
    gridLayoutAllocations(display, 17, false);
    AllocationCount sortedChildren{};
    const AllocationCount reversed =
        gridLayoutAllocations(display, 17, true, &sortedChildren);
    expectSame(
        reversed,
        add(gridLayoutAllocations(display, 17, false), sortedChildren));
  }
}

TEST_F(YGAllocationTest, nested_contents_children_are_copied_at_once) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef parent = root;
  for (int level = 0; level < 3; ++level) {
    for (std::size_t i = 0; i < 4; ++i) {
      YGNodeInsertChild(parent, YGNodeNew(), i);
    }
    YGNodeRef wrapper = YGNodeNew();
    YGNodeStyleSetDisplay(wrapper, YGDisplayContents);
    YGNodeInsertChild(parent, wrapper, 4);
    parent = wrapper;
  }

  const AllocationCount copy = countAllocations([&] {
    std::optional<std::vector<Node*>> children;
    children.emplace(std::size_t{12});
    keepAlive(&children);
  });
  const AllocationCount ordered = countAllocations([&] {
    const facebook::yoga::OrderedChildren children{resolveRef(root)};
    EXPECT_EQ(children.end() - children.begin(), 12);
  });
  expectSame(ordered, copy);
  YGNodeFreeRecursive(root);
}

// Steady state: a relayout of a built tree allocates nothing and frees nothing.

TEST_F(YGAllocationTest, nested_root_resize_relayout_allocates_nothing) {
  YGNodeRef root = nestedTree(kNestedNodes, false);
  YGNodeCalculateLayout(root, 800, 600, YGDirectionLTR);
  const AllocationCount count = countAllocations(
      [&] { YGNodeCalculateLayout(root, 640, 600, YGDirectionLTR); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, nested_leaf_restyle_relayout_allocates_nothing) {
  YGNodeRef root = nestedTree(kNestedNodes, false);
  layout(root);
  YGNodeStyleSetHeight(firstLeaf(root), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, text_root_resize_relayout_allocates_nothing) {
  YGNodeRef root = nestedTree(kNestedNodes, true);
  YGNodeCalculateLayout(root, 800, 600, YGDirectionLTR);
  const AllocationCount count = countAllocations(
      [&] { YGNodeCalculateLayout(root, 640, 600, YGDirectionLTR); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(YGAllocationTest, text_leaf_remeasure_relayout_allocates_nothing) {
  YGNodeRef root = nestedTree(kNestedNodes, true);
  layout(root);
  YGNodeMarkDirty(firstLeaf(root));
  const AllocationCount count = countAllocations([&] { layout(root); });
  EXPECT_EQ(count.allocations, 0u);
  EXPECT_EQ(count.deallocations, 0u);
  YGNodeFreeRecursive(root);
}

TEST_F(
    YGAllocationTest,
    flat_relayout_after_leaf_restyle_allocates_one_buffer) {
  // Forty children do not fit inline: each flex pass of the root allocates the
  // buffer once, the same as before the change for a single line.
  YGNodeRef root = column(40);
  layout(root);
  YGNodeStyleSetHeight(YGNodeGetChild(root, 0), 11);
  const AllocationCount count = countAllocations([&] { layout(root); });
  expectSame(count, probeFlexPass(*resolveRef(root)));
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

float baselineAtBottom(YGNodeConstRef /*node*/, float /*width*/, float height) {
  return height;
}

void ignoreDirtied(YGNodeConstRef /*node*/) {}

// The one block that holds the values few nodes set.
AllocationCount rareDataAllocation() {
  return AllocationCount{
      .allocations = 1, .bytes = sizeof(NodeRareData), .deallocations = 0};
}

TEST_F(YGAllocationTest, a_default_value_allocates_no_rare_data) {
  YGNodeRef parent = YGNodeNew();
  YGNodeRef child = leaf();
  YGNodeInsertChild(parent, child, 0);
  layout(parent);
  const AllocationCount count = countAllocations([&] {
    YGNodeSetBaselineFunc(child, nullptr);
    YGNodeSetDirtiedFunc(child, nullptr);
    YGNodeSetMinContentMeasureFunc(child, nullptr);
    YGNodeSetMinContentWidth(child, YGUndefined);
    YGNodeSetMinContentHeight(child, YGUndefined);
    // Silences the dirtied callback while it detaches the child
    YGNodeRemoveChild(parent, child);
  });
  EXPECT_EQ(count.allocations, 0u);
  YGNodeFree(child);
  YGNodeFree(parent);
}

TEST_F(YGAllocationTest, the_first_rare_value_allocates_one_block) {
  YGNodeRef node = YGNodeNew();
  const AllocationCount first =
      countAllocations([&] { YGNodeSetBaselineFunc(node, baselineAtBottom); });
  const AllocationCount rest = countAllocations([&] {
    YGNodeSetDirtiedFunc(node, ignoreDirtied);
    YGNodeSetMinContentMeasureFunc(node, measureFixed);
    YGNodeSetMinContentWidth(node, 1);
    YGNodeSetMinContentHeight(node, 2);
  });
  expectSame(first, rareDataAllocation());
  expectSame(rest, AllocationCount{});

  const Lifetime children = probeEmptyChildList();
  const AllocationCount freed = countAllocations([&] { YGNodeFree(node); });
  EXPECT_EQ(freed.deallocations, 2u + children.destroy.deallocations);
}

TEST_F(YGAllocationTest, clone_of_a_node_with_rare_data_copies_it) {
  YGNodeRef node = leaf();
  YGNodeSetBaselineFunc(node, baselineAtBottom);
  YGNodeRef clone = nullptr;
  const AllocationCount count =
      countAllocations([&] { clone = YGNodeClone(node); });
  expectSame(
      count,
      add(add(nodeAllocation(), rareDataAllocation()),
          probeChildListCopy(resolveRef(node)->getChildren()).build));
  YGNodeFree(clone);
  YGNodeFree(node);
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
