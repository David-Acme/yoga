/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/event/event.h>
#include <yoga/style/Style.h>

#include <cstddef>
#include <memory>
#include <vector>

#include "util/AllocationCounter.h"

// Each flow below frees everything it allocates through the public API, in an
// order the API allows, and the test checks that the live allocation count is
// the same as before the flow. Under the CI sanitizer job (Clang ASan and
// UBSan, libstdc++), LeakSanitizer reports any block that is still allocated
// when the process exits, so a flow that leaks fails there too.
//
// Flows that the API does not allow are not tested: a config must outlive the
// nodes that use it, and a clone's children must outlive the clone's owners.

namespace {

using facebook::yoga::Event;
using facebook::yoga::test::liveAllocations;

class YGLifecycleLeakTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Event::reset();
    // The default grid style is built on first use and lives as long as the
    // process. It is not a flow's leak, but its empty containers hold a block
    // each under MSVC's debug STL, so build it before counting.
    static_cast<void>(facebook::yoga::Style{}.gridTemplateColumns());
    live_ = liveAllocations();
  }

  void TearDown() override {
    Event::reset();
  }

  std::ptrdiff_t live_ = 0;
};

YGNodeRef leaf(float height = 10.0f) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetHeight(node, height);
  return node;
}

void layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

YGSize measureText(
    YGNodeConstRef node,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  const auto* length = static_cast<const std::size_t*>(YGNodeGetContext(node));
  return YGSize{.width = static_cast<float>(*length), .height = 10.0f};
}

YGSize measureMinContent(
    YGNodeConstRef /*node*/,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  return YGSize{.width = 4.0f, .height = 10.0f};
}

float baseline(YGNodeConstRef /*node*/, float /*width*/, float height) {
  return height;
}

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
int gDirtied = 0;

void countDirtied(YGNodeConstRef /*node*/) {
  ++gDirtied;
}

} // namespace

TEST_F(YGLifecycleLeakTest, shared_children_survive_clone_layout_and_free) {
  YGNodeRef parent = YGNodeNew();
  YGNodeStyleSetWidth(parent, 100);
  YGNodeStyleSetHeight(parent, 100);
  for (std::size_t i = 0; i < 3; ++i) {
    YGNodeInsertChild(parent, leaf(), i);
  }

  // The clone shares the children with the parent. Laying it out clones them
  // (the children's owner is the parent, not the clone), so the clone owns
  // copies after the layout.
  YGNodeRef clone = YGNodeClone(parent);
  YGNodeStyleSetWidth(clone, 120);
  layout(clone);
  ASSERT_EQ(YGNodeGetOwner(YGNodeGetChild(clone, 0)), clone);

  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(parent);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, clone_freed_before_the_original_is_laid_out) {
  YGNodeRef parent = YGNodeNew();
  for (std::size_t i = 0; i < 2; ++i) {
    YGNodeInsertChild(parent, leaf(), i);
  }
  layout(parent);
  YGNodeRef clone = YGNodeClone(parent);
  YGNodeFree(clone);
  layout(parent);
  YGNodeFreeRecursive(parent);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, reset_releases_grid_and_pool_storage) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetGridTemplateColumnsCount(node, 3);
  YGNodeStyleSetGridTemplateColumn(node, 0, YGGridTrackTypePoints, 30);
  YGNodeStyleSetGridTemplateRowsCount(node, 2);
  YGNodeStyleSetGridTemplateAreasCount(node, 2, 2, 1);
  YGNodeStyleSetGridTemplateArea(node, 0, "main", 1, 3, 1, 3);
  YGNodeStyleSetWidth(node, 10.5f);
  YGNodeStyleSetHeight(node, 10.5f);
  YGNodeStyleSetMinWidth(node, 10.5f);
  YGNodeStyleSetMaxWidth(node, 10.5f);
  YGNodeStyleSetMaxHeight(node, 10.5f);

  YGNodeReset(node);
  YGNodeFree(node);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, config_freed_after_its_nodes) {
  YGConfigRef config = YGConfigNew();
  YGNodeRef parent = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(parent, 100);
  YGNodeStyleSetHeight(parent, 100);
  for (std::size_t i = 0; i < 2; ++i) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeInsertChild(parent, child, i);
  }
  layout(parent);
  YGNodeFreeRecursive(parent);
  YGConfigFree(config);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, node_moved_to_another_config_outlives_the_first) {
  YGConfigRef first = YGConfigNew();
  YGConfigRef second = YGConfigNew();
  YGNodeRef node = YGNodeNewWithConfig(first);
  YGNodeSetConfig(node, second);
  YGConfigFree(first);
  layout(node);
  YGNodeFree(node);
  YGConfigFree(second);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, deep_chain_is_freed_recursively) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef current = root;
  // Layout recurses once per level. 300 levels need more than the 1 MB default
  // stack of Windows (MSVC and MinGW), so 100 is the depth that runs there.
  for (std::size_t depth = 0; depth < 100; ++depth) {
    YGNodeRef child = leaf(1.0f);
    YGNodeInsertChild(current, child, 0);
    current = child;
  }
  layout(root);
  YGNodeFreeRecursive(root);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, wide_tree_with_shared_lines_is_freed_recursively) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidth(root, 300);
  for (std::size_t row = 0; row < 20; ++row) {
    YGNodeRef container = YGNodeNew();
    YGNodeStyleSetWidth(container, 90);
    YGNodeStyleSetFlexDirection(container, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(container, YGWrapWrap);
    YGNodeInsertChild(root, container, row);
    for (std::size_t column = 0; column < 20; ++column) {
      YGNodeRef item = leaf(8.0f);
      YGNodeStyleSetWidth(item, 20);
      YGNodeInsertChild(container, item, column);
    }
  }
  layout(root);
  YGNodeFreeRecursive(root);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, callbacks_and_contexts_are_released_with_nodes) {
  gDirtied = 0;
  {
    std::vector<std::unique_ptr<std::size_t>> lengths;
    YGNodeRef root = YGNodeNew();
    for (std::size_t i = 0; i < 4; ++i) {
      lengths.push_back(std::make_unique<std::size_t>(12 + i));
      YGNodeRef text = YGNodeNew();
      YGNodeSetContext(text, lengths.back().get());
      YGNodeSetMeasureFunc(text, measureText);
      YGNodeSetMinContentMeasureFunc(text, measureMinContent);
      YGNodeSetBaselineFunc(text, baseline);
      YGNodeSetDirtiedFunc(text, countDirtied);
      YGNodeInsertChild(root, text, i);
    }
    layout(root);
    YGNodeMarkDirty(YGNodeGetChild(root, 1));
    layout(root);
    EXPECT_EQ(gDirtied, 1);
    YGNodeFreeRecursive(root);
  }
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, grid_track_lists_and_areas_are_released) {
  YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetWidth(grid, 300);
  YGNodeStyleSetHeight(grid, 200);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 4);
  YGNodeStyleSetGridTemplateColumn(grid, 0, YGGridTrackTypePoints, 30);
  YGNodeStyleSetGridTemplateColumn(grid, 1, YGGridTrackTypePercent, 20);
  YGNodeStyleSetGridTemplateColumnMinMax(
      grid, 2, YGGridTrackTypePoints, 10, YGGridTrackTypeFr, 1);
  YGNodeStyleSetGridTemplateColumn(grid, 3, YGGridTrackTypeAuto, 0);
  YGNodeStyleSetGridTemplateRowsCount(grid, 2);
  YGNodeStyleSetGridTemplateRowMinMax(
      grid, 0, YGGridTrackTypePoints, 10, YGGridTrackTypeFr, 1);
  YGNodeStyleSetGridTemplateRow(grid, 1, YGGridTrackTypeFitContent, 50);
  YGNodeStyleSetGridAutoColumnsCount(grid, 1);
  YGNodeStyleSetGridAutoColumnMinMax(
      grid, 0, YGGridTrackTypePoints, 5, YGGridTrackTypeMaxContent, 0);
  YGNodeStyleSetGridAutoRowsCount(grid, 1);
  YGNodeStyleSetGridTemplateAreasCount(grid, 2, 2, 3);
  YGNodeStyleSetGridTemplateArea(grid, 0, "header", 1, 2, 1, 3);
  YGNodeStyleSetGridTemplateArea(grid, 1, "sidebar", 2, 3, 1, 2);
  YGNodeStyleSetGridTemplateArea(grid, 2, "main", 2, 3, 2, 3);

  YGNodeRef placed = leaf(20.0f);
  YGNodeStyleSetGridArea(placed, "main");
  YGNodeInsertChild(grid, placed, 0);
  YGNodeRef lined = leaf(20.0f);
  YGNodeStyleSetGridColumnStart(lined, 2);
  YGNodeStyleSetGridColumnEndSpan(lined, 2);
  YGNodeInsertChild(grid, lined, 1);
  layout(grid);

  YGNodeRef copy = YGNodeNew();
  YGNodeCopyStyle(copy, grid);
  YGNodeFree(copy);
  YGNodeFreeRecursive(grid);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, set_children_and_remove_all_release_the_children) {
  YGNodeRef parent = YGNodeNew();
  YGNodeRef children[3] = {leaf(), leaf(), leaf()};
  YGNodeSetChildren(parent, children, 3);
  layout(parent);
  YGNodeRemoveAllChildren(parent);
  for (YGNodeRef child : children) {
    YGNodeFree(child);
  }
  YGNodeFree(parent);
  EXPECT_EQ(liveAllocations(), live_);
}

TEST_F(YGLifecycleLeakTest, freeing_children_one_by_one_empties_the_parent) {
  YGNodeRef parent = YGNodeNew();
  for (std::size_t i = 0; i < 3; ++i) {
    YGNodeInsertChild(parent, leaf(), i);
  }
  layout(parent);
  while (YGNodeGetChildCount(parent) > 0) {
    YGNodeFree(YGNodeGetChild(parent, 0));
  }
  YGNodeFree(parent);
  EXPECT_EQ(liveAllocations(), live_);
}
