/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>
#include <bit>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace {

// Chains of up to two boxes of every kind over one item, each laid out at every
// sequence of three sizes: the small trees in which a result kept from an
// earlier layout shows. `tests/YGFlexBasisRequestTest.cpp` has a short version
enum Box {
  Plain,
  Height,
  MaxHeight,
  AspectRatio,
  Absolute,
  ContentsWithHeight,
  Grow,
  Row,
  BoxKinds
};

enum Item { PointBasis, PointBasisOverLeaf, PercentBasisOverLeaf, Flex };

constexpr std::array<float, 3> Sizes = {YGUndefined, 102.0f, 59.0f};
// Each pair of a width and a height
constexpr int Layouts = 9;
// The root, two boxes and the item
constexpr int MaxNodes = 4;

struct Chain {
  YGNodeRef root;
  std::array<YGNodeRef, MaxNodes> nodes;
  int count;
};

/** The bits of the position and size of every node of a chain */
using Boxes = std::array<std::uint32_t, MaxNodes * 4>;

void applyBox(YGNodeRef node, Box box) {
  switch (box) {
    case Height:
      YGNodeStyleSetHeight(node, 43);
      break;
    case MaxHeight:
      YGNodeStyleSetMaxHeight(node, 43);
      break;
    case AspectRatio:
      YGNodeStyleSetWidth(node, 62);
      YGNodeStyleSetAspectRatio(node, 0.5f);
      break;
    case Absolute:
      YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
      break;
    case ContentsWithHeight:
      YGNodeStyleSetDisplay(node, YGDisplayContents);
      YGNodeStyleSetHeight(node, 43);
      break;
    case Grow:
      YGNodeStyleSetFlexGrow(node, 1);
      break;
    case Row:
      YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
      break;
    case Plain:
    case BoxKinds:
      break;
  }
}

Chain buildChain(YGConfigRef config, const std::vector<Box>& boxes, Item kind) {
  Chain chain{YGNodeNewWithConfig(config), {}, 0};
  chain.nodes[chain.count++] = chain.root;
  YGNodeRef owner = chain.root;
  for (const Box box : boxes) {
    YGNodeRef node = YGNodeNewWithConfig(config);
    applyBox(node, box);
    YGNodeInsertChild(owner, node, 0);
    owner = node;
    chain.nodes[chain.count++] = node;
  }

  YGNodeRef item = YGNodeNewWithConfig(config);
  if (kind == PercentBasisOverLeaf) {
    YGNodeStyleSetFlexBasisPercent(item, 40);
  } else if (kind == Flex) {
    YGNodeStyleSetFlex(item, 1);
  } else {
    YGNodeStyleSetFlexBasis(item, 32);
  }
  if (kind != PointBasis) {
    YGNodeRef leaf = YGNodeNewWithConfig(config);
    YGNodeStyleSetWidth(leaf, 10);
    YGNodeStyleSetHeight(leaf, 10);
    YGNodeInsertChild(item, leaf, 0);
  }
  YGNodeInsertChild(owner, item, 0);
  chain.nodes[chain.count++] = item;
  return chain;
}

void layout(const Chain& chain, int request) {
  YGNodeCalculateLayout(
      chain.root, Sizes[request / 3], Sizes[request % 3], YGDirectionLTR);
}

Boxes readBoxes(const Chain& chain) {
  Boxes boxes{};
  int at = 0;
  for (int i = 0; i < chain.count; ++i) {
    const YGNodeRef node = chain.nodes[i];
    for (const float value :
         {YGNodeLayoutGetLeft(node),
          YGNodeLayoutGetTop(node),
          YGNodeLayoutGetWidth(node),
          YGNodeLayoutGetHeight(node)}) {
      boxes[at++] = std::bit_cast<std::uint32_t>(value);
    }
  }
  return boxes;
}

/** Counts the layouts of a live tree that differ from those of a fresh one. A
 * layout equal to the one before it is left out, as the root answers it from
 * its cache, and each prefix of a sequence is checked once */
int countHistoryDependentLayouts(
    YGConfigRef config,
    const std::vector<Box>& boxes,
    Item kind) {
  std::array<Boxes, Layouts> fresh{};
  for (int request = 0; request < Layouts; ++request) {
    const Chain chain = buildChain(config, boxes, kind);
    layout(chain, request);
    fresh[request] = readBoxes(chain);
    YGNodeFreeRecursive(chain.root);
  }

  int wrong = 0;
  const auto lowestOther = [](int request) { return request == 0 ? 1 : 0; };
  for (int first = 0; first < Layouts; ++first) {
    for (int second = 0; second < Layouts; ++second) {
      for (int third = 0; third < Layouts; ++third) {
        if (second == first || third == second) {
          continue;
        }
        const Chain live = buildChain(config, boxes, kind);
        const bool firstPair = third == lowestOther(second);
        layout(live, first);
        if (firstPair && second == lowestOther(first)) {
          wrong += readBoxes(live) != fresh[first] ? 1 : 0;
        }
        layout(live, second);
        if (firstPair) {
          wrong += readBoxes(live) != fresh[second] ? 1 : 0;
        }
        layout(live, third);
        wrong += readBoxes(live) != fresh[third] ? 1 : 0;
        YGNodeFreeRecursive(live.root);
      }
    }
  }
  return wrong;
}

class FlexBasisHistory : public testing::TestWithParam<std::tuple<int, bool>> {
};

std::string caseName(
    const testing::TestParamInfo<FlexBasisHistory::ParamType>& info) {
  constexpr std::array<const char*, 4> Names = {
      "point_basis",
      "point_basis_over_leaf",
      "percent_basis_over_leaf",
      "flex"};
  return std::string(Names[std::get<0>(info.param)]) +
      (std::get<1>(info.param) ? "_no_errata" : "_default_errata");
}

} // namespace

TEST_P(FlexBasisHistory, layout_does_not_depend_on_earlier_ones) {
  const auto [kind, noErrata] = GetParam();
  YGConfigRef config = YGConfigNew();
  if (noErrata) {
    YGConfigSetErrata(config, YGErrataNone);
  }
  for (int depth = 1; depth <= 2; ++depth) {
    const int shapes = depth == 1 ? BoxKinds : BoxKinds * BoxKinds;
    for (int shape = 0; shape < shapes; ++shape) {
      std::vector<Box> boxes;
      for (int i = 0, rest = shape; i < depth; ++i, rest /= BoxKinds) {
        boxes.push_back(static_cast<Box>(rest % BoxKinds));
      }
      EXPECT_EQ(
          0,
          countHistoryDependentLayouts(config, boxes, static_cast<Item>(kind)))
          << "depth " << depth << " shape " << shape;
    }
  }
  YGConfigFree(config);
}

INSTANTIATE_TEST_SUITE_P(
    FlexBasis,
    FlexBasisHistory,
    testing::Combine(
        testing::Values(
            PointBasis,
            PointBasisOverLeaf,
            PercentBasisOverLeaf,
            Flex),
        testing::Bool()),
    caseName);
