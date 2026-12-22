/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <utility>

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

// `flex: 1` is `1 1 0%` in CSS (css-flexbox-1, flex shorthand). Under web
// defaults the engine gave it an `auto` basis (react/yoga#1523).

namespace {

// A root holding two `flex: 1` items whose content is `first` and `second`
// points long on the main axis. Under web defaults the root is a row.
struct FlexOneTree {
  YGConfigRef config = YGConfigNew();
  YGNodeRef root = nullptr;
  YGNodeRef items[2] = {};

  FlexOneTree(
      YGFlexDirection direction,
      bool webFlexBasis,
      YGErrata errata = YGErrataNone) {
    YGConfigSetUseWebDefaults(config, true);
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureWebFlexBasis, webFlexBasis);
    if (errata != YGErrataNone) {
      YGConfigSetErrata(
          config,
          static_cast<YGErrata>(YGConfigGetErrata(config) | errata));
    }
    root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, direction);
    const float contents[] = {100, 20};
    for (size_t i = 0; i < 2; i++) {
      items[i] = YGNodeNewWithConfig(config);
      YGNodeStyleSetFlex(items[i], 1);
      YGNodeInsertChild(root, items[i], i);
      YGNodeRef content = YGNodeNewWithConfig(config);
      const bool column = direction == YGFlexDirectionColumn;
      YGNodeStyleSetWidth(content, column ? 10 : contents[i]);
      YGNodeStyleSetHeight(content, column ? contents[i] : 10);
      YGNodeInsertChild(items[i], content, 0);
    }
  }

  FlexOneTree(const FlexOneTree&) = delete;
  FlexOneTree& operator=(const FlexOneTree&) = delete;

  ~FlexOneTree() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }

  void layout(float width = YGUndefined, float height = YGUndefined) const {
    YGNodeCalculateLayout(root, width, height, YGDirectionLTR);
  }

  float width(size_t i) const {
    return YGNodeLayoutGetWidth(items[i]);
  }

  float height(size_t i) const {
    return YGNodeLayoutGetHeight(items[i]);
  }
};

void setHeightOrAuto(YGNodeRef node, float height) {
  if (height > 0) {
    YGNodeStyleSetHeight(node, height);
  } else {
    YGNodeStyleSetHeightAuto(node);
  }
}

} // namespace

TEST(YGWebDefaultsFlexShorthandTest, row_items_split_a_definite_width) {
  for (const bool webFlexBasis : {false, true}) {
    const FlexOneTree tree(YGFlexDirectionRow, webFlexBasis);
    YGNodeStyleSetWidth(tree.root, 300);
    tree.layout();

    EXPECT_FLOAT_EQ(150, tree.width(0)) << webFlexBasis;
    EXPECT_FLOAT_EQ(150, tree.width(1)) << webFlexBasis;
  }
}

TEST(YGWebDefaultsFlexShorthandTest, column_items_split_a_definite_height) {
  for (const bool webFlexBasis : {false, true}) {
    const FlexOneTree tree(YGFlexDirectionColumn, webFlexBasis);
    YGNodeStyleSetHeight(tree.root, 300);
    tree.layout();

    EXPECT_FLOAT_EQ(150, tree.height(0)) << webFlexBasis;
    EXPECT_FLOAT_EQ(150, tree.height(1)) << webFlexBasis;
  }
}

// The basis is a percentage, so a container that gains or loses its main size
// must lay out as a new tree does.
TEST(YGWebDefaultsFlexShorthandTest, column_that_gains_and_loses_its_height) {
  for (const bool webFlexBasis : {false, true}) {
    const FlexOneTree live(YGFlexDirectionColumn, webFlexBasis);
    for (const float height : {300.0f, 0.0f, 200.0f, 0.0f, 300.0f}) {
      setHeightOrAuto(live.root, height);
      live.layout();
      const FlexOneTree fresh(YGFlexDirectionColumn, webFlexBasis);
      setHeightOrAuto(fresh.root, height);
      fresh.layout();

      for (size_t i = 0; i < 2; i++) {
        EXPECT_FLOAT_EQ(fresh.height(i), live.height(i))
            << webFlexBasis << " at " << height;
      }
      // A column sized by its content takes the items' content heights
      EXPECT_FLOAT_EQ(height > 0 ? height / 2 : 100, live.height(0))
          << webFlexBasis;
      EXPECT_FLOAT_EQ(height > 0 ? height / 2 : 20, live.height(1))
          << webFlexBasis;
    }
  }
}

// A column that takes half of its owner's height: a percentage of a
// percentage, definite only while the root has a height.
TEST(YGWebDefaultsFlexShorthandTest, percentage_of_a_percentage_height) {
  for (const bool webFlexBasis : {false, true}) {
    const auto build = [&](float rootHeight) {
      auto tree = std::make_unique<FlexOneTree>(
          YGFlexDirectionColumn, webFlexBasis);
      YGNodeStyleSetHeightPercent(tree->root, 50);
      YGNodeRef root = YGNodeNewWithConfig(tree->config);
      YGNodeInsertChild(root, tree->root, 0);
      setHeightOrAuto(root, rootHeight);
      return std::pair{std::move(tree), root};
    };
    auto [live, liveRoot] = build(400);
    for (const float height : {400.0f, 0.0f, 600.0f, 0.0f}) {
      setHeightOrAuto(liveRoot, height);
      YGNodeCalculateLayout(liveRoot, 300, YGUndefined, YGDirectionLTR);
      auto [fresh, freshRoot] = build(height);
      YGNodeCalculateLayout(freshRoot, 300, YGUndefined, YGDirectionLTR);

      for (size_t i = 0; i < 2; i++) {
        EXPECT_FLOAT_EQ(fresh->height(i), live->height(i))
            << webFlexBasis << " at " << height;
      }
      EXPECT_FLOAT_EQ(height > 0 ? height / 4 : 100, live->height(0))
          << webFlexBasis;
      YGNodeRemoveAllChildren(freshRoot);
      YGNodeFree(freshRoot);
    }
    YGNodeRemoveAllChildren(liveRoot);
    YGNodeFree(liveRoot);
  }
}

TEST(YGWebDefaultsFlexShorthandTest, right_to_left_row) {
  const FlexOneTree tree(YGFlexDirectionRow, false);
  YGNodeStyleSetWidth(tree.root, 300);
  YGNodeCalculateLayout(tree.root, YGUndefined, YGUndefined, YGDirectionRTL);

  EXPECT_FLOAT_EQ(150, tree.width(0));
  EXPECT_FLOAT_EQ(150, YGNodeLayoutGetLeft(tree.items[0]));
  EXPECT_FLOAT_EQ(0, YGNodeLayoutGetLeft(tree.items[1]));
}

// Items of a wrapping row join a line by their minimum size, then share it
// evenly.
TEST(YGWebDefaultsFlexShorthandTest, wrapping_row) {
  const FlexOneTree tree(YGFlexDirectionRow, false);
  YGNodeStyleSetFlexWrap(tree.root, YGWrapWrap);
  YGNodeStyleSetWidth(tree.root, 300);
  tree.layout();

  EXPECT_FLOAT_EQ(150, tree.width(0));
  EXPECT_FLOAT_EQ(150, tree.width(1));
}
