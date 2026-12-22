/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cstddef>
#include <vector>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

namespace {

// Three auto columns, so which item lands where changes the size of the grid
YGNodeRef makeGrid(
    YGConfigRef config,
    YGDisplay display,
    const std::vector<int>& orders) {
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);

  YGNodeRef grid = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(grid, display);
  YGNodeStyleSetGridTemplateColumnsCount(grid, 3);
  for (std::size_t i = 0; i < 3; i++) {
    YGNodeStyleSetGridTemplateColumn(grid, i, YGGridTrackTypeAuto, 0);
  }
  YGNodeInsertChild(root, grid, 0);

  for (std::size_t i = 0; i < orders.size(); i++) {
    YGNodeRef item = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(item, 10.0f * static_cast<float>(i + 1));
    YGNodeStyleSetHeight(item, 7.0f * static_cast<float>(i + 1));
    YGNodeStyleSetOrder(item, orders[i]);
    YGNodeInsertChild(grid, item, i);
  }
  return root;
}

void layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

void expectSameLayout(YGNodeConstRef live, YGNodeConstRef fresh) {
  EXPECT_EQ(YGNodeLayoutGetLeft(live), YGNodeLayoutGetLeft(fresh));
  EXPECT_EQ(YGNodeLayoutGetTop(live), YGNodeLayoutGetTop(fresh));
  EXPECT_EQ(YGNodeLayoutGetWidth(live), YGNodeLayoutGetWidth(fresh));
  EXPECT_EQ(YGNodeLayoutGetHeight(live), YGNodeLayoutGetHeight(fresh));
  const std::size_t count = YGNodeGetChildCount(const_cast<YGNodeRef>(fresh));
  ASSERT_EQ(YGNodeGetChildCount(const_cast<YGNodeRef>(live)), count);
  for (std::size_t i = 0; i < count; i++) {
    SCOPED_TRACE(i);
    expectSameLayout(
        YGNodeGetChild(const_cast<YGNodeRef>(live), i),
        YGNodeGetChild(const_cast<YGNodeRef>(fresh), i));
  }
}

class GridOrderTest : public ::testing::TestWithParam<YGDisplay> {
 protected:
  void SetUp() override {
    config_ = YGConfigNew();
    YGConfigSetExperimentalFeatureEnabled(
        config_, YGExperimentalFeatureGridLanes, true);
  }

  void TearDown() override {
    for (YGNodeRef tree : trees_) {
      YGNodeFreeRecursive(tree);
    }
    YGConfigFree(config_);
  }

  YGNodeRef grid(const std::vector<int>& orders) {
    trees_.push_back(makeGrid(config_, GetParam(), orders));
    return trees_.back();
  }

  YGNodeRef laidOut(const std::vector<int>& orders) {
    YGNodeRef root = grid(orders);
    layout(root);
    return root;
  }

  float itemLeft(YGNodeRef root, std::size_t index) {
    return YGNodeLayoutGetLeft(YGNodeGetChild(YGNodeGetChild(root, 0), index));
  }

  float itemTop(YGNodeRef root, std::size_t index) {
    return YGNodeLayoutGetTop(YGNodeGetChild(YGNodeGetChild(root, 0), index));
  }

  YGConfigRef config_ = nullptr;
  std::vector<YGNodeRef> trees_;
};

TEST_P(GridOrderTest, changing_order_matches_a_fresh_tree) {
  YGNodeRef live = laidOut({0, 0, 0, 0, 0});
  for (const std::vector<int>& orders : std::vector<std::vector<int>>{
           {0, 0, 0, -1, 0}, {2, 0, 1, -1, 0}, {0, 0, 0, 0, 0}}) {
    for (std::size_t i = 0; i < orders.size(); i++) {
      YGNodeStyleSetOrder(
          YGNodeGetChild(YGNodeGetChild(live, 0), i), orders[i]);
    }
    layout(live);
    expectSameLayout(live, laidOut(orders));
  }
}

TEST_P(GridOrderTest, inserting_an_item_matches_a_fresh_tree) {
  YGNodeRef live = laidOut({0, 1, 0, 0});
  YGNodeRef item = YGNodeNewWithConfig(config_);
  YGNodeStyleSetWidth(item, 50);
  YGNodeStyleSetHeight(item, 35);
  YGNodeStyleSetOrder(item, -1);
  YGNodeInsertChild(YGNodeGetChild(live, 0), item, 4);
  layout(live);
  expectSameLayout(live, laidOut({0, 1, 0, 0, -1}));
}

TEST_P(GridOrderTest, changing_order_in_a_clone_matches_a_fresh_tree) {
  YGNodeRef original = laidOut({0, 0, 0, 0});
  YGNodeRef clone = YGNodeClone(original);
  YGNodeRef gridClone = YGNodeClone(YGNodeGetChild(original, 0));
  YGNodeSwapChild(clone, gridClone, 0);
  YGNodeRef itemClone =
      YGNodeClone(YGNodeGetChild(YGNodeGetChild(original, 0), 3));
  YGNodeSwapChild(gridClone, itemClone, 3);
  YGNodeStyleSetOrder(itemClone, -1);
  layout(clone);

  YGNodeRef fresh = laidOut({0, 0, 0, -1});
  EXPECT_EQ(itemLeft(clone, 3), itemLeft(fresh, 3));
  EXPECT_EQ(itemTop(clone, 3), itemTop(fresh, 3));
  expectSameLayout(clone, fresh);
  expectSameLayout(original, laidOut({0, 0, 0, 0}));

  // Frees what the clone owns, the copies its layout made of the items too
  YGNodeFreeRecursive(clone);
}

TEST_P(GridOrderTest, order_under_display_contents_matches_a_fresh_tree) {
  YGNodeRef live = grid({0, 0});
  YGNodeRef fresh = grid({0, 0});
  YGNodeRef liveItem = nullptr;
  for (YGNodeRef root : {live, fresh}) {
    YGNodeRef contents = YGNodeNewWithConfig(config_);
    YGNodeStyleSetDisplay(contents, YGDisplayContents);
    YGNodeRef item = YGNodeNewWithConfig(config_);
    YGNodeStyleSetWidth(item, 45);
    YGNodeStyleSetHeight(item, 9);
    YGNodeStyleSetOrder(item, root == fresh ? -1 : 0);
    YGNodeInsertChild(contents, item, 0);
    YGNodeInsertChild(YGNodeGetChild(root, 0), contents, 2);
    liveItem = root == live ? item : liveItem;
  }
  layout(live);
  YGNodeStyleSetOrder(liveItem, -1);
  layout(live);
  layout(fresh);
  expectSameLayout(live, fresh);
}

TEST_P(GridOrderTest, the_erratum_keeps_document_order) {
  const std::vector<int> orders{2, 1, 0, -1, -2};
  YGNodeRef ordered = laidOut(orders);
  YGNodeRef documentOrder = laidOut({0, 0, 0, 0, 0});
  EXPECT_NE(itemLeft(ordered, 0), itemLeft(documentOrder, 0));

  for (const YGErrata errata :
       {YGErrataGridIgnoresOrder, YGErrataClassic, YGErrataAll}) {
    SCOPED_TRACE(YGErrataToString(errata));
    YGConfigSetErrata(config_, errata);
    YGNodeRef old = laidOut(orders);
    for (std::size_t i = 0; i < orders.size(); i++) {
      EXPECT_EQ(itemLeft(old, i), itemLeft(documentOrder, i));
      EXPECT_EQ(itemTop(old, i), itemTop(documentOrder, i));
    }
  }

  // A tree laid out without the bit is laid out again once its config changes
  YGConfigSetErrata(config_, YGErrataGridIgnoresOrder);
  layout(ordered);
  EXPECT_EQ(itemLeft(ordered, 0), itemLeft(documentOrder, 0));
  YGConfigSetErrata(config_, YGErrataNone);
  layout(ordered);
  expectSameLayout(ordered, laidOut(orders));
  EXPECT_NE(itemLeft(ordered, 0), itemLeft(documentOrder, 0));
}

INSTANTIATE_TEST_SUITE_P(
    Displays,
    GridOrderTest,
    ::testing::Values(YGDisplayGrid, YGDisplayGridLanes),
    [](const ::testing::TestParamInfo<YGDisplay>& info) {
      return info.param == YGDisplayGrid ? "Grid" : "GridLanes";
    });

} // namespace
