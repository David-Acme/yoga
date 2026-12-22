/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "nacar/oracle/src/Invariants.h"

// The public-position rule must accept what the default engine writes, for
// every node that has a box, and report anything else.

namespace {

using nacar::oracle::Axis;
using nacar::oracle::axisProblem;
using nacar::oracle::GridKind;

constexpr std::uint32_t ROUNDING_FEEDS_LAYOUT = 1U << 16;

/** One absolutely positioned node; parents come before their children. */
struct Box {
  int parent = -1;
  float scale = 1.0F;
  float left = 0.0F;
  float top = 0.0F;
  float width = 10.0F;
  float height = 10.0F;
  bool text = false;
  YGDisplay display = YGDisplayFlex;
  std::uint32_t errata = 0;
};

class Tree {
 public:
  Tree(const std::vector<Box>& boxes, bool unrounded) {
    for (const auto& box : boxes) {
      const auto config = YGConfigNew();
      YGConfigSetPointScaleFactor(config, unrounded ? 0.0F : box.scale);
      YGConfigSetErrata(config, static_cast<YGErrata>(box.errata));
      const auto node = YGNodeNewWithConfig(config);
      YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
      YGNodeStyleSetPosition(node, YGEdgeLeft, box.left);
      YGNodeStyleSetPosition(node, YGEdgeTop, box.top);
      YGNodeStyleSetWidth(node, box.width);
      YGNodeStyleSetHeight(node, box.height);
      YGNodeStyleSetDisplay(node, box.display);
      if (box.text) {
        YGNodeSetNodeType(node, YGNodeTypeText);
      }
      if (box.parent >= 0) {
        const auto parent = nodes_[static_cast<std::size_t>(box.parent)];
        YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
      }
      nodes_.push_back(node);
      configs_.push_back(config);
      parents_.push_back(box.parent);
    }
    YGNodeCalculateLayout(
        nodes_.front(), YGUndefined, YGUndefined, YGDirectionLTR);
  }

  Tree(const Tree&) = delete;
  Tree& operator=(const Tree&) = delete;

  ~Tree() {
    for (auto node = nodes_.rbegin(); node != nodes_.rend(); ++node) {
      YGNodeFree(*node);
    }
    for (const auto config : configs_) {
      YGConfigFree(config);
    }
  }

  std::vector<YGNodeConstRef> chain(std::size_t index) const {
    std::vector<YGNodeConstRef> result;
    for (auto at = static_cast<int>(index); at >= 0;
         at = parents_[static_cast<std::size_t>(at)]) {
      result.push_back(nodes_[static_cast<std::size_t>(at)]);
    }
    return result;
  }

 private:
  std::vector<YGNodeRef> nodes_;
  std::vector<YGConfigRef> configs_;
  std::vector<int> parents_;
};

/** The nodes of the tree that the rule reports, with the reason. */
std::vector<std::string> violations(const std::vector<Box>& boxes) {
  const Tree live{boxes, false};
  const Tree reference{boxes, true};
  std::vector<std::string> result;
  for (std::size_t index = 0; index < boxes.size(); ++index) {
    const auto check =
        nacar::oracle::gridCheck(live.chain(index), reference.chain(index));
    if (check.violated) {
      result.push_back("node " + std::to_string(index) + " " + check.detail);
    }
  }
  return result;
}

const std::vector<std::string> NONE;

} // namespace

// Fractions chosen so that snapping a child from its parent instead of from the
// root gives another pixel, and so that floor and ceil differ on text.
TEST(GridRule, AcceptsBoxesOfEveryKind) {
  EXPECT_EQ(
      violations({
          {.scale = 1.25F, .width = 200.0F, .height = 200.0F},
          {.parent = 0,
           .scale = 1.25F,
           .left = 9.92F,
           .top = 9.92F,
           .width = 50.3F,
           .height = 50.7F},
          {.parent = 1,
           .scale = 1.25F,
           .left = 5.12F,
           .top = 5.12F,
           .width = 10.45F,
           .height = 10.45F},
          {.parent = 1,
           .scale = 1.25F,
           .left = 3.7F,
           .top = 3.7F,
           .width = 10.45F,
           .height = 8.2F,
           .text = true},
          {.parent = 1,
           .scale = 1.25F,
           .left = 3.7F,
           .top = 3.7F,
           .width = 8.0F,
           .height = 8.0F,
           .text = true},
          {.parent = 1,
           .scale = 0.0F,
           .left = 3.7F,
           .top = 3.7F,
           .width = 10.45F},
      }),
      NONE);
}

TEST(GridRule, SkipsNodesWithNoBox) {
  EXPECT_EQ(
      violations({
          {.scale = 0.0F, .width = 200.0F, .height = 200.0F},
          {.parent = 0,
           .scale = 0.0F,
           .left = 10.3F,
           .top = 20.7F,
           .width = 50.0F,
           .height = 50.0F},
          {.parent = 1, .display = YGDisplayNone},
          {.parent = 2, .left = 3.3F},
          {.parent = 1, .display = YGDisplayContents},
          // Has a box, so it is checked.
          {.parent = 4, .left = 5.25F, .top = 5.25F, .width = 10.25F},
      }),
      NONE);
}

TEST(GridRule, SkipsTreesWhoseRootAsksForTheEarlierRounding) {
  // The earlier pass snaps a child from its parent: 0 where the rule wants 1.
  const std::vector<Box> boxes{
      {.width = 100.0F, .height = 100.0F, .errata = ROUNDING_FEEDS_LAYOUT},
      {.parent = 0, .left = 0.3F, .width = 50.0F},
      {.parent = 1, .left = 0.3F},
  };
  EXPECT_EQ(violations(boxes), NONE);
}

TEST(GridRule, RoundsTiesAsTheEngine) {
  // Within 0.0001 of a half, which the engine rounds up.
  EXPECT_EQ(
      violations({
          {.width = 100.0F, .height = 100.0F},
          {.parent = 0, .left = 2.49995F, .top = 2.49995F},
      }),
      NONE);
}

TEST(GridRule, FloorsTextPositionsAsTheEngine) {
  // 0.0005 short of a pixel is not whole for the engine; 0.00005 is.
  EXPECT_EQ(
      violations({
          {.width = 100.0F, .height = 100.0F},
          {.parent = 0, .left = 2.9995F, .top = 5.99995F, .text = true},
      }),
      NONE);
}

TEST(GridRule, AcceptsATextSizeNearestToAWholePixelAsTheEngine) {
  // The float nearest to 128.03 is 12802.99988 pixels at a scale of 100.
  const Axis text{
      .name = "left",
      .edge = 0.0,
      .size = 128.03F,
      .unroundedEdge = 0.005,
      .unroundedSize = 128.03F};
  EXPECT_EQ(axisProblem(text, 100.0, GridKind::Text), "");
}

TEST(GridRule, ReportsAWrongSizeOfTextAndUnscaledBoxes) {
  const Axis text{
      .name = "left",
      .edge = 3.0,
      // One pixel short of the 12 that the engine writes.
      .size = 11.0,
      .unroundedEdge = 3.7,
      .unroundedSize = 10.5};
  EXPECT_NE(axisProblem(text, 1.0, GridKind::Text), "");
  const Axis unscaled{
      .name = "left",
      .edge = 3.7,
      .size = 11.5,
      .unroundedEdge = 3.7,
      .unroundedSize = 10.5};
  EXPECT_NE(axisProblem(unscaled, 0.0, GridKind::Unrounded), "");
}
