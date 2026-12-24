/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <functional>

// FlexItemPercentMinMaxAgainstContainerOwner, which the default config sets,
// resolves the percentage minimum and maximum of an item against the owner of
// its flex container. A container asked for the same size again, under an owner
// of another size, has to lay such items out again.

namespace {

struct Tree {
  YGNodeRef root;
  // The node whose size is the size of the container's owner
  YGNodeRef owner;
  YGNodeRef container;
  YGNodeRef item;
};

YGNodeRef append(YGNodeRef owner, YGNodeRef child) {
  YGNodeInsertChild(owner, child, YGNodeGetChildCount(owner));
  return child;
}

// A column as wide and as high as `size`, with a container of 7 by 7 and one
// item in it
Tree columnOwner(
    YGConfigRef config,
    float size,
    YGFlexDirection containerDirection) {
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, size);
  YGNodeStyleSetHeight(root, size);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef container = append(root, YGNodeNewWithConfig(config));
  YGNodeStyleSetFlexDirection(container, containerDirection);
  YGNodeStyleSetWidth(container, 7.0f);
  YGNodeStyleSetHeight(container, 7.0f);
  YGNodeStyleSetAlignItems(container, YGAlignFlexStart);
  YGNodeRef item = append(container, YGNodeNewWithConfig(config));
  return {root, root, container, item};
}

void layout(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

using Build = std::function<Tree(float ownerSize)>;
using Size = float (*)(YGNodeConstRef);

// Lays out a tree with the owner at `before`, moves the owner to `after`, and
// expects the item to be as in a tree built at `after`
void expectFreshItem(
    const Build& build,
    float before,
    float after,
    Size size,
    float expectedBefore,
    float expectedAfter,
    void (*resize)(YGNodeRef, float)) {
  const Tree live = build(before);
  layout(live.root);
  EXPECT_FLOAT_EQ(expectedBefore, size(live.item));
  resize(live.owner, after);
  layout(live.root);

  const Tree fresh = build(after);
  layout(fresh.root);
  EXPECT_FLOAT_EQ(expectedAfter, size(fresh.item));
  EXPECT_FLOAT_EQ(size(fresh.item), size(live.item));

  YGNodeFreeRecursive(live.root);
  YGNodeFreeRecursive(fresh.root);
}

void resizeBoth(YGNodeRef node, float size) {
  YGNodeStyleSetWidth(node, size);
  YGNodeStyleSetHeight(node, size);
}

class YGPercentBoundsOwnerSizeTest : public ::testing::Test {
 protected:
  void TearDown() override {
    YGConfigFree(config);
  }

  YGConfigRef config = YGConfigNew();
};

} // namespace

TEST_F(YGPercentBoundsOwnerSizeTest, row_minimum_width) {
  expectFreshItem(
      [&](float size) {
        const Tree tree = columnOwner(config, size, YGFlexDirectionRow);
        YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      resizeBoth);
}

// The limit of any item of the line counts, not only that of the first
TEST_F(YGPercentBoundsOwnerSizeTest, row_minimum_width_of_the_second_item) {
  expectFreshItem(
      [&](float size) {
        Tree tree = columnOwner(config, size, YGFlexDirectionRow);
        tree.item = append(tree.container, YGNodeNewWithConfig(config));
        YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      resizeBoth);
}

// The item's own layout takes its maximum from the container, so the bound
// that the container used shows in what is left for a sibling to grow into
TEST_F(YGPercentBoundsOwnerSizeTest, row_maximum_width) {
  expectFreshItem(
      [&](float size) {
        Tree tree = columnOwner(config, size, YGFlexDirectionRow);
        YGNodeStyleSetWidth(tree.container, 300.0f);
        YGNodeStyleSetWidth(tree.item, 400.0f);
        YGNodeStyleSetMaxWidthPercent(tree.item, 50.0f);
        tree.item = append(tree.container, YGNodeNewWithConfig(config));
        YGNodeStyleSetFlexGrow(tree.item, 1.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      200.0f,
      250.0f,
      resizeBoth);
}

TEST_F(YGPercentBoundsOwnerSizeTest, column_minimum_height) {
  expectFreshItem(
      [&](float size) {
        const Tree tree = columnOwner(config, size, YGFlexDirectionColumn);
        YGNodeStyleSetMinHeightPercent(tree.item, 30.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetHeight,
      60.0f,
      30.0f,
      resizeBoth);
}

TEST_F(YGPercentBoundsOwnerSizeTest, column_maximum_height) {
  expectFreshItem(
      [&](float size) {
        Tree tree = columnOwner(config, size, YGFlexDirectionColumn);
        YGNodeStyleSetHeight(tree.container, 300.0f);
        YGNodeStyleSetHeight(tree.item, 400.0f);
        YGNodeStyleSetMaxHeightPercent(tree.item, 50.0f);
        tree.item = append(tree.container, YGNodeNewWithConfig(config));
        YGNodeStyleSetFlexGrow(tree.item, 1.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetHeight,
      200.0f,
      250.0f,
      resizeBoth);
}

// With box-sizing content-box, the bound adds the item's percentage padding,
// which this erratum also takes from the owner's width
TEST_F(YGPercentBoundsOwnerSizeTest, column_content_box_maximum_with_padding) {
  expectFreshItem(
      [&](float size) {
        Tree tree = columnOwner(config, size, YGFlexDirectionColumn);
        YGNodeStyleSetHeight(tree.container, 300.0f);
        YGNodeStyleSetHeight(tree.item, 400.0f);
        YGNodeStyleSetMaxHeight(tree.item, 5.0f);
        YGNodeStyleSetPaddingPercent(tree.item, YGEdgeTop, 10.0f);
        // Last, so that the box sizing alone has to update what the item reads
        YGNodeStyleSetBoxSizing(tree.item, YGBoxSizingContentBox);
        tree.item = append(tree.container, YGNodeNewWithConfig(config));
        YGNodeStyleSetFlexGrow(tree.item, 1.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetHeight,
      275.0f,
      285.0f,
      [](YGNodeRef node, float size) { YGNodeStyleSetWidth(node, size); });
}

// Without the erratum that keeps the automatic minimum undefined, that minimum
// reads the percentage width of the item against the same owner
TEST_F(YGPercentBoundsOwnerSizeTest, row_automatic_minimum_of_percent_width) {
  YGConfigSetErrata(config, YGErrataFlexItemPercentMinMaxAgainstContainerOwner);
  expectFreshItem(
      [&](float size) {
        const Tree tree = columnOwner(config, size, YGFlexDirectionRow);
        YGNodeStyleSetWidthPercent(tree.item, 30.0f);
        YGNodeStyleSetFlexGrow(tree.item, 1.0f);
        YGNodeStyleSetWidth(
            append(tree.item, YGNodeNewWithConfig(config)), 400.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      resizeBoth);
}

TEST_F(YGPercentBoundsOwnerSizeTest, item_of_a_display_contents_node) {
  expectFreshItem(
      [&](float size) {
        Tree tree = columnOwner(config, size, YGFlexDirectionRow);
        YGNodeStyleSetDisplay(tree.item, YGDisplayContents);
        tree.item = append(tree.item, YGNodeNewWithConfig(config));
        YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
        return tree;
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      resizeBoth);
}

TEST_F(YGPercentBoundsOwnerSizeTest, container_levels_below_the_resized_node) {
  expectFreshItem(
      [&](float size) {
        YGNodeRef root = YGNodeNewWithConfig(config);
        YGNodeStyleSetWidth(root, size);
        YGNodeRef outer = append(root, YGNodeNewWithConfig(config));
        YGNodeRef inner = append(outer, YGNodeNewWithConfig(config));
        YGNodeRef container = append(inner, YGNodeNewWithConfig(config));
        YGNodeStyleSetFlexDirection(container, YGFlexDirectionRow);
        YGNodeStyleSetWidth(container, 7.0f);
        YGNodeStyleSetHeight(container, 7.0f);
        YGNodeRef item = append(container, YGNodeNewWithConfig(config));
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        return Tree{root, root, container, item};
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      [](YGNodeRef node, float size) { YGNodeStyleSetWidth(node, size); });
}

// A scrolling row measures the container at its max-content width both times
TEST_F(YGPercentBoundsOwnerSizeTest, cached_measurement_of_the_container) {
  expectFreshItem(
      [&](float size) {
        YGNodeRef root = YGNodeNewWithConfig(config);
        YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
        YGNodeStyleSetOverflow(root, YGOverflowScroll);
        YGNodeStyleSetWidth(root, size);
        YGNodeStyleSetHeight(root, 7.0f);
        YGNodeRef container = append(root, YGNodeNewWithConfig(config));
        YGNodeStyleSetFlexDirection(container, YGFlexDirectionRow);
        YGNodeRef item = append(container, YGNodeNewWithConfig(config));
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        return Tree{root, root, container, container};
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      [](YGNodeRef node, float size) { YGNodeStyleSetWidth(node, size); });
}

TEST_F(YGPercentBoundsOwnerSizeTest, grid_column_owner) {
  expectFreshItem(
      [&](float size) {
        YGNodeRef root = YGNodeNewWithConfig(config);
        YGNodeStyleSetDisplay(root, YGDisplayGrid);
        YGNodeStyleSetWidth(root, 400.0f);
        YGNodeStyleSetGridTemplateColumnsCount(root, 1);
        YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, size);
        YGNodeRef container = append(root, YGNodeNewWithConfig(config));
        YGNodeStyleSetFlexDirection(container, YGFlexDirectionRow);
        YGNodeStyleSetWidth(container, 7.0f);
        YGNodeStyleSetHeight(container, 7.0f);
        YGNodeRef item = append(container, YGNodeNewWithConfig(config));
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        return Tree{root, root, container, item};
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      60.0f,
      30.0f,
      [](YGNodeRef node, float size) {
        YGNodeStyleSetGridTemplateColumn(node, 0, YGGridTrackTypePoints, size);
      });
}

TEST_F(YGPercentBoundsOwnerSizeTest, grid_row_owner) {
  expectFreshItem(
      [&](float size) {
        YGNodeRef root = YGNodeNewWithConfig(config);
        YGNodeStyleSetDisplay(root, YGDisplayGrid);
        YGNodeStyleSetWidth(root, 400.0f);
        YGNodeStyleSetGridTemplateRowsCount(root, 1);
        YGNodeStyleSetGridTemplateRow(root, 0, YGGridTrackTypePoints, size);
        YGNodeRef container = append(root, YGNodeNewWithConfig(config));
        YGNodeStyleSetWidth(container, 7.0f);
        YGNodeStyleSetHeight(container, 7.0f);
        YGNodeRef item = append(container, YGNodeNewWithConfig(config));
        YGNodeStyleSetMinHeightPercent(item, 30.0f);
        return Tree{root, root, container, item};
      },
      200.0f,
      100.0f,
      YGNodeLayoutGetHeight,
      60.0f,
      30.0f,
      [](YGNodeRef node, float size) {
        YGNodeStyleSetGridTemplateRow(node, 0, YGGridTrackTypePoints, size);
      });
}

// The owner of a root is the size given to YGNodeCalculateLayout
TEST_F(YGPercentBoundsOwnerSizeTest, container_that_is_the_root) {
  for (const YGFlexDirection direction :
       {YGFlexDirectionRow, YGFlexDirectionColumn}) {
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, direction);
    YGNodeStyleSetWidth(root, 7.0f);
    YGNodeStyleSetHeight(root, 7.0f);
    YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
    YGNodeRef item = append(root, YGNodeNewWithConfig(config));
    YGNodeStyleSetMinWidthPercent(item, 30.0f);
    YGNodeStyleSetMinHeightPercent(item, 30.0f);
    const Size mainSize = direction == YGFlexDirectionRow
        ? YGNodeLayoutGetWidth
        : YGNodeLayoutGetHeight;

    YGNodeCalculateLayout(root, 200.0f, 200.0f, YGDirectionLTR);
    EXPECT_FLOAT_EQ(60.0f, mainSize(item));
    YGNodeCalculateLayout(root, 100.0f, 100.0f, YGDirectionLTR);
    EXPECT_FLOAT_EQ(30.0f, mainSize(item));
    YGNodeFreeRecursive(root);
  }
}

TEST_F(YGPercentBoundsOwnerSizeTest, clone_of_the_tree) {
  const Tree original = columnOwner(config, 200.0f, YGFlexDirectionRow);
  YGNodeStyleSetMinWidthPercent(original.item, 30.0f);
  layout(original.root);

  YGNodeRef clone = YGNodeClone(original.root);
  resizeBoth(clone, 100.0f);
  layout(clone);

  EXPECT_FLOAT_EQ(
      30.0f, YGNodeLayoutGetWidth(YGNodeGetChild(YGNodeGetChild(clone, 0), 0)));
  EXPECT_FLOAT_EQ(60.0f, YGNodeLayoutGetWidth(original.item));
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original.root);
}

namespace {

// Whether a layout after the owner changed to `ownerWidth` by `ownerHeight`
// reused the container, so that it never reached the item
bool isContainerReused(const Tree& tree, float ownerWidth, float ownerHeight) {
  layout(tree.root);
  YGNodeSetHasNewLayout(tree.item, false);
  YGNodeStyleSetWidth(tree.owner, ownerWidth);
  YGNodeStyleSetHeight(tree.owner, ownerHeight);
  layout(tree.root);
  return !YGNodeGetHasNewLayout(tree.item);
}

} // namespace

TEST_F(YGPercentBoundsOwnerSizeTest, reused_when_no_bound_reads_the_owner) {
  const std::function<void(YGNodeRef)> styles[] = {
      [](YGNodeRef item) { YGNodeStyleSetMinWidth(item, 30.0f); },
      // A cross axis bound resolves against the container
      [](YGNodeRef item) { YGNodeStyleSetMinHeightPercent(item, 30.0f); },
      [](YGNodeRef item) { YGNodeStyleSetWidthPercent(item, 30.0f); },
      [](YGNodeRef item) {
        YGNodeStyleSetBoxSizing(item, YGBoxSizingContentBox);
        YGNodeStyleSetPaddingPercent(item, YGEdgeAll, 10.0f);
      },
      [](YGNodeRef item) {
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
      },
      [](YGNodeRef item) {
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        YGNodeStyleSetDisplay(item, YGDisplayNone);
      },
      // The padding of a border box is not part of its bound
      [](YGNodeRef item) {
        YGNodeStyleSetMinWidth(item, 30.0f);
        YGNodeStyleSetPaddingPercent(item, YGEdgeAll, 10.0f);
      },
  };
  for (const auto& style : styles) {
    const Tree tree = columnOwner(config, 200.0f, YGFlexDirectionRow);
    style(tree.item);
    EXPECT_TRUE(isContainerReused(tree, 100.0f, 100.0f));
    YGNodeFreeRecursive(tree.root);
  }
}

// Only the owner size that a bound reads counts: the width for a row, the
// height for a column
// A grid item resolves its bounds against its grid area
TEST_F(YGPercentBoundsOwnerSizeTest, grid_container_is_reused) {
  const Tree tree = columnOwner(config, 200.0f, YGFlexDirectionRow);
  YGNodeStyleSetDisplay(tree.container, YGDisplayGrid);
  YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
  EXPECT_TRUE(isContainerReused(tree, 100.0f, 100.0f));
  YGNodeFreeRecursive(tree.root);
}

TEST_F(YGPercentBoundsOwnerSizeTest, reused_when_the_other_owner_size_changes) {
  const Tree row = columnOwner(config, 200.0f, YGFlexDirectionRow);
  YGNodeStyleSetMinWidthPercent(row.item, 30.0f);
  EXPECT_TRUE(isContainerReused(row, 200.0f, 100.0f));
  YGNodeFreeRecursive(row.root);

  const Tree column = columnOwner(config, 200.0f, YGFlexDirectionColumn);
  YGNodeStyleSetMinHeightPercent(column.item, 30.0f);
  EXPECT_TRUE(isContainerReused(column, 100.0f, 200.0f));
  YGNodeFreeRecursive(column.root);
}

TEST_F(YGPercentBoundsOwnerSizeTest, reused_without_the_erratum) {
  YGConfigSetErrata(config, YGErrataNone);
  const Tree tree = columnOwner(config, 200.0f, YGFlexDirectionRow);
  YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
  EXPECT_TRUE(isContainerReused(tree, 100.0f, 100.0f));
  EXPECT_FLOAT_EQ(2.0f, YGNodeLayoutGetWidth(tree.item));
  YGNodeFreeRecursive(tree.root);
}

TEST_F(YGPercentBoundsOwnerSizeTest, reused_under_CacheReusesNearbySizes) {
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          YGConfigGetErrata(config) | YGErrataCacheReusesNearbySizes));
  const Tree tree = columnOwner(config, 200.0f, YGFlexDirectionRow);
  YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
  EXPECT_TRUE(isContainerReused(tree, 100.0f, 100.0f));
  YGNodeFreeRecursive(tree.root);
}

// The entry records what its items read when it is stored, so whatever changes
// the items has to drop it
TEST_F(YGPercentBoundsOwnerSizeTest, an_item_that_starts_to_read_the_owner) {
  const std::function<YGNodeRef(const Tree&)> changes[] = {
      [](const Tree& tree) {
        YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
        return tree.item;
      },
      [this](const Tree& tree) {
        YGNodeRef item = YGNodeNewWithConfig(config);
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        YGNodeInsertChild(tree.container, item, 0);
        return item;
      },
      [this](const Tree& tree) {
        YGNodeRef item = YGNodeNewWithConfig(config);
        YGNodeStyleSetMinWidthPercent(item, 30.0f);
        YGNodeSwapChild(tree.container, item, 0);
        YGNodeFree(tree.item);
        return item;
      },
  };
  for (const auto& change : changes) {
    const Tree tree = columnOwner(config, 200.0f, YGFlexDirectionRow);
    layout(tree.root);
    const YGNodeRef item = change(tree);
    layout(tree.root);
    EXPECT_FLOAT_EQ(60.0f, YGNodeLayoutGetWidth(item));
    resizeBoth(tree.owner, 100.0f);
    layout(tree.root);
    EXPECT_FLOAT_EQ(30.0f, YGNodeLayoutGetWidth(item));
    YGNodeFreeRecursive(tree.root);
  }
}

// A wrapping row sized from its content reads every item, and its flex line
// only up to the first one that does not fit. A negative margin lets an item
// after that one change the width, and a measurement at an exact height lays
// out no other line.
TEST_F(YGPercentBoundsOwnerSizeTest, item_past_the_line_of_a_wrapping_row) {
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, true);
  expectFreshItem(
      [&](float size) {
        Tree tree = columnOwner(config, size, YGFlexDirectionRow);
        YGNodeStyleSetFlexDirection(tree.owner, YGFlexDirectionRow);
        YGNodeStyleSetFlexWrap(tree.container, YGWrapWrap);
        YGNodeStyleSetWidthAuto(tree.container);
        YGNodeStyleSetHeight(tree.container, 100.0f);
        YGNodeStyleSetMaxWidth(tree.container, 100.0f);
        YGNodeStyleSetFlexBasis(tree.item, 10.0f);
        YGNodeStyleSetFlexGrow(tree.item, 1.0f);
        YGNodeRef second = append(tree.container, YGNodeNewWithConfig(config));
        YGNodeRef third = append(tree.container, YGNodeNewWithConfig(config));
        for (const YGNodeRef item : {tree.item, second, third}) {
          YGNodeRef content = append(item, YGNodeNewWithConfig(config));
          YGNodeStyleSetWidth(content, 60.0f);
          YGNodeStyleSetHeight(content, 10.0f);
        }
        for (const YGNodeRef item : {second, third}) {
          YGNodeStyleSetFlexBasis(item, 60.0f);
          YGNodeStyleSetFlexShrink(item, 1.0f);
        }
        YGNodeStyleSetMaxWidthPercent(third, 10.0f);
        YGNodeStyleSetMargin(third, YGEdgeLeft, -50.0f);
        tree.item = tree.container;
        return tree;
      },
      400.0f,
      100.0f,
      YGNodeLayoutGetWidth,
      100.0f,
      80.0f,
      resizeBoth);
}

// An entry keeps what the last visit read, not what an earlier one did
TEST_F(YGPercentBoundsOwnerSizeTest, reused_once_no_item_reads_the_owner) {
  const Tree tree = columnOwner(config, 200.0f, YGFlexDirectionRow);
  YGNodeStyleSetMinWidthPercent(tree.item, 30.0f);
  layout(tree.root);
  YGNodeStyleSetMinWidth(tree.item, 30.0f);
  EXPECT_TRUE(isContainerReused(tree, 100.0f, 100.0f));
  YGNodeFreeRecursive(tree.root);
}
