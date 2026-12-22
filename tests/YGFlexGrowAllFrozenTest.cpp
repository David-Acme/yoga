/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// A line that grows, where the first pass freezes every growing item and leaves
// free space: the items take it as css-flexbox-1 §9.7 gives it, not a division
// by a flex factor total of zero.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>
#include <utility>
#include <vector>

namespace {

// Leaves the errata of a new configuration as they are
const YGErrata kDefaultErrata = static_cast<YGErrata>(-1);

YGConfigRef newConfig(YGErrata errata) {
  YGConfigRef config = YGConfigNew();
  if (errata != kDefaultErrata) {
    YGConfigSetErrata(config, errata);
  }
  YGConfigSetPointScaleFactor(config, 0);
  return config;
}

struct Item {
  float grow;
  float minPercent; // YGUndefined for none
  float max; // YGUndefined for none
  float expected;
};

// A line with a minimum of 100 and no size, so that a percentage minimum
// resolves only after the items have their flex bases. Under YGErrataNone these
// lines are finite already and follow the rule for factors that sum below one.
void expectSizes(std::vector<Item> items) {
  for (const YGErrata errata : {kDefaultErrata, YGErrataClassic}) {
    for (const bool column : {false, true}) {
      for (const bool reversed : {false, true}) {
        for (const YGDirection direction : {YGDirectionLTR, YGDirectionRTL}) {
          YGConfigRef config = newConfig(errata);
          YGNodeRef root = YGNodeNewWithConfig(config);
          YGNodeStyleSetFlexDirection(
              root, column ? YGFlexDirectionColumn : YGFlexDirectionRow);
          if (column) {
            YGNodeStyleSetMinHeight(root, 100);
          } else {
            YGNodeStyleSetMinWidth(root, 100);
            YGNodeStyleSetAlignSelf(root, YGAlignFlexStart);
          }

          std::vector<Item> ordered = items;
          if (reversed) {
            std::reverse(ordered.begin(), ordered.end());
          }
          for (const Item& item : ordered) {
            YGNodeRef child = YGNodeNewWithConfig(config);
            YGNodeStyleSetFlexGrow(child, item.grow);
            if (column) {
              YGNodeStyleSetMinHeightPercent(child, item.minPercent);
              YGNodeStyleSetMaxHeight(child, item.max);
            } else {
              YGNodeStyleSetMinWidthPercent(child, item.minPercent);
              YGNodeStyleSetMaxWidth(child, item.max);
            }
            YGNodeInsertChild(root, child, YGNodeGetChildCount(root));
          }

          YGNodeCalculateLayout(root, YGUndefined, YGUndefined, direction);

          for (size_t i = 0; i < ordered.size(); i++) {
            const YGNodeRef child = YGNodeGetChild(root, i);
            const float size = column ? YGNodeLayoutGetHeight(child)
                                      : YGNodeLayoutGetWidth(child);
            EXPECT_NEAR(size, ordered[i].expected, 0.001f)
                << "errata " << errata << " column " << column << " reversed "
                << reversed << " direction " << direction << " item " << i;
            EXPECT_TRUE(std::isfinite(YGNodeLayoutGetLeft(child)));
            EXPECT_TRUE(std::isfinite(YGNodeLayoutGetTop(child)));
          }
          EXPECT_EQ(
              column ? YGNodeLayoutGetHeight(root) : YGNodeLayoutGetWidth(root),
              100);

          YGNodeFreeRecursive(root);
          YGConfigFree(config);
        }
      }
    }
  }
}

YGSize measureWords(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float words = *static_cast<const float*>(YGNodeGetContext(node));
  const float full = words * 7.3f;
  const float taken =
      widthMode == YGMeasureModeUndefined ? full : std::fmin(full, width);
  const float tall = std::ceil(full / std::fmax(taken, 7.3f)) * 9.7f;
  return {
      widthMode == YGMeasureModeExactly ? width : taken,
      heightMode == YGMeasureModeExactly ? height : tall};
}

// Random trees that often freeze every growing item: percentage minimums,
// small maximums and factors whose float total rounds
class RandomTree {
 public:
  explicit RandomTree(uint32_t seed) : random_(seed) {}

  YGNodeRef build(YGConfigRef config, int depth) {
    YGNodeRef node = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(
        node, below(2) != 0 ? YGFlexDirectionRow : YGFlexDirectionColumn);
    if (below(5) == 0) {
      YGNodeStyleSetFlexWrap(node, YGWrapWrap);
    }
    static constexpr float kFactors[] = {
        0, 0.1f, 0.2f, 0.3f, 0.5f, 1, 1.1f, 2, 3.3f, -1, 1e8f, 1e20f};
    YGNodeStyleSetFlexGrow(node, kFactors[below(std::size(kFactors))]);
    YGNodeStyleSetFlexShrink(node, kFactors[below(std::size(kFactors))]);
    if (below(3) == 0) {
      YGNodeStyleSetMinWidthPercent(node, percent());
    }
    if (below(3) == 0) {
      YGNodeStyleSetMinHeightPercent(node, percent());
    }
    if (below(3) == 0) {
      YGNodeStyleSetMaxWidth(node, points());
    }
    if (below(3) == 0) {
      YGNodeStyleSetMaxHeight(node, points());
    }
    if (below(4) == 0) {
      YGNodeStyleSetMinWidth(node, points());
    }
    if (below(4) == 0) {
      YGNodeStyleSetMinHeight(node, points());
    }
    if (below(6) == 0) {
      YGNodeStyleSetFlexBasis(node, points());
    }
    if (below(8) == 0) {
      YGNodeStyleSetMargin(node, YGEdgeAll, points() / 10);
    }
    const uint32_t children = depth == 0 ? 0 : below(5);
    for (uint32_t i = 0; i < children; i++) {
      YGNodeInsertChild(node, build(config, depth - 1), i);
    }
    return node;
  }

  float ownerSize() {
    return below(2) != 0 ? YGUndefined : points();
  }

 private:
  uint32_t below(size_t bound) {
    return static_cast<uint32_t>(random_() % bound);
  }
  float points() {
    return static_cast<float>(below(1200)) / 10;
  }
  float percent() {
    return static_cast<float>(below(101));
  }

  std::mt19937 random_;
};

bool isFiniteLayout(YGNodeConstRef node) {
  if (!std::isfinite(YGNodeLayoutGetLeft(node)) ||
      !std::isfinite(YGNodeLayoutGetTop(node)) ||
      !std::isfinite(YGNodeLayoutGetRight(node)) ||
      !std::isfinite(YGNodeLayoutGetBottom(node)) ||
      !std::isfinite(YGNodeLayoutGetWidth(node)) ||
      !std::isfinite(YGNodeLayoutGetHeight(node))) {
    return false;
  }
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    if (!isFiniteLayout(YGNodeGetChild(const_cast<YGNodeRef>(node), i))) {
      return false;
    }
  }
  return true;
}

} // namespace

TEST(YGFlexGrowAllFrozen, random_trees_have_finite_sizes) {
  for (const YGErrata errata :
       {kDefaultErrata, YGErrataClassic, YGErrataNone}) {
    YGConfigRef config = newConfig(errata);
    uint32_t nonFinite = 0;
    uint32_t firstSeed = 0;
    for (uint32_t seed = 0; seed < 1500; seed++) {
      RandomTree random(seed);
      YGNodeRef root = random.build(config, 3);
      const float width = random.ownerSize();
      const float height = random.ownerSize();
      YGNodeCalculateLayout(root, width, height, YGDirectionLTR);
      if (!isFiniteLayout(root) && nonFinite++ == 0) {
        firstSeed = seed;
      }
      YGNodeFreeRecursive(root);
    }
    EXPECT_EQ(nonFinite, 0u) << "errata " << errata << " seed " << firstSeed;
    YGConfigFree(config);
  }
}

TEST(YGFlexGrowAllFrozen, one_frozen_at_the_minimum_takes_the_free_space) {
  expectSizes({{1, 75, YGUndefined, 99}, {0.5f, YGUndefined, 1, 1}});
}

// The factors sum to 1.6 and subtracting them one by one leaves 6e-8
TEST(YGFlexGrowAllFrozen, factor_total_left_as_a_rounding_residue) {
  expectSizes(
      {{0.2f, 40, YGUndefined, 97},
       {1.1f, YGUndefined, 1, 1},
       {0.3f, YGUndefined, 2, 2}});
}

// The same, with factors that leave -6e-8, which would hold the first item at
// its minimum
TEST(YGFlexGrowAllFrozen, factor_total_left_as_a_negative_residue) {
  expectSizes(
      {{0.1f, 40, YGUndefined, 97},
       {0.9f, YGUndefined, 1, 1},
       {0.3f, YGUndefined, 2, 2}});
}

// A negative grow factor, which CSS does not allow, can cancel the others in a
// line that shrinks and has space left once the percentage maximums resolve
TEST(YGFlexGrowAllFrozen, factors_that_add_up_to_zero) {
  YGConfigRef config = newConfig(kDefaultErrata);
  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  YGNodeStyleSetAlignSelf(root, YGAlignFlexStart);
  YGNodeStyleSetMaxWidth(root, 100);
  size_t i = 0;
  for (const float grow : {0.5f, -1.0f, 0.5f}) {
    YGNodeRef child = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexGrow(child, grow);
    YGNodeStyleSetFlexShrink(child, 1);
    YGNodeStyleSetFlexBasis(child, 80);
    if (i < 2) {
      YGNodeStyleSetMaxWidthPercent(child, 1);
    }
    YGNodeInsertChild(root, child, i++);
  }

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  // The item without a maximum takes the space that the two leave
  EXPECT_EQ(YGNodeLayoutGetWidth(YGNodeGetChild(root, 0)), 1);
  EXPECT_EQ(YGNodeLayoutGetWidth(YGNodeGetChild(root, 1)), 1);
  EXPECT_EQ(YGNodeLayoutGetWidth(YGNodeGetChild(root, 2)), 98);
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}

// An item that starts frozen takes its factor out of the line's total, which
// takes the other factor with it
TEST(YGFlexGrowAllFrozen, factor_lost_when_a_frozen_item_leaves_the_total) {
  // Factors that sum below one take that fraction of the space
  for (const auto& [grow, expected] : {std::pair{1.0f, 90.0f}, {0.5f, 45.0f}}) {
    YGConfigRef config = newConfig(YGErrataNone);
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetWidth(root, 100);
    YGNodeRef frozen = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexGrow(frozen, 1e20f);
    YGNodeStyleSetFlexBasis(frozen, 50);
    YGNodeStyleSetMaxWidth(frozen, 10);
    YGNodeRef other = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexGrow(other, grow);
    YGNodeInsertChild(root, frozen, 0);
    YGNodeInsertChild(root, other, 1);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(YGNodeLayoutGetWidth(frozen), 10);
    EXPECT_EQ(YGNodeLayoutGetWidth(other), expected);
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// The space divided by a factor this near 0 is past the float range
TEST(YGFlexGrowAllFrozen, factor_near_zero_left_to_flex) {
  expectSizes({{1e-45f, 75, YGUndefined, 75}, {1, YGUndefined, 1, 1}});
}

// Both items that the free space goes back to take 49.5, and one of them is
// below its minimum again
TEST(YGFlexGrowAllFrozen, released_item_below_its_minimum_again) {
  expectSizes(
      {{1, 40, YGUndefined, 44},
       {1, 55, YGUndefined, 55},
       {1, YGUndefined, 1, 1}});
}

// Every growing item has a maximum, so dividing by 0 takes each to it. Chrome
// gives 99 and 1: the finite result stays, as no erratum keeps it
TEST(YGFlexGrowAllFrozen, line_with_every_maximum_keeps_its_finite_result) {
  for (const YGErrata errata : {kDefaultErrata, YGErrataClassic}) {
    YGConfigRef config = newConfig(errata);
    YGNodeRef root = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
    YGNodeStyleSetAlignSelf(root, YGAlignFlexStart);
    YGNodeStyleSetMinWidth(root, 100);
    YGNodeRef first = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexGrow(first, 1);
    YGNodeStyleSetMinWidthPercent(first, 75);
    YGNodeStyleSetMaxWidth(first, 200);
    YGNodeRef second = YGNodeNewWithConfig(config);
    YGNodeStyleSetFlexGrow(second, 0.5f);
    YGNodeStyleSetMaxWidth(second, 1);
    YGNodeInsertChild(root, first, 0);
    YGNodeInsertChild(root, second, 1);

    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

    EXPECT_EQ(YGNodeLayoutGetWidth(first), 200);
    EXPECT_EQ(YGNodeLayoutGetWidth(second), 1);
    YGNodeFreeRecursive(root);
    YGConfigFree(config);
  }
}

// Reduced from seed 11939 of the history fuzzer
TEST(YGFlexGrowAllFrozen, row_of_content_below_its_min_width) {
  for (const bool webDefaults : {false, true}) {
    for (const YGErrata errata :
         {kDefaultErrata, YGErrataClassic, YGErrataNone}) {
      YGConfigRef config = newConfig(errata);
      YGConfigSetUseWebDefaults(config, webDefaults);
      YGNodeRef root = YGNodeNewWithConfig(config);
      YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
      YGNodeStyleSetMinWidth(root, 64);
      YGNodeRef box = YGNodeNewWithConfig(config);
      YGNodeStyleSetFlexGrow(box, 1);
      YGNodeStyleSetMinWidthPercent(box, 75);
      float boxWords = 3;
      YGNodeRef boxText = YGNodeNewWithConfig(config);
      YGNodeSetContext(boxText, &boxWords);
      YGNodeSetMeasureFunc(boxText, measureWords);
      float words = 10;
      YGNodeRef text = YGNodeNewWithConfig(config);
      YGNodeSetContext(text, &words);
      YGNodeSetMeasureFunc(text, measureWords);
      YGNodeStyleSetFlexGrow(text, 0.5f);
      YGNodeStyleSetMaxWidth(text, 5.91f);
      YGNodeInsertChild(box, boxText, 0);
      YGNodeInsertChild(root, box, 0);
      YGNodeInsertChild(root, text, 1);

      YGNodeCalculateLayout(root, YGUndefined, 104, YGDirectionLTR);

      EXPECT_EQ(YGNodeLayoutGetWidth(root), 64);
      EXPECT_NEAR(YGNodeLayoutGetWidth(box), 64 - 5.91f, 0.001f)
          << "errata " << errata << " web defaults " << webDefaults;
      EXPECT_NEAR(YGNodeLayoutGetWidth(text), 5.91f, 0.001f);

      YGNodeFreeRecursive(root);
      YGConfigFree(config);
    }
  }
}
