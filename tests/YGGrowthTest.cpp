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
#include <vector>

using facebook::yoga::test::countAllocations;
using facebook::yoga::test::countInstructions;

namespace {

// `instructions` builds n children and counts one operation over all of them
void expectSameCostPerChild(
    const std::function<std::optional<uint64_t>(size_t)>& instructions) {
  constexpr size_t kFew = 500;
  constexpr size_t kMany = 4000;
  const auto few = instructions(kFew);
  const auto many = instructions(kMany);
  if (!few || !many) {
    GTEST_SKIP() << "needs a counter of instructions";
  }
  EXPECT_LT(
      static_cast<double>(*many) / kMany, 2 * static_cast<double>(*few) / kFew);
}

YGNodeRef parentOf(size_t count) {
  const YGNodeRef parent = YGNodeNew();
  for (size_t i = 0; i < count; i++) {
    YGNodeInsertChild(parent, YGNodeNew(), i);
  }
  return parent;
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

// The walk through display: contents holds one entry for each node it is inside.
// An iterator that is copied at each child copies them all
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
