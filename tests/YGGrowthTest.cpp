/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The cost of one child must not grow with the number of its siblings. The
// benchmark compares a change with its base, so it cannot show such a cost when
// both have it.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

#include "util/AllocationCounter.h"
#include "util/InstructionCounter.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using facebook::yoga::test::countAllocations;
using facebook::yoga::test::countInstructions;

namespace {

// `instructions` builds n children and counts one operation over all of them
void expectSameCostPerChild(
    const std::function<std::optional<uint64_t>(size_t)>& instructions,
    size_t few = 500,
    size_t many = 4000) {
  // The first count of a process also pays what is done once
  instructions(few);
  const auto atFew = instructions(few);
  const auto atMany = instructions(many);
  if (!atFew || !atMany) {
    GTEST_SKIP() << "needs a counter of instructions";
  }
  EXPECT_LT(
      static_cast<double>(*atMany) / static_cast<double>(many),
      2 * static_cast<double>(*atFew) / static_cast<double>(few));
}

YGNodeRef parentOf(size_t count) {
  const YGNodeRef parent = YGNodeNew();
  for (size_t i = 0; i < count; i++) {
    YGNodeInsertChild(parent, YGNodeNew(), i);
  }
  return parent;
}

// A grid of one column whose rows are areas, each with an item placed by its
// name or by its lines
YGNodeRef gridOfRows(size_t count, bool byName) {
  const YGNodeRef grid = YGNodeNew();
  YGNodeStyleSetDisplay(grid, YGDisplayGrid);
  YGNodeStyleSetGridTemplateAreasCount(grid, count, 1, count);
  for (size_t i = 0; i < count; i++) {
    const std::string name = "row-" + std::to_string(i);
    const auto row = static_cast<int>(i + 1);
    YGNodeStyleSetGridTemplateArea(grid, i, name.c_str(), row, row + 1, 1, 2);
    const YGNodeRef item = YGNodeNew();
    if (byName) {
      YGNodeStyleSetGridArea(item, name.c_str());
    } else {
      YGNodeStyleSetGridRowStart(item, row);
      YGNodeStyleSetGridRowEnd(item, row + 1);
      YGNodeStyleSetGridColumnStart(item, 1);
      YGNodeStyleSetGridColumnEnd(item, 2);
    }
    YGNodeStyleSetHeight(item, 1);
    YGNodeInsertChild(grid, item, i);
  }
  return grid;
}

std::vector<YGNodeRef> childrenOf(YGNodeConstRef parent) {
  std::vector<YGNodeRef> children;
  for (size_t i = 0; i < YGNodeGetChildCount(parent); i++) {
    children.push_back(YGNodeGetChild(const_cast<YGNodeRef>(parent), i));
  }
  return children;
}

} // namespace

TEST(YogaTest, growth_of_swapping_every_child) {
  expectSameCostPerChild([](size_t count) {
    const YGNodeRef parent = parentOf(count);
    // A change of display makes the parent count its children again
    YGNodeStyleSetDisplay(YGNodeGetChild(parent, 0), YGDisplayContents);
    YGNodeStyleSetDisplay(YGNodeGetChild(parent, 0), YGDisplayFlex);
    const auto replaced = childrenOf(parent);
    std::vector<YGNodeRef> updated;
    for (const YGNodeRef child : replaced) {
      updated.push_back(YGNodeClone(child));
    }
    const auto instructions = countInstructions([&] {
      for (size_t i = 0; i < count; i++) {
        YGNodeSwapChild(parent, updated[i], i);
      }
    });
    for (const YGNodeRef child : replaced) {
      YGNodeFree(child);
    }
    YGNodeFreeRecursive(parent);
    return instructions;
  });
}

// As a host does to copy a list: clone the parent, then swap in a clone of each
TEST(YogaTest, growth_of_copying_a_list) {
  expectSameCostPerChild([](size_t count) {
    const YGNodeRef parent = parentOf(count);
    YGNodeRef copy = nullptr;
    const auto instructions = countInstructions([&] {
      copy = YGNodeClone(parent);
      for (size_t i = 0; i < count; i++) {
        YGNodeSwapChild(copy, YGNodeClone(YGNodeGetChild(copy, i)), i);
      }
    });
    YGNodeFreeRecursive(copy);
    YGNodeFreeRecursive(parent);
    return instructions;
  });
}

// The walk through display: contents holds one entry for each node it is
// inside. An iterator that is copied at each child copies them all
TEST(YogaTest, growth_of_counting_children_through_contents) {
  constexpr size_t kDepth = 8;
  constexpr size_t kLeaves = 100;
  const YGNodeRef root = YGNodeNew();
  YGNodeRef inner = root;
  for (size_t depth = 0; depth < kDepth; depth++) {
    const YGNodeRef contents = YGNodeNew();
    YGNodeStyleSetDisplay(contents, YGDisplayContents);
    YGNodeInsertChild(inner, contents, 0);
    inner = contents;
  }
  for (size_t i = 0; i < kLeaves; i++) {
    YGNodeInsertChild(inner, YGNodeNew(), i);
  }

  size_t counted = 0;
  const auto count = countAllocations([&] {
    counted = facebook::yoga::resolveRef(root)->getLayoutChildCount();
  });
  EXPECT_EQ(counted, kLeaves);
  EXPECT_EQ(count.allocations, kDepth);
  YGNodeFreeRecursive(root);
}

TEST(YogaTest, growth_of_removing_every_child_from_the_back) {
  expectSameCostPerChild([](size_t count) {
    const YGNodeRef parent = parentOf(count);
    const auto children = childrenOf(parent);
    const auto instructions = countInstructions([&] {
      for (size_t i = count; i-- > 0;) {
        YGNodeRemoveChild(parent, children[i]);
      }
    });
    for (const YGNodeRef child : children) {
      YGNodeFree(child);
    }
    YGNodeFree(parent);
    return instructions;
  });
}

// Moving the list for each child is a small part of freeing it, so it shows
// only in a long list
TEST(YogaTest, growth_of_freeing_a_tree) {
  expectSameCostPerChild(
      [](size_t count) {
        const YGNodeRef parent = parentOf(count);
        return countInstructions([&] { YGNodeFreeRecursive(parent); });
      },
      1000,
      32000);
}

// What the names add to a layout of the same grid placed by lines. The whole
// layout would hide it
TEST(YogaTest, growth_of_placing_items_by_area_name) {
  expectSameCostPerChild(
      [](size_t count) -> std::optional<uint64_t> {
        std::optional<uint64_t> instructions[2];
        for (const bool byName : {false, true}) {
          const YGNodeRef grid = gridOfRows(count, byName);
          instructions[byName ? 1 : 0] = countInstructions([&] {
            YGNodeCalculateLayout(grid, 100, YGUndefined, YGDirectionLTR);
          });
          YGNodeFreeRecursive(grid);
        }
        if (!instructions[0] || !instructions[1]) {
          return std::nullopt;
        }
        return *instructions[1] - *instructions[0];
      },
      32,
      512);
}
