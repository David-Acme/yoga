/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

// These tests lay out a root with an owner size, which gentest cannot pass to
// YGNodeCalculateLayout. With no owner size, `max-content` on a root sizes it
// as `auto` does, which YGMaxContentTest.html covers. Each test gives the
// fixture it corresponds to.

// <div style="flex-direction: row; width: max-content;">
//   <div style="width: 50px; height: 50px;"></div>
//   <div style="width: 100px; height: 50px;"></div>
//   <div style="width: 25px; height: 50px;"></div>
// </div>
TEST(MaxContentRoot, width_max_content_with_definite_owner_size) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidthMaxContent(root);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child1, 100);
  YGNodeStyleSetHeight(root_child1, 50);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeRef root_child2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child2, 25);
  YGNodeStyleSetHeight(root_child2, 50);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeCalculateLayout(root, 500, 500, YGDirectionLTR);

  // The max-content axis takes its content's size, and the auto axis still
  // fills the owner
  ASSERT_FLOAT_EQ(175, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(500, YGNodeLayoutGetHeight(root));

  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetLeft(root_child0));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetLeft(root_child1));
  ASSERT_FLOAT_EQ(150, YGNodeLayoutGetLeft(root_child2));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// <div style="height: max-content;">
//   <div style="width: 50px; height: 50px;"></div>
//   <div style="width: 50px; height: 100px;"></div>
//   <div style="width: 50px; height: 25px;"></div>
// </div>
TEST(MaxContentRoot, height_max_content_with_definite_owner_size) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeightMaxContent(root);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetHeight(root_child0, 50);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child1, 50);
  YGNodeStyleSetHeight(root_child1, 100);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeRef root_child2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child2, 50);
  YGNodeStyleSetHeight(root_child2, 25);
  YGNodeInsertChild(root, root_child2, 2);

  YGNodeCalculateLayout(root, 500, 500, YGDirectionLTR);

  ASSERT_FLOAT_EQ(500, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(175, YGNodeLayoutGetHeight(root));

  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetTop(root_child0));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetTop(root_child1));
  ASSERT_FLOAT_EQ(150, YGNodeLayoutGetTop(root_child2));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// The content wraps within the maximum width, and the height is the wrapped
// content's.
//
// <div style="flex-direction: row; flex-wrap: wrap; width: max-content;
//             height: max-content; max-width: 100px;">
//   <div style="width: 80px; height: 10px;"></div>
//   <div style="width: 80px; height: 10px;"></div>
// </div>
TEST(MaxContentRoot, both_axes_max_content_wrap_within_max_width) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(root, YGWrapWrap);
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetHeightMaxContent(root);
  YGNodeStyleSetMaxWidth(root, 100);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 80);
  YGNodeStyleSetHeight(root_child0, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child1, 80);
  YGNodeStyleSetHeight(root_child1, 10);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeCalculateLayout(root, 500, 500, YGDirectionLTR);

  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(20, YGNodeLayoutGetHeight(root));
  ASSERT_FLOAT_EQ(0, YGNodeLayoutGetLeft(root_child1));
  ASSERT_FLOAT_EQ(10, YGNodeLayoutGetTop(root_child1));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// The item grows to the minimum width, and its aspect ratio gives the height.
//
// <div style="flex-direction: row; width: max-content; height: max-content;
//             min-width: 200px;">
//   <div style="width: 50px; flex-grow: 1; aspect-ratio: 4;"></div>
// </div>
TEST(MaxContentRoot, both_axes_max_content_height_follows_min_width) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetHeightMaxContent(root);
  YGNodeStyleSetMinWidth(root, 200);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetFlexGrow(root_child0, 1);
  YGNodeStyleSetAspectRatio(root_child0, 4);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, 500, 500, YGDirectionLTR);

  ASSERT_FLOAT_EQ(200, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetHeight(root));
  ASSERT_FLOAT_EQ(200, YGNodeLayoutGetWidth(root_child0));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetHeight(root_child0));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// A percentage contributes nothing to the max-content width, then resolves
// against it (css-sizing-3 §5.2.1). The default errata leave the percentages in
// a root sized by its content unresolved, as they do for `width: auto` with no
// owner width.
//
// <div style="width: max-content;">
//   <div style="width: 100px; height: 10px;"></div>
//   <div style="width: 50%; height: 10px;"></div>
// </div>
TEST(MaxContentRoot, width_max_content_resolves_percent_child) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidthMaxContent(root);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 100);
  YGNodeStyleSetHeight(root_child0, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeRef root_child1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidthPercent(root_child1, 50);
  YGNodeStyleSetHeight(root_child1, 10);
  YGNodeInsertChild(root, root_child1, 1);

  YGNodeCalculateLayout(root, 500, 500, YGDirectionLTR);

  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetWidth(root_child0));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetWidth(root_child1));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// The root fills the owner's height, which its aspect ratio transfers to its
// max-content width. The fixture below is the root's style; in a browser its
// auto height does not fill its parent, so the browser layout it matches is
// that of an absolutely positioned box whose insets give it its height
// (max_content_width_with_aspect_ratio_absolute_height_from_insets).
//
// <div style="width: max-content; aspect-ratio: 2;">
//   <div style="width: 100px; height: 10px;"></div>
// </div>
TEST(MaxContentRoot, width_max_content_takes_aspect_ratio_of_owner_height) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetAspectRatio(root, 2);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 100);
  YGNodeStyleSetHeight(root_child0, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, 500, 300, YGDirectionLTR);

  ASSERT_FLOAT_EQ(600, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(300, YGNodeLayoutGetHeight(root));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Margins resolve against the owner's width on both axes, and the aspect ratio
// transfers the max-content width, without them, to the height.
//
// <div style="width: max-content; aspect-ratio: 2; margin: 10%;">
//   <div style="width: 100px; height: 10px;"></div>
// </div>
TEST(MaxContentRoot, width_max_content_with_aspect_ratio_and_margins) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetAspectRatio(root, 2);
  YGNodeStyleSetMarginPercent(root, YGEdgeAll, 10);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 100);
  YGNodeStyleSetHeight(root_child0, 10);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, 500, YGUndefined, YGDirectionLTR);

  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetLeft(root));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetTop(root));
  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetHeight(root));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// <div style="height: max-content; margin: 10%;">
//   <div style="width: 50px; height: 100px;"></div>
// </div>
TEST(MaxContentRoot, height_max_content_with_margins) {
  YGConfigRef config = YGConfigNew();

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeightMaxContent(root);
  YGNodeStyleSetMarginPercent(root, YGEdgeAll, 10);

  YGNodeRef root_child0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root_child0, 50);
  YGNodeStyleSetHeight(root_child0, 100);
  YGNodeInsertChild(root, root_child0, 0);

  YGNodeCalculateLayout(root, 500, 300, YGDirectionLTR);

  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetLeft(root));
  ASSERT_FLOAT_EQ(50, YGNodeLayoutGetTop(root));
  ASSERT_FLOAT_EQ(400, YGNodeLayoutGetWidth(root));
  ASSERT_FLOAT_EQ(100, YGNodeLayoutGetHeight(root));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// A minimum or maximum of `max-content` on its own does not bound the box, so
// it must not change the layout either
TEST(MaxContentBound, a_bound_alone_leaves_the_layout_unchanged) {
  using Setter = void (*)(YGNodeRef);
  const Setter setters[] = {
      nullptr,
      YGNodeStyleSetMinWidthMaxContent,
      YGNodeStyleSetMaxWidthMaxContent,
      YGNodeStyleSetMinHeightMaxContent,
      YGNodeStyleSetMaxHeightMaxContent};

  float unsetWidth = 0;
  for (const Setter setter : setters) {
    YGConfigRef config = YGConfigNew();
    YGConfigSetErrata(config, YGErrataNone);

    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
    YGNodeStyleSetWidth(root, 500);

    YGNodeRef row = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    if (setter != nullptr) {
      setter(row);
    }
    YGNodeInsertChild(root, row, 0);

    for (const float basis : {10.0f, 90.0f}) {
      YGNodeRef item = YGNodeNewWithConfig(config);
      YGNodeStyleSetFlexBasis(item, basis);
      YGNodeInsertChild(row, item, YGNodeGetChildCount(row));
      YGNodeRef content = YGNodeNewWithConfig(config);
      YGNodeStyleSetWidth(content, 50);
      YGNodeStyleSetHeight(content, 30);
      YGNodeInsertChild(item, content, 0);
    }

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
    if (setter == nullptr) {
      unsetWidth = YGNodeLayoutGetWidth(row);
    } else {
      EXPECT_FLOAT_EQ(unsetWidth, YGNodeLayoutGetWidth(row));
    }

    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// Layout gives a box the size it resolved for `max-content` only for its
// owner's pass, so the stored processed dimensions match the style afterwards
TEST(MaxContent, processed_dimensions_match_the_style_after_layout) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 500);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetWidthMaxContent(item);
  YGNodeStyleSetFlexBasisMaxContent(item);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetWidth(content, 50);
  YGNodeStyleSetHeight(content, 30);
  YGNodeInsertChild(item, content, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(item), 50);
  EXPECT_TRUE(
      facebook::yoga::resolveRef(item)
          ->getProcessedDimension(facebook::yoga::Dimension::Width)
          .isMaxContent());

  YGNodeStyleSetWidth(content, 80);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(item), 80);

  YGNodeFreeRecursive(root);
}

// A column holding a box with a `max-content` width, whose flex line resolves
// its cross size, above a sibling
static YGNodeRef columnWithMaxContentItem(float contentWidth, float sibling) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 500);
  YGNodeStyleSetAlignItems(root, YGAlignStretch);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetWidthMaxContent(item);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetWidth(content, contentWidth);
  YGNodeStyleSetHeight(content, 30);
  YGNodeInsertChild(item, content, 0);
  YGNodeRef other = YGNodeNew();
  YGNodeStyleSetHeight(other, sibling);
  YGNodeInsertChild(root, other, 1);
  return root;
}

static bool hasStyledMaxContentWidth(YGNodeRef node) {
  return facebook::yoga::resolveRef(node)
      ->getProcessedDimension(facebook::yoga::Dimension::Width)
      .isMaxContent();
}

TEST(MaxContent, a_dirty_sibling_leaves_a_live_tree_equal_to_a_fresh_one) {
  YGNodeRef live = columnWithMaxContentItem(50, 10);
  YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetHeight(YGNodeGetChild(live, 1), 40);
  YGNodeCalculateLayout(live, YGUndefined, YGUndefined, YGDirectionLTR);

  YGNodeRef fresh = columnWithMaxContentItem(50, 40);
  YGNodeCalculateLayout(fresh, YGUndefined, YGUndefined, YGDirectionLTR);
  for (size_t i = 0; i < 2; i++) {
    EXPECT_EQ(
        YGNodeLayoutGetWidth(YGNodeGetChild(live, i)),
        YGNodeLayoutGetWidth(YGNodeGetChild(fresh, i)));
    EXPECT_EQ(
        YGNodeLayoutGetTop(YGNodeGetChild(live, i)),
        YGNodeLayoutGetTop(YGNodeGetChild(fresh, i)));
  }
  EXPECT_TRUE(hasStyledMaxContentWidth(YGNodeGetChild(live, 0)));

  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

TEST(MaxContent, a_clone_lays_out_its_own_copy_of_a_shared_child) {
  YGNodeRef root = columnWithMaxContentItem(50, 10);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef item = YGNodeGetChild(root, 0);

  YGNodeRef first = YGNodeClone(root);
  YGNodeRef second = YGNodeClone(root);
  YGNodeStyleSetWidth(first, 200);
  YGNodeStyleSetWidth(second, 100);
  YGNodeCalculateLayout(first, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(second, YGUndefined, YGUndefined, YGDirectionRTL);

  EXPECT_NE(YGNodeGetChild(first, 0), item);
  EXPECT_NE(YGNodeGetChild(second, 0), item);
  EXPECT_TRUE(hasStyledMaxContentWidth(item));
  EXPECT_TRUE(hasStyledMaxContentWidth(YGNodeGetChild(first, 0)));
  EXPECT_EQ(YGNodeLayoutGetWidth(item), 50);
  EXPECT_EQ(YGNodeLayoutGetWidth(YGNodeGetChild(second, 0)), 50);
  EXPECT_EQ(YGNodeLayoutGetLeft(YGNodeGetChild(second, 0)), 50);
  // Frees the clones' own copies and leaves what they share with `root`
  YGNodeFreeRecursive(first);
  YGNodeFreeRecursive(second);
  YGNodeFreeRecursive(root);
}

// The flex basis is written last, so no size write comes after it
TEST(MaxContent, a_flex_basis_set_after_the_width_takes_effect) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 500);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetWidth(item, 10);
  YGNodeStyleSetFlexBasisMaxContent(item);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetWidth(content, 50);
  YGNodeStyleSetHeight(content, 30);
  YGNodeInsertChild(item, content, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(item), 50);

  YGNodeFreeRecursive(root);
}

// Clearing a percentage flex basis writes into a child, so it must first own
// that child. A measurement answered from the cache has not cloned it.

static bool hasFlexBasisResult(YGNodeRef node) {
  return facebook::yoga::resolveRef(node)
      ->getLayout()
      .computedFlexBasis.isDefined();
}

// A child with a percentage basis and some content
static YGNodeRef percentBasisItem(YGNodeRef owner, size_t index) {
  YGNodeRef item = YGNodeNew();
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(owner, item, index);
  YGNodeRef content = YGNodeNew();
  YGNodeStyleSetWidth(content, 40);
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(item, content, 0);
  return item;
}

static YGNodeRef columnWithStartAlignedChildren() {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetWidth(root, 500);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef box = YGNodeNew();
  YGNodeStyleSetWidthMaxContent(box);
  YGNodeInsertChild(root, box, 0);
  return root;
}

// Only the errata that keep a stored flex basis clear one
static YGConfigRef keptBasisConfig() {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataClassic);
  return config;
}

TEST(MaxContent, clearing_bases_leaves_a_shared_child_untouched) {
  YGNodeRef root = columnWithStartAlignedChildren();
  YGNodeRef box = YGNodeGetChild(root, 0);
  YGConfigRef config = keptBasisConfig();
  YGNodeSetConfig(box, config);
  YGNodeRef shared = percentBasisItem(box, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_TRUE(hasFlexBasisResult(shared));

  // The clone's root is laid out again while its box is measured from cache
  YGNodeRef clone = YGNodeClone(root);
  YGNodeStyleSetPadding(clone, YGEdgeBottom, 1);
  YGNodeCalculateLayout(clone, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_NE(YGNodeGetChild(YGNodeGetChild(clone, 0), 0), shared);
  EXPECT_TRUE(hasFlexBasisResult(shared));

  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

TEST(MaxContent, clearing_bases_clones_below_display_contents) {
  YGNodeRef root = columnWithStartAlignedChildren();
  YGNodeRef box = YGNodeGetChild(root, 0);
  YGConfigRef config = keptBasisConfig();
  YGNodeSetConfig(box, config);
  YGNodeRef contents = YGNodeNew();
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  YGNodeInsertChild(box, contents, 0);
  YGNodeRef shared = percentBasisItem(contents, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  ASSERT_TRUE(hasFlexBasisResult(shared));

  // Swapping in a copy of the contents node dirties nothing, and the box owns
  // the copy while the copy still shares its child
  YGNodeRef copy = YGNodeClone(contents);
  YGNodeSwapChild(box, copy, 0);
  YGNodeStyleSetPadding(root, YGEdgeBottom, 1);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_NE(YGNodeGetChild(copy, 0), shared);
  EXPECT_TRUE(hasFlexBasisResult(shared));

  // The copy shares nodes with the original, so it is freed first
  YGNodeRemoveChild(box, copy);
  YGNodeFreeRecursive(copy);
  YGNodeFreeRecursive(contents);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Without the basis being resolved on every computation, the one stored while
// the root was measured has to be dropped for the pass at the measured width
TEST(MaxContent, a_measured_root_resolves_percentage_bases_again) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataContentSizedPercentWidthUnresolved);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetWidthMaxContent(root);
  YGNodeStyleSetAspectRatio(root, 4);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(item, 50);
  YGNodeInsertChild(root, item, 0);
  YGNodeRef content = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(content, 100);
  YGNodeStyleSetHeight(content, 10);
  YGNodeInsertChild(item, content, 0);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(100, YGNodeLayoutGetWidth(root));
  EXPECT_FLOAT_EQ(50, YGNodeLayoutGetWidth(item));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}
