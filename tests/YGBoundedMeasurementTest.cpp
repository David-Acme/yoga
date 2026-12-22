/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <vector>

// A measurement whose size a minimum or maximum moved, or that is wider than
// what was offered, was not taken at that size. It must not answer a request
// for it.

namespace {

struct Content {
  std::vector<float> words;
  // Words run down and wrap into columns, so the width follows the height
  bool inColumns = false;
  int measures = 0;
};

// Greedy wrapping of words 2 apart, in lines or columns 10 thick
YGSize measure(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  auto* content = static_cast<Content*>(YGNodeGetContext(node));
  content->measures++;
  const float limit = content->inColumns ? height : width;
  const YGMeasureMode limitMode = content->inColumns ? heightMode : widthMode;

  float line = 0.0f;
  float longest = 0.0f;
  int lines = 0;
  for (const float word : content->words) {
    if (lines == 0 ||
        (limitMode != YGMeasureModeUndefined && line + 2.0f + word > limit)) {
      lines++;
      line = word;
    } else {
      line += 2.0f + word;
    }
    longest = std::max(longest, line);
  }
  const float along = limitMode == YGMeasureModeExactly ? limit : longest;
  const float across = static_cast<float>(lines) * 10.0f;
  YGSize size =
      content->inColumns ? YGSize{across, along} : YGSize{along, across};
  if (widthMode == YGMeasureModeExactly) {
    size.width = width;
  }
  if (heightMode == YGMeasureModeExactly) {
    size.height = height;
  }
  return size;
}

struct Tree {
  YGNodeRef root;
  YGNodeRef leaf;
};

class YGBoundedMeasurementTest : public ::testing::Test {
 protected:
  void TearDown() override {
    for (YGNodeRef root : roots) {
      YGNodeFreeRecursive(root);
    }
    YGConfigFree(config);
  }

  Tree
  tree(YGFlexDirection direction, float width, float height, Content& content) {
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, direction);
    YGNodeStyleSetWidth(root, width);
    YGNodeStyleSetHeight(root, height);
    YGNodeRef leaf = YGNodeNewWithConfig(config);
    YGNodeSetContext(leaf, &content);
    YGNodeSetMeasureFunc(leaf, measure);
    YGNodeInsertChild(root, leaf, 0);
    roots.push_back(root);
    return {root, leaf};
  }

  static void layout(YGNodeRef root) {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  }

  static void expectSameSize(YGNodeRef fresh, YGNodeRef live) {
    EXPECT_FLOAT_EQ(YGNodeLayoutGetWidth(fresh), YGNodeLayoutGetWidth(live));
    EXPECT_FLOAT_EQ(YGNodeLayoutGetHeight(fresh), YGNodeLayoutGetHeight(live));
  }

  YGConfigRef config = YGConfigNew();
  std::vector<YGNodeRef> roots;
  Content text{.words = std::vector<float>(10, 20.0f)};
  Content freshText{.words = std::vector<float>(10, 20.0f)};
};

} // namespace

TEST_F(YGBoundedMeasurementTest, minimum_width_above_the_offered_width) {
  const Tree live = tree(YGFlexDirectionColumn, 50.0f, 200.0f, text);
  YGNodeStyleSetMinWidth(live.leaf, 100.0f);
  layout(live.root);
  YGNodeStyleSetWidth(live.root, 100.0f);
  layout(live.root);

  const Tree fresh = tree(YGFlexDirectionColumn, 100.0f, 200.0f, freshText);
  YGNodeStyleSetMinWidth(fresh.leaf, 100.0f);
  layout(fresh.root);

  EXPECT_FLOAT_EQ(30.0f, YGNodeLayoutGetHeight(fresh.leaf));
  expectSameSize(fresh.leaf, live.leaf);
}

TEST_F(YGBoundedMeasurementTest, word_wider_than_the_offered_width) {
  text.words = freshText.words = {80.0f, 20.0f, 20.0f, 20.0f};
  const Tree live = tree(YGFlexDirectionColumn, 30.0f, 200.0f, text);
  YGNodeStyleSetAlignItems(live.root, YGAlignFlexStart);
  layout(live.root);
  YGNodeStyleSetAlignItems(live.root, YGAlignStretch);
  YGNodeStyleSetWidth(live.root, 80.0f);
  layout(live.root);

  const Tree fresh = tree(YGFlexDirectionColumn, 80.0f, 200.0f, freshText);
  layout(fresh.root);

  EXPECT_FLOAT_EQ(20.0f, YGNodeLayoutGetHeight(fresh.leaf));
  expectSameSize(fresh.leaf, live.leaf);
}

TEST_F(YGBoundedMeasurementTest, minimum_height_above_the_offered_height) {
  text.inColumns = freshText.inColumns = true;
  const Tree live = tree(YGFlexDirectionRow, 300.0f, 50.0f, text);
  YGNodeStyleSetMinHeight(live.leaf, 100.0f);
  layout(live.root);
  YGNodeStyleSetHeight(live.root, 100.0f);
  layout(live.root);

  const Tree fresh = tree(YGFlexDirectionRow, 300.0f, 100.0f, freshText);
  YGNodeStyleSetMinHeight(fresh.leaf, 100.0f);
  layout(fresh.root);

  EXPECT_FLOAT_EQ(30.0f, YGNodeLayoutGetWidth(fresh.leaf));
  expectSameSize(fresh.leaf, live.leaf);
}

TEST_F(YGBoundedMeasurementTest, maximum_height_below_the_content) {
  text.words = freshText.words = {36.0f, 20.0f, 44.0f, 28.0f, 16.0f};
  text.inColumns = freshText.inColumns = true;
  const auto build = [this](float width, Content& content) {
    const Tree built = tree(YGFlexDirectionRow, width, YGUndefined, content);
    YGNodeStyleSetFlexWrap(built.root, YGWrapWrap);
    YGNodeStyleSetMaxHeight(built.leaf, 110.0f);
    return built;
  };
  const Tree live = build(110.0f, text);
  layout(live.root);
  YGNodeStyleSetWidth(live.root, 30.0f);
  layout(live.root);

  const Tree fresh = build(30.0f, freshText);
  layout(fresh.root);

  EXPECT_FLOAT_EQ(104.0f, YGNodeLayoutGetHeight(fresh.root));
  expectSameSize(fresh.root, live.root);
  expectSameSize(fresh.leaf, live.leaf);
}

TEST_F(YGBoundedMeasurementTest, minimum_above_the_maximum) {
  text.words = freshText.words = {16.0f, 48.0f, 20.0f, 24.0f};
  const auto build = [this](float width, Content& content) {
    const Tree built = tree(YGFlexDirectionRow, width, YGUndefined, content);
    YGNodeStyleSetAlignItems(built.root, YGAlignFlexStart);
    YGNodeStyleSetMinWidth(built.leaf, 150.0f);
    YGNodeStyleSetMaxWidth(built.leaf, 30.0f);
    YGNodeStyleSetPadding(built.leaf, YGEdgeAll, 5.0f);
    YGNodeStyleSetFlexShrink(built.leaf, 1.0f);
    return built;
  };
  const Tree live = build(170.0f, text);
  layout(live.root);
  YGNodeStyleSetWidth(live.root, 20.0f);
  layout(live.root);

  const Tree fresh = build(20.0f, freshText);
  layout(fresh.root);

  EXPECT_FLOAT_EQ(150.0f, YGNodeLayoutGetWidth(fresh.leaf));
  expectSameSize(fresh.leaf, live.leaf);
}

// A size that no bound moved is the size the content was measured at
TEST_F(YGBoundedMeasurementTest, measurement_at_the_computed_size_is_reused) {
  const Tree live = tree(YGFlexDirectionColumn, 86.0f, 200.0f, text);
  YGNodeStyleSetAlignItems(live.root, YGAlignFlexStart);
  layout(live.root);
  const int measures = text.measures;
  YGNodeStyleSetAlignItems(live.root, YGAlignStretch);
  layout(live.root);

  EXPECT_EQ(measures, text.measures);
}

TEST_F(YGBoundedMeasurementTest, moved_size_is_reused_for_the_same_request) {
  const Tree live = tree(YGFlexDirectionColumn, 50.0f, 200.0f, text);
  YGNodeStyleSetMinWidth(live.leaf, 100.0f);
  layout(live.root);
  const int measures = text.measures;
  YGNodeStyleSetJustifyContent(live.root, YGJustifyCenter);
  layout(live.root);

  EXPECT_EQ(measures, text.measures);
}

TEST_F(YGBoundedMeasurementTest, moved_size_is_reused_under_the_erratum) {
  YGConfigSetErrata(
      config,
      static_cast<YGErrata>(
          YGConfigGetErrata(config) | YGErrataCacheReusesNearbySizes));
  const Tree live = tree(YGFlexDirectionColumn, 50.0f, 200.0f, text);
  YGNodeStyleSetMinWidth(live.leaf, 100.0f);
  layout(live.root);
  const int measures = text.measures;
  YGNodeStyleSetWidth(live.root, 100.0f);
  layout(live.root);

  EXPECT_EQ(measures, text.measures);
}
