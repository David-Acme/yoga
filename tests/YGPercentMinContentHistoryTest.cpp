/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <vector>

// A percentage padding or margin below a box whose min-content width is being
// found resolves against that width, so it counts as zero there (css-sizing-3
// §5.2.1). Resolving it against the box's owner width made a cached measurement
// depend on a width its cache entry did not record. Each test lays a tree out
// twice and compares it with a fresh layout at the second size.

namespace {

struct Tree {
  YGConfigRef config;
  std::vector<YGNodeRef> nodes;

  Tree(size_t count, bool webFlexBasis) : config(YGConfigNew()) {
    YGConfigSetUseWebDefaults(config, true);
    YGConfigSetErrata(config, YGErrataNone);
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureWebFlexBasis, webFlexBasis);
    for (size_t i = 0; i < count; i++) {
      nodes.push_back(YGNodeNewWithConfig(config));
    }
  }

  ~Tree() {
    YGNodeFreeRecursive(nodes[0]);
    YGConfigFree(config);
  }

  void append(size_t parent, size_t child) {
    YGNodeInsertChild(
        nodes[parent], nodes[child], YGNodeGetChildCount(nodes[parent]));
  }

  void layout(float width, float height) {
    YGNodeCalculateLayout(nodes[0], width, height, YGDirectionLTR);
  }
};

void expectSameLayout(const Tree& live, const Tree& fresh) {
  for (size_t i = 0; i < live.nodes.size(); i++) {
    SCOPED_TRACE(i);
    EXPECT_EQ(
        YGNodeLayoutGetLeft(fresh.nodes[i]),
        YGNodeLayoutGetLeft(live.nodes[i]));
    EXPECT_EQ(
        YGNodeLayoutGetTop(fresh.nodes[i]), YGNodeLayoutGetTop(live.nodes[i]));
    EXPECT_EQ(
        YGNodeLayoutGetWidth(fresh.nodes[i]),
        YGNodeLayoutGetWidth(live.nodes[i]));
    EXPECT_EQ(
        YGNodeLayoutGetHeight(fresh.nodes[i]),
        YGNodeLayoutGetHeight(live.nodes[i]));
  }
}

// The min-content width of a fit-content row wider than its space
void buildFitContentRow(Tree& tree) {
  tree.append(0, 1);
  tree.append(1, 2);
  YGNodeStyleSetMaxHeight(tree.nodes[0], 200);
  YGNodeStyleSetMargin(tree.nodes[0], YGEdgeAll, 30);
  YGNodeStyleSetMaxWidth(tree.nodes[0], 40);
  YGNodeStyleSetFlexBasis(tree.nodes[1], 40);
  YGNodeStyleSetPaddingPercent(tree.nodes[2], YGEdgeAll, 10);
}

// The min-content floor of a fit-content wrapping row
void buildWrappingRow(Tree& tree) {
  tree.append(0, 1);
  tree.append(1, 2);
  YGNodeStyleSetFlexWrap(tree.nodes[0], YGWrapWrap);
  YGNodeStyleSetMaxWidth(tree.nodes[0], 50);
  YGNodeStyleSetFlexBasis(tree.nodes[1], 100);
  YGNodeStyleSetMarginPercent(tree.nodes[2], YGEdgeAll, 10);
}

// The min-content contributions of a row's items with a length flex basis
void buildRowContributions(Tree& tree) {
  tree.append(0, 1);
  tree.append(1, 2);
  tree.append(2, 3);
  YGNodeStyleSetMargin(tree.nodes[0], YGEdgeAll, 50);
  YGNodeStyleSetMaxWidth(tree.nodes[0], 10);
  YGNodeStyleSetFlexBasis(tree.nodes[1], 20);
  YGNodeStyleSetMaxWidth(tree.nodes[2], 50);
  YGNodeStyleSetPaddingPercent(tree.nodes[3], YGEdgeAll, 10);
}

// An item's automatic minimum is its own percentage padding, of a width that
// is nothing but float residue in one layout and zero in the next
void buildResidueChain(Tree& tree) {
  tree.append(0, 1);
  tree.append(1, 2);
  tree.append(2, 3);
  tree.append(3, 4);
  YGNodeStyleSetMaxWidth(tree.nodes[0], 20);
  YGNodeStyleSetPaddingPercent(tree.nodes[1], YGEdgeAll, 10);
  YGNodeStyleSetFlexGrow(tree.nodes[1], 1);
  YGNodeStyleSetPaddingPercent(tree.nodes[2], YGEdgeAll, 50);
  YGNodeStyleSetMaxWidth(tree.nodes[2], 50);
  YGNodeStyleSetFlexGrow(tree.nodes[2], 1);
  YGNodeStyleSetPaddingPercent(tree.nodes[3], YGEdgeAll, 50);
  YGNodeStyleSetFlexBasis(tree.nodes[3], 40);
}

// A column item's automatic minimum is its min-content height, where a
// percentage margin, or a box's percentage padding, is of the item's width
void buildColumnItem(Tree& tree, bool margin) {
  tree.append(0, 1);
  tree.append(1, 2);
  tree.append(2, 3);
  YGNodeStyleSetFlexDirection(tree.nodes[0], YGFlexDirectionColumn);
  YGNodeStyleSetFlexDirection(tree.nodes[1], YGFlexDirectionColumn);
  YGNodeStyleSetFlexDirection(tree.nodes[2], YGFlexDirectionColumn);
  YGNodeStyleSetFlexBasis(tree.nodes[1], 100);
  YGNodeStyleSetHeight(tree.nodes[3], 10);
  if (margin) {
    YGNodeStyleSetMarginPercent(tree.nodes[2], YGEdgeAll, 10);
  } else {
    YGNodeStyleSetPaddingPercent(tree.nodes[2], YGEdgeAll, 10);
  }
}

} // namespace

TEST(YogaTest, percent_padding_in_fit_content_row_relayout_is_as_fresh) {
  Tree live{3, false};
  buildFitContentRow(live);
  live.layout(50, YGUndefined);
  live.layout(YGUndefined, 300);

  Tree fresh{3, false};
  buildFitContentRow(fresh);
  fresh.layout(YGUndefined, 300);

  expectSameLayout(live, fresh);
}

TEST(YogaTest, percent_margin_under_wrapping_row_relayout_is_as_fresh) {
  Tree live{3, true};
  buildWrappingRow(live);
  live.layout(100, 100);
  live.layout(40, 100);

  Tree fresh{3, true};
  buildWrappingRow(fresh);
  fresh.layout(40, 100);

  expectSameLayout(live, fresh);
}

TEST(YogaTest, percent_padding_under_row_contributions_relayout_is_as_fresh) {
  Tree live{4, true};
  buildRowContributions(live);
  live.layout(YGUndefined, 100);
  live.layout(20, 100);

  Tree fresh{4, true};
  buildRowContributions(fresh);
  fresh.layout(20, 100);

  expectSameLayout(live, fresh);
}

TEST(YogaTest, percent_padding_of_a_residue_width_relayout_is_as_fresh) {
  Tree live{5, true};
  buildResidueChain(live);
  live.layout(20, YGUndefined);
  live.layout(20, 300);

  Tree fresh{5, true};
  buildResidueChain(fresh);
  fresh.layout(20, 300);

  expectSameLayout(live, fresh);
}

TEST(
    YogaTest,
    percent_margin_height_under_a_column_item_follows_the_owner_width) {
  Tree live{4, false};
  buildColumnItem(live, true);
  live.layout(100, 5);
  live.layout(200, 5);

  Tree fresh{4, false};
  buildColumnItem(fresh, true);
  fresh.layout(200, 5);

  EXPECT_EQ(50, YGNodeLayoutGetHeight(fresh.nodes[1]));
  expectSameLayout(live, fresh);
}

TEST(
    YogaTest,
    percent_padding_height_under_a_column_item_follows_the_owner_width) {
  Tree live{4, false};
  buildColumnItem(live, false);
  live.layout(100, 5);
  live.layout(200, 5);

  Tree fresh{4, false};
  buildColumnItem(fresh, false);
  fresh.layout(200, 5);

  EXPECT_EQ(50, YGNodeLayoutGetHeight(fresh.nodes[1]));
  expectSameLayout(live, fresh);
}
