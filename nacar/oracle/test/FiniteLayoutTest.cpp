/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// No tree of finite styles gives a size that is not finite. These trees often
// freeze every growing item of a line: percentage minimums, small maximums,
// factors whose float total rounds, negative factors and factors far apart.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <random>

namespace {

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

void expectFiniteSizes(YGConfigRef config) {
  uint32_t nonFinite = 0;
  uint32_t firstSeed = 0;
  for (uint32_t seed = 0; seed < 4000; seed++) {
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
  EXPECT_EQ(nonFinite, 0u) << "first seed " << firstSeed;
  YGConfigFree(config);
}

} // namespace

TEST(FiniteLayout, DefaultErrata) {
  expectFiniteSizes(YGConfigNew());
}

TEST(FiniteLayout, ClassicErrata) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataClassic);
  expectFiniteSizes(config);
}

TEST(FiniteLayout, NoErrata) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  expectFiniteSizes(config);
}
