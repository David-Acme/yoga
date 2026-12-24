/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// A flexed line resolves the limits of its items again only where a limit
// changes the size an item starts to flex from.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "util/InstructionCounter.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

using facebook::yoga::test::countInstructions;

#if defined(__SANITIZE_ADDRESS__)
#define YOGA_LINE_LIMITS_TEST_ASAN 1
#elif defined(__clang__)
#define YOGA_LINE_LIMITS_TEST_ASAN __has_feature(address_sanitizer)
#else
#define YOGA_LINE_LIMITS_TEST_ASAN 0
#endif

namespace {

constexpr size_t kItems = 1000;

// A row of items with a flex basis of 10 that grow into 40 each
struct Line {
  std::unique_ptr<YGConfig, decltype(&YGConfigFree)> config{
      YGConfigNew(),
      &YGConfigFree};
  std::unique_ptr<YGNode, decltype(&YGNodeFreeRecursive)> row{
      YGNodeNewWithConfig(config.get()),
      &YGNodeFreeRecursive};
  std::vector<YGNodeRef> items;

  explicit Line(size_t count) {
    YGNodeStyleSetFlexDirection(row.get(), YGFlexDirectionRow);
    YGNodeStyleSetWidth(row.get(), 40.0f * static_cast<float>(count));
    for (size_t i = 0; i < count; i++) {
      items.push_back(YGNodeNewWithConfig(config.get()));
      YGNodeStyleSetFlexBasis(items.back(), 10);
      YGNodeStyleSetFlexGrow(items.back(), 1);
      YGNodeInsertChild(row.get(), items.back(), i);
    }
  }

  std::optional<uint64_t> layOut() {
    return countInstructions([&] {
      YGNodeCalculateLayout(
          row.get(), YGUndefined, YGUndefined, YGDirectionLTR);
    });
  }
};

} // namespace

// Each resolution of a limit costs the same here and in a line with one item
// held by its minimum, which takes the long way, so what limits add to the two
// lines is about as their counts: 5 resolutions for an item against 12 (0.54),
// and 6 or 7 where one of the three shortcuts is lost (0.59 and more).
TEST(FlexLineLimitsTest, limits_that_change_nothing_are_not_resolved_again) {
#if YOGA_LINE_LIMITS_TEST_ASAN
  GTEST_SKIP() << "ASan adds instructions that hide the difference";
#endif
  const auto cost = [](bool hasLimits, bool clampsOne) {
    Line line{kItems};
    YGConfigSetErrata(line.config.get(), YGErrataNone);
    if (hasLimits) {
      for (const auto item : line.items) {
        YGNodeStyleSetMinWidth(item, 1);
        YGNodeStyleSetMaxWidth(item, 1000);
      }
    }
    if (clampsOne) {
      YGNodeStyleSetMinWidth(line.items[kItems / 2], 12);
    }
    return line.layOut();
  };
  // The first count of a process also pays what is done once
  cost(true, false);
  const auto without = cost(false, false);
  const auto unclamped = cost(true, false);
  const auto withoutButOne = cost(false, true);
  const auto clamped = cost(true, true);
  if (!without || !unclamped || !withoutButOne || !clamped) {
    GTEST_SKIP() << "needs a counter of instructions";
  }
  EXPECT_LT(
      static_cast<double>(*unclamped - *without),
      0.565 * static_cast<double>(*clamped - *withoutButOne));
}

TEST(FlexLineLimitsTest, one_item_held_by_its_minimum_among_many) {
  Line line{10};
  YGConfigSetErrata(line.config.get(), YGErrataNone);
  YGNodeStyleSetWidth(line.row.get(), 1000);
  for (const auto item : line.items) {
    YGNodeStyleSetFlexBasis(item, 50);
  }
  YGNodeStyleSetMinWidth(line.items[3], 80);
  line.layOut();
  // It starts to grow from its basis, as the others, and passes its minimum
  for (const auto item : line.items) {
    EXPECT_FLOAT_EQ(100, YGNodeLayoutGetWidth(item));
  }
}

TEST(FlexLineLimitsTest, one_item_held_by_its_maximum_among_many) {
  Line line{10};
  YGConfigSetErrata(line.config.get(), YGErrataNone);
  YGNodeStyleSetWidth(line.row.get(), 1010);
  for (const auto item : line.items) {
    YGNodeStyleSetFlexBasis(item, 50);
  }
  YGNodeStyleSetFlexBasis(line.items[3], 200);
  YGNodeStyleSetMaxWidth(line.items[3], 110);
  line.layOut();
  for (const auto item : line.items) {
    EXPECT_FLOAT_EQ(
        item == line.items[3] ? 110.0f : 100.0f, YGNodeLayoutGetWidth(item));
  }
}

// No limit changes a start size, and the line still has a violation of each
// kind: with this erratum the minimum in percent is of the owner's 100 while
// the line is collected and of the row's 300 while it flexes. Only the maximum
// is frozen at first, as the sum of the violations is negative.
TEST(FlexLineLimitsTest, both_kinds_of_violation_without_a_clamped_item) {
  Line line{2};
  YGConfigSetErrata(
      line.config.get(), YGErrataFlexItemPercentMinMaxAgainstContainerOwner);
  YGNodeStyleSetWidth(line.row.get(), 300);
  for (const auto item : line.items) {
    YGNodeStyleSetFlexBasis(item, 100);
  }
  YGNodeStyleSetMaxWidth(line.items[0], 110);
  YGNodeStyleSetMinWidthPercent(line.items[1], 60);
  YGNodeCalculateLayout(line.row.get(), 100, YGUndefined, YGDirectionLTR);
  EXPECT_FLOAT_EQ(110, YGNodeLayoutGetWidth(line.items[0]));
  EXPECT_FLOAT_EQ(190, YGNodeLayoutGetWidth(line.items[1]));
}
