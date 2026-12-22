/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/node/Node.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>

using namespace facebook::yoga;

// The sizes a browser would give are in the generated tests of the same name.
// These cover what HTML cannot state: the errata, the owner size of a root,
// grid lanes, and the bounding functions themselves.

static constexpr float kInfinity = std::numeric_limits<float>::infinity();

static YGSize measure200(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  return YGSize{
      .width = widthMode == YGMeasureModeExactly ? width : 200.0f,
      .height = heightMode == YGMeasureModeExactly ? height : 10.0f};
}

// The width of a measured leaf with automatic width, min 150 and max 100
static float leafWidth(YGErrata errata) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, errata);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 300);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef leaf = YGNodeNewWithConfig(config);
  YGNodeStyleSetMinWidth(leaf, 150);
  YGNodeStyleSetMaxWidth(leaf, 100);
  YGNodeSetMeasureFunc(leaf, measure200);
  YGNodeInsertChild(root, leaf, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const float width = YGNodeLayoutGetWidth(leaf);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return width;
}

TEST(YogaTest, min_above_max_minimum_wins_unless_errata) {
  EXPECT_FLOAT_EQ(150, leafWidth(YGErrataNone));
  EXPECT_FLOAT_EQ(100, leafWidth(YGErrataMaxDimensionOverridesMinDimension));
  EXPECT_FLOAT_EQ(100, leafWidth(YGErrataClassic));
  EXPECT_FLOAT_EQ(100, leafWidth(YGErrataAll));
}

TEST(YogaTest, min_above_max_root_under_an_owner_size) {
  for (const bool percent : {false, true}) {
    YGConfigRef config = YGConfigNew();
    YGNodeRef root = YGNodeNewWithConfig(config);
    if (percent) {
      YGNodeStyleSetMinWidthPercent(root, 75);
      YGNodeStyleSetMaxWidthPercent(root, 50);
      YGNodeStyleSetMinHeightPercent(root, 40);
      YGNodeStyleSetMaxHeightPercent(root, 20);
    } else {
      YGNodeStyleSetMinWidth(root, 150);
      YGNodeStyleSetMaxWidth(root, 100);
      YGNodeStyleSetMinHeight(root, 80);
      YGNodeStyleSetMaxHeight(root, 40);
    }
    YGNodeCalculateLayout(root, 200, 200, YGDirectionLTR);
    EXPECT_FLOAT_EQ(150, YGNodeLayoutGetWidth(root)) << percent;
    EXPECT_FLOAT_EQ(80, YGNodeLayoutGetHeight(root)) << percent;
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// A browser does not offer content a height, so only the measure function can
// see that the root offers the minimum
TEST(YogaTest, min_above_max_root_offers_the_minimum_height) {
  YGNodeRef root = YGNodeNew();
  YGNodeStyleSetMinHeight(root, 80);
  YGNodeStyleSetMaxHeight(root, 40);
  float offered = 0;
  YGNodeSetContext(root, &offered);
  YGNodeSetMeasureFunc(
      root,
      [](YGNodeConstRef node,
         float /*width*/,
         YGMeasureMode /*widthMode*/,
         float height,
         YGMeasureMode /*heightMode*/) {
        *static_cast<float*>(YGNodeGetContext(node)) = height;
        return YGSize{.width = 10, .height = 10};
      });
  YGNodeCalculateLayout(root, 200, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(80, offered);
  EXPECT_FLOAT_EQ(80, YGNodeLayoutGetHeight(root));
  YGNodeFree(root);
}

TEST(YogaTest, min_above_max_grid_lanes) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, YGDisplayGridLanes);
  YGNodeStyleSetMinWidth(root, 150);
  YGNodeStyleSetMaxWidth(root, 100);
  YGNodeStyleSetMinHeight(root, 80);
  YGNodeStyleSetMaxHeight(root, 40);
  YGNodeRef item = YGNodeNewWithConfig(config);
  YGNodeStyleSetMinHeight(item, 60);
  YGNodeStyleSetMaxHeight(item, 20);
  YGNodeInsertChild(root, item, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(150, YGNodeLayoutGetWidth(root));
  EXPECT_FLOAT_EQ(80, YGNodeLayoutGetHeight(root));
  EXPECT_FLOAT_EQ(60, YGNodeLayoutGetHeight(item));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// Bounding once gives the final size: bounding the result again keeps it, and
// it is never below the minimum
TEST(YogaTest, min_above_max_bounding_is_idempotent) {
  std::mt19937 random{42};
  const auto limit = [&random]() {
    constexpr std::array special = {
        YGUndefined, 0.0f, -5.0f, kInfinity, -kInfinity};
    const auto pick = random() % 12;
    return pick < special.size() ? special[pick]
                                 : static_cast<float>(random() % 200);
  };

  YGConfigRef config = YGConfigNew();
  for (int i = 0; i < 20000; i++) {
    YGNodeRef ref = YGNodeNewWithConfig(config);
    const float min = limit();
    const float max = limit();
    if (random() % 2 == 0) {
      YGNodeStyleSetMinWidth(ref, min);
      YGNodeStyleSetMaxWidth(ref, max);
    } else {
      YGNodeStyleSetMinWidthPercent(ref, min);
      YGNodeStyleSetMaxWidthPercent(ref, max);
    }
    if (random() % 2 == 0) {
      YGNodeStyleSetBoxSizing(ref, YGBoxSizingContentBox);
      YGNodeStyleSetPadding(ref, YGEdgeAll, static_cast<float>(random() % 40));
    }
    const auto* node = resolveRef(ref);
    const float ownerSize = limit();
    const FloatOptional value{limit()};
    const auto within = [&](FloatOptional size) {
      return boundAxisWithinMinAndMax(
          node, Direction::LTR, FlexDirection::Row, size, ownerSize, ownerSize);
    };
    const auto bounded = within(value);
    ASSERT_EQ(within(bounded), bounded)
        << i << " min " << min << " max " << max << " owner " << ownerSize
        << " value " << value.unwrap();
    const auto floor = node->style().resolvedMinDimension(
        Direction::LTR, Dimension::Width, ownerSize, ownerSize);
    ASSERT_FALSE(floor >= FloatOptional{0} && bounded < floor)
        << i << " min " << min << " max " << max << " owner " << ownerSize
        << " value " << value.unwrap();

    // boundAxis gives the padding and border for an undefined size, which is
    // then a size of its own, so only defined sizes are bounded again here
    if (value.isDefined()) {
      const float size = boundAxis(
          node,
          FlexDirection::Row,
          Direction::LTR,
          value.unwrap(),
          ownerSize,
          ownerSize);
      const float again = boundAxis(
          node, FlexDirection::Row, Direction::LTR, size, ownerSize, ownerSize);
      ASSERT_TRUE(FloatOptional{size} == FloatOptional{again})
          << i << " min " << min << " max " << max << " owner " << ownerSize
          << " value " << value.unwrap() << " once " << size << " twice "
          << again;
    }
    YGNodeFree(ref);
  }
  YGConfigFree(config);
}

static YGSize measureWrapping(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  float used = 200.0f;
  if (widthMode == YGMeasureModeExactly) {
    used = width;
  } else if (widthMode == YGMeasureModeAtMost) {
    used = std::min(width, used);
  }
  const float lines = std::ceil(200.0f / std::max(used, 1.0f));
  return YGSize{
      .width = used,
      .height = heightMode == YGMeasureModeExactly ? height : 10.0f * lines};
}

enum class Limits { PercentAbovePoints, MaxContent };

struct Tree {
  YGNodeRef root;
  YGNodeRef container;
  YGNodeRef child;
  YGNodeRef leaf;
};

static Tree
makeTree(Limits limits, YGFlexDirection direction, YGPositionType position) {
  Tree tree{YGNodeNew(), YGNodeNew(), YGNodeNew(), YGNodeNew()};
  YGNodeStyleSetWidth(tree.root, 600);
  YGNodeStyleSetAlignItems(tree.root, YGAlignFlexStart);
  YGNodeStyleSetFlexDirection(tree.container, direction);
  YGNodeStyleSetPositionType(tree.child, position);
  if (limits == Limits::PercentAbovePoints) {
    YGNodeStyleSetMinWidthPercent(tree.child, 100);
    YGNodeStyleSetMaxWidth(tree.child, 200);
  } else {
    YGNodeStyleSetWidthMaxContent(tree.child);
    YGNodeStyleSetMinWidth(tree.child, 150);
    YGNodeStyleSetMaxWidth(tree.child, 100);
  }
  YGNodeSetMeasureFunc(tree.leaf, measureWrapping);
  YGNodeInsertChild(tree.child, tree.leaf, 0);
  YGNodeInsertChild(tree.container, tree.child, 0);
  YGNodeInsertChild(tree.root, tree.container, 0);
  return tree;
}

static std::array<float, 4> box(YGNodeConstRef node) {
  return {
      YGNodeLayoutGetLeft(node),
      YGNodeLayoutGetTop(node),
      YGNodeLayoutGetWidth(node),
      YGNodeLayoutGetHeight(node)};
}

// The percentage crosses the maximum in both directions as the container
// changes, and every layout of the same tree gives what a new tree gives
TEST(YogaTest, min_above_max_relayout_matches_a_fresh_tree) {
  for (const auto limits : {Limits::PercentAbovePoints, Limits::MaxContent}) {
    for (const auto direction : {YGFlexDirectionColumn, YGFlexDirectionRow}) {
      for (const auto position :
           {YGPositionTypeRelative, YGPositionTypeAbsolute}) {
        const Tree live = makeTree(limits, direction, position);
        for (const float width :
             {300.0f, 100.0f, 500.0f, 200.0f, 201.0f, 80.0f, 300.0f}) {
          const Tree fresh = makeTree(limits, direction, position);
          for (const Tree& tree : {live, fresh}) {
            YGNodeStyleSetWidth(tree.container, width);
            YGNodeCalculateLayout(
                tree.root, YGUndefined, YGUndefined, YGDirectionLTR);
          }
          SCOPED_TRACE(
              testing::Message()
              << "limits " << static_cast<int>(limits) << " direction "
              << direction << " position " << position << " width " << width);
          const float result = YGNodeLayoutGetWidth(live.child);
          if (limits == Limits::MaxContent) {
            EXPECT_FLOAT_EQ(150, result);
          } else {
            EXPECT_GE(result, width);
            EXPECT_LE(result, std::max(width, 200.0f));
          }
          EXPECT_EQ(box(fresh.container), box(live.container));
          EXPECT_EQ(box(fresh.child), box(live.child));
          EXPECT_EQ(box(fresh.leaf), box(live.leaf));
          YGNodeFreeRecursive(fresh.root);
        }
        YGNodeFreeRecursive(live.root);
      }
    }
  }
}

using Setter = void (*)(YGNodeRef);

// The height of wrapping content, 200 wide, in a leaf of a container 80 wide
static float narrowHeight(Setter limits, YGErrata errata = YGErrataNone) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, errata);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(root, 80);
  YGNodeStyleSetAlignItems(root, YGAlignFlexStart);
  YGNodeRef leaf = YGNodeNewWithConfig(config);
  limits(leaf);
  YGNodeSetMeasureFunc(leaf, measureWrapping);
  YGNodeInsertChild(root, leaf, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  const float height = YGNodeLayoutGetHeight(leaf);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return height;
}

// Lengths measure the content in the winning minimum. The errata and a
// percentage in either limit leave it measured in the space on offer, as a
// minimum alone does
TEST(YogaTest, min_above_max_content_is_measured_in_the_minimum_for_lengths) {
  const Setter minimumAlone = [](YGNodeRef node) {
    YGNodeStyleSetMinWidth(node, 150);
  };
  const Setter lengths = [](YGNodeRef node) {
    YGNodeStyleSetMinWidth(node, 150);
    YGNodeStyleSetMaxWidth(node, 100);
  };
  EXPECT_FLOAT_EQ(30, narrowHeight(minimumAlone));
  EXPECT_FLOAT_EQ(20, narrowHeight(lengths));
  EXPECT_FLOAT_EQ(
      30, narrowHeight(lengths, YGErrataMaxDimensionOverridesMinDimension));
  EXPECT_FLOAT_EQ(30, narrowHeight([](YGNodeRef node) {
                    YGNodeStyleSetMinWidth(node, 150);
                    YGNodeStyleSetMaxWidthPercent(node, 50);
                  }));
  EXPECT_FLOAT_EQ(30, narrowHeight([](YGNodeRef node) {
                    YGNodeStyleSetMinWidthPercent(node, 200);
                    YGNodeStyleSetMaxWidth(node, 100);
                  }));
}

TEST(YogaTest, min_above_max_negative_maximum_is_no_conflict) {
  YGNodeRef ref = YGNodeNew();
  YGNodeStyleSetMinWidth(ref, 150);
  YGNodeStyleSetMaxWidth(ref, -5);
  EXPECT_TRUE(minDimensionAboveMax(
                  resolveRef(ref), Direction::LTR, Dimension::Width, 80, 80)
                  .isUndefined());
  YGNodeFree(ref);
}
