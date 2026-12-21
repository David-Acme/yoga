/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

#include <cmath>
#include <utility>
#include <vector>

#include "util/AllocationCounter.h"

// The values that few nodes set (the baseline, dirtied and min-content
// callbacks, and the min-content sizes) follow their node through every
// operation that copies, moves or clears one, and each callback is called on
// the node that holds it.

namespace {

using facebook::yoga::Node;
using facebook::yoga::resolveRef;
using facebook::yoga::test::liveAllocations;

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::vector<YGNodeConstRef> gDirtied;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::vector<YGNodeConstRef> gBaselines;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::vector<YGNodeConstRef> gMinContents;

// Releases the logs' storage too: `clear()` would keep it and the leak checks
// count it.
void releaseCallLogs() {
  std::vector<YGNodeConstRef>{}.swap(gDirtied);
  std::vector<YGNodeConstRef>{}.swap(gBaselines);
  std::vector<YGNodeConstRef>{}.swap(gMinContents);
}

void dirtied(YGNodeConstRef node) {
  gDirtied.push_back(node);
}

void otherDirtied(YGNodeConstRef /*node*/) {}

float baseline(YGNodeConstRef node, float /*width*/, float height) {
  gBaselines.push_back(node);
  return height / 2;
}

YGSize measure(
    YGNodeConstRef /*node*/,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  return YGSize{.width = 30.0f, .height = 10.0f};
}

YGSize minContent(
    YGNodeConstRef node,
    float /*width*/,
    YGMeasureMode /*widthMode*/,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  gMinContents.push_back(node);
  return YGSize{.width = 20.0f, .height = 10.0f};
}

void layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

void setAll(YGNodeRef node) {
  YGNodeSetMeasureFunc(node, measure);
  YGNodeSetMinContentMeasureFunc(node, minContent);
  YGNodeSetBaselineFunc(node, baseline);
  YGNodeSetDirtiedFunc(node, dirtied);
  YGNodeSetMinContentWidth(node, 7);
  YGNodeSetMinContentHeight(node, 8);
}

void expectAll(YGNodeRef node) {
  EXPECT_TRUE(YGNodeHasMinContentMeasureFunc(node));
  EXPECT_TRUE(YGNodeHasBaselineFunc(node));
  EXPECT_EQ(YGNodeGetDirtiedFunc(node), &dirtied);
  EXPECT_EQ(YGNodeGetMinContentWidth(node), 7);
  EXPECT_EQ(YGNodeGetMinContentHeight(node), 8);
}

void expectNone(YGNodeConstRef node) {
  EXPECT_FALSE(YGNodeHasMinContentMeasureFunc(node));
  EXPECT_FALSE(YGNodeHasBaselineFunc(node));
  EXPECT_EQ(YGNodeGetDirtiedFunc(node), nullptr);
  EXPECT_TRUE(std::isnan(YGNodeGetMinContentWidth(node)));
  EXPECT_TRUE(std::isnan(YGNodeGetMinContentHeight(node)));
}

// A row that aligns by baseline and is too narrow for its two leaves, so a
// layout calls the baseline and the min-content callbacks of both.
YGNodeRef narrowBaselineRow(const YGConfigRef config) {
  YGNodeRef row = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(row, YGAlignBaseline);
  YGNodeStyleSetWidth(row, 45);
  YGNodeStyleSetHeight(row, 40);
  for (size_t i = 0; i < 2; ++i) {
    YGNodeRef item = YGNodeNewWithConfig(config);
    YGNodeSetMeasureFunc(item, measure);
    YGNodeSetMinContentMeasureFunc(item, minContent);
    YGNodeSetBaselineFunc(item, baseline);
    YGNodeSetDirtiedFunc(item, dirtied);
    YGNodeStyleSetFlexShrink(item, 1);
    YGNodeInsertChild(row, item, i);
  }
  return row;
}

bool contains(const std::vector<YGNodeConstRef>& calls, YGNodeConstRef node) {
  for (YGNodeConstRef call : calls) {
    if (call == node) {
      return true;
    }
  }
  return false;
}

class YGNodeRareDataTest : public ::testing::Test {
 protected:
  void SetUp() override {
    releaseCallLogs();
  }

  void TearDown() override {
    releaseCallLogs();
  }
};

} // namespace

TEST_F(YGNodeRareDataTest, a_new_node_has_the_defaults) {
  YGNodeRef node = YGNodeNew();
  expectNone(node);
  YGNodeFree(node);
}

TEST_F(YGNodeRareDataTest, each_value_is_stored_on_its_own) {
  YGNodeRef node = YGNodeNew();

  YGNodeSetBaselineFunc(node, baseline);
  EXPECT_TRUE(YGNodeHasBaselineFunc(node));
  EXPECT_FALSE(YGNodeHasMinContentMeasureFunc(node));
  EXPECT_EQ(YGNodeGetDirtiedFunc(node), nullptr);
  EXPECT_TRUE(std::isnan(YGNodeGetMinContentWidth(node)));
  EXPECT_TRUE(std::isnan(YGNodeGetMinContentHeight(node)));

  YGNodeSetMinContentHeight(node, 0);
  EXPECT_EQ(YGNodeGetMinContentHeight(node), 0);
  EXPECT_TRUE(std::isnan(YGNodeGetMinContentWidth(node)));

  YGNodeSetBaselineFunc(node, nullptr);
  YGNodeSetMinContentHeight(node, YGUndefined);
  expectNone(node);
  YGNodeFree(node);
}

TEST_F(YGNodeRareDataTest, a_clone_has_its_own_copy) {
  const auto live = liveAllocations();
  YGNodeRef node = YGNodeNew();
  setAll(node);

  YGNodeRef clone = YGNodeClone(node);
  expectAll(clone);

  YGNodeSetBaselineFunc(clone, nullptr);
  YGNodeSetDirtiedFunc(clone, otherDirtied);
  YGNodeSetMinContentWidth(clone, 100);
  expectAll(node);

  YGNodeSetMinContentHeight(node, 200);
  EXPECT_EQ(YGNodeGetMinContentHeight(clone), 8);

  YGNodeFree(node);
  EXPECT_FALSE(YGNodeHasBaselineFunc(clone));
  EXPECT_TRUE(YGNodeHasMinContentMeasureFunc(clone));
  EXPECT_EQ(YGNodeGetDirtiedFunc(clone), &otherDirtied);
  EXPECT_EQ(YGNodeGetMinContentWidth(clone), 100);
  YGNodeFree(clone);
  EXPECT_EQ(liveAllocations(), live);
}

TEST_F(
    YGNodeRareDataTest,
    the_dirtied_callback_gets_the_node_that_was_dirtied) {
  YGNodeRef node = YGNodeNew();
  YGNodeSetMeasureFunc(node, measure);
  YGNodeSetDirtiedFunc(node, dirtied);
  layout(node);
  YGNodeRef clone = YGNodeClone(node);

  YGNodeMarkDirty(clone);
  ASSERT_EQ(gDirtied.size(), 1u);
  EXPECT_EQ(gDirtied[0], clone);

  YGNodeMarkDirty(node);
  ASSERT_EQ(gDirtied.size(), 2u);
  EXPECT_EQ(gDirtied[1], node);

  YGNodeFree(clone);
  YGNodeFree(node);
}

TEST_F(YGNodeRareDataTest, a_moved_node_keeps_them) {
  const auto live = liveAllocations();
  YGNodeRef node = YGNodeNew();
  setAll(node);
  {
    Node moved{std::move(*resolveRef(node))};
    expectAll(&moved);

    gDirtied.clear();
    moved.setDirty(false);
    moved.setDirty(true);
    ASSERT_EQ(gDirtied.size(), 1u);
    EXPECT_EQ(gDirtied[0], &moved);

    EXPECT_EQ(moved.baseline(30, 10), 5);
    ASSERT_EQ(gBaselines.size(), 1u);
    EXPECT_EQ(gBaselines[0], &moved);
  }
  YGNodeFree(node);
  releaseCallLogs();
  EXPECT_EQ(liveAllocations(), live);
}

TEST_F(YGNodeRareDataTest, reset_clears_them_and_frees_their_storage) {
  YGNodeRef fresh = YGNodeNew();
  const auto live = liveAllocations();
  YGNodeRef node = YGNodeNew();
  const auto liveNode = liveAllocations();
  setAll(node);

  YGNodeReset(node);
  expectNone(node);
  EXPECT_FALSE(YGNodeHasMeasureFunc(node));
  EXPECT_EQ(liveAllocations(), liveNode);
  EXPECT_TRUE(gDirtied.empty());

  setAll(node);
  expectAll(node);
  YGNodeFree(node);
  releaseCallLogs();
  EXPECT_EQ(liveAllocations(), live);
  YGNodeFree(fresh);
}

TEST_F(YGNodeRareDataTest, copy_style_leaves_them_alone) {
  YGNodeRef source = YGNodeNew();
  setAll(source);
  YGNodeStyleSetWidth(source, 10);
  YGNodeRef plain = YGNodeNew();
  YGNodeCopyStyle(plain, source);
  expectNone(plain);

  YGNodeRef target = YGNodeNew();
  setAll(target);
  YGNodeRef empty = YGNodeNew();
  YGNodeStyleSetWidth(empty, 20);
  YGNodeCopyStyle(target, empty);
  expectAll(target);

  YGNodeFree(source);
  YGNodeFree(plain);
  YGNodeFree(target);
  YGNodeFree(empty);
}

TEST_F(YGNodeRareDataTest, copied_shared_children_call_on_the_copy) {
  const auto live = liveAllocations();
  YGConfigRef config = YGConfigNew();
  // The default errata set turns the automatic minimum size off, and with it
  // every min-content measurement.
  YGConfigSetErrata(config, YGErrataNone);
  {
    YGNodeRef row = narrowBaselineRow(config);
    layout(row);
    const std::vector<YGNodeConstRef> originals{
        YGNodeGetChild(row, 0), YGNodeGetChild(row, 1)};
    ASSERT_TRUE(contains(gBaselines, originals[0]));
    ASSERT_TRUE(contains(gMinContents, originals[0]));

    YGNodeRef clone = YGNodeClone(row);
    YGNodeStyleSetWidth(clone, 41);
    gBaselines.clear();
    gMinContents.clear();
    gDirtied.clear();
    layout(clone);

    for (size_t i = 0; i < 2; ++i) {
      YGNodeRef copy = YGNodeGetChild(clone, i);
      ASSERT_NE(copy, originals[i]);
      EXPECT_TRUE(contains(gBaselines, copy));
      EXPECT_FALSE(contains(gBaselines, originals[i]));
      EXPECT_FALSE(contains(gMinContents, originals[i]));
      EXPECT_EQ(YGNodeGetDirtiedFunc(copy), &dirtied);
      EXPECT_TRUE(YGNodeHasMinContentMeasureFunc(copy));
    }

    gDirtied.clear();
    YGNodeMarkDirty(YGNodeGetChild(clone, 0));
    ASSERT_EQ(gDirtied.size(), 1u);
    EXPECT_EQ(gDirtied[0], YGNodeGetChild(clone, 0));

    YGNodeFreeRecursive(clone);
    YGNodeFreeRecursive(row);
  }
  YGConfigFree(config);
  releaseCallLogs();
  EXPECT_EQ(liveAllocations(), live);
}

TEST_F(YGNodeRareDataTest, removing_a_child_keeps_its_dirtied_callback_silent) {
  YGNodeRef parent = YGNodeNew();
  std::vector<YGNodeRef> children;
  for (size_t i = 0; i < 2; ++i) {
    YGNodeRef child = YGNodeNew();
    YGNodeSetDirtiedFunc(child, dirtied);
    YGNodeInsertChild(parent, child, i);
    children.push_back(child);
  }
  layout(parent);
  gDirtied.clear();

  YGNodeRemoveChild(parent, children[0]);
  YGNodeRemoveAllChildren(parent);
  EXPECT_TRUE(gDirtied.empty());
  for (YGNodeRef child : children) {
    EXPECT_EQ(YGNodeGetDirtiedFunc(child), &dirtied);
    EXPECT_TRUE(YGNodeIsDirty(child));
    YGNodeFree(child);
  }
  YGNodeFree(parent);
}
