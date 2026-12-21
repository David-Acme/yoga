/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

#include <functional>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace facebook::yoga::test {

namespace {

// The rule for the processed width and height, computed from the style alone.
Style::SizeLength freshDimension(YGNodeRef node, Dimension dimension) {
  const Style& style = resolveRef(node)->style();
  const auto max = style.maxDimension(dimension);
  if (max.isDefined() && max == style.minDimension(dimension)) {
    return max;
  }
  return style.dimension(dimension);
}

// Checked without a layout pass: the processed values must already be current.
void expectProcessedMatchesFresh(YGNodeRef node) {
  for (auto dimension : {Dimension::Width, Dimension::Height}) {
    EXPECT_TRUE(
        resolveRef(node)->getProcessedDimension(dimension) ==
        freshDimension(node, dimension));
  }
}

using CSetter = std::function<void(YGNodeRef, float)>;

const std::vector<CSetter>& cSetters() {
  static const std::vector<CSetter> setters = {
      [](YGNodeRef n, float v) { YGNodeStyleSetWidth(n, v); },
      [](YGNodeRef n, float v) { YGNodeStyleSetWidthPercent(n, v); },
      [](YGNodeRef n, float) { YGNodeStyleSetWidthAuto(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetWidthMaxContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetWidthFitContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetWidthStretch(n); },
      [](YGNodeRef n, float v) { YGNodeStyleSetHeight(n, v); },
      [](YGNodeRef n, float v) { YGNodeStyleSetHeightPercent(n, v); },
      [](YGNodeRef n, float) { YGNodeStyleSetHeightAuto(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetHeightMaxContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetHeightFitContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetHeightStretch(n); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMinWidth(n, v); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMinWidthPercent(n, v); },
      [](YGNodeRef n, float) { YGNodeStyleSetMinWidthMaxContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMinWidthFitContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMinWidthStretch(n); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMinHeight(n, v); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMinHeightPercent(n, v); },
      [](YGNodeRef n, float) { YGNodeStyleSetMinHeightMaxContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMinHeightFitContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMinHeightStretch(n); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMaxWidth(n, v); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMaxWidthPercent(n, v); },
      [](YGNodeRef n, float) { YGNodeStyleSetMaxWidthMaxContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMaxWidthFitContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMaxWidthStretch(n); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMaxHeight(n, v); },
      [](YGNodeRef n, float v) { YGNodeStyleSetMaxHeightPercent(n, v); },
      [](YGNodeRef n, float) { YGNodeStyleSetMaxHeightMaxContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMaxHeightFitContent(n); },
      [](YGNodeRef n, float) { YGNodeStyleSetMaxHeightStretch(n); },
  };
  return setters;
}

// Writes through the mutable Style of a node, the path that bypasses the C
// setters.
void randomStyleWrite(std::mt19937& rng, YGNodeRef node) {
  constexpr float values[] = {0.0f, 12.5f, 40.0f, 90.0f};
  const float value = values[rng() % std::size(values)];
  const auto axis = rng() % 2 == 0 ? Dimension::Width : Dimension::Height;
  Style& style = resolveRef(node)->style();
  switch (rng() % 3) {
    case 0: {
      const Style::SizeLength choices[] = {
          StyleSizeLength::points(value),
          StyleSizeLength::percent(value),
          StyleSizeLength::ofAuto(),
          StyleSizeLength::ofMaxContent(),
          StyleSizeLength::ofFitContent(),
          StyleSizeLength::ofStretch()};
      style.setDimension(axis, choices[rng() % std::size(choices)]);
      break;
    }
    case 1: {
      const Style::SizeLength choices[] = {
          StyleSizeLength::points(value),
          StyleSizeLength::percent(value),
          StyleSizeLength::undefined(),
          StyleSizeLength::ofMaxContent(),
          StyleSizeLength::ofFitContent(),
          StyleSizeLength::ofStretch()};
      style.setMinDimension(axis, choices[rng() % std::size(choices)]);
      break;
    }
    default: {
      const Style::SizeLength choices[] = {
          StyleSizeLength::points(value),
          StyleSizeLength::percent(value),
          StyleSizeLength::undefined(),
          StyleSizeLength::ofMaxContent(),
          StyleSizeLength::ofFitContent(),
          StyleSizeLength::ofStretch()};
      style.setMaxDimension(axis, choices[rng() % std::size(choices)]);
      break;
    }
  }
}

} // namespace

TEST(ProcessedDimensionsTest, NewNodeMatchesDefaultStyle) {
  YGNodeRef node = YGNodeNew();
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, DimensionSettersUpdateProcessed) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 100);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthPercent(node, 50);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthAuto(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthMaxContent(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthFitContent(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidthStretch(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetHeight(node, 80);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetHeightPercent(node, 25);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetHeightAuto(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, MinMaxSettersUpdateProcessed) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 100);
  YGNodeStyleSetMinWidth(node, 40);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMaxWidth(node, 40);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMaxWidth(node, 60);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMinWidth(node, 60);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMinHeightPercent(node, 30);
  YGNodeStyleSetMaxHeightPercent(node, 30);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMaxHeightStretch(node);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetMinHeightFitContent(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, CopyStyleUpdatesProcessed) {
  YGNodeRef source = YGNodeNew();
  YGNodeStyleSetWidth(source, 90);
  YGNodeStyleSetMinHeight(source, 25);
  YGNodeStyleSetMaxHeight(source, 25);
  YGNodeRef target = YGNodeNew();
  YGNodeCopyStyle(target, source);
  expectProcessedMatchesFresh(target);
  YGNodeFree(target);
  YGNodeFree(source);
}

TEST(ProcessedDimensionsTest, CloneKeepsProcessed) {
  YGNodeRef source = YGNodeNew();
  YGNodeStyleSetWidth(source, 70);
  YGNodeStyleSetMinWidth(source, 20);
  YGNodeStyleSetMaxWidth(source, 20);
  YGNodeRef clone = YGNodeClone(source);
  expectProcessedMatchesFresh(clone);
  YGNodeFree(clone);
  YGNodeFree(source);
}

TEST(ProcessedDimensionsTest, ResetRestoresDefaultProcessed) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 10);
  YGNodeStyleSetMinHeight(node, 5);
  YGNodeStyleSetMaxHeight(node, 5);
  YGNodeReset(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, MutableStyleWritesUpdateProcessed) {
  YGNodeRef node = YGNodeNew();
  Style& style = resolveRef(node)->style();
  style.setMinDimension(Dimension::Width, StyleSizeLength::points(50));
  style.setMaxDimension(Dimension::Width, StyleSizeLength::points(50));
  expectProcessedMatchesFresh(node);
  style.setDimension(Dimension::Height, StyleSizeLength::points(30));
  expectProcessedMatchesFresh(node);
  style.setMaxDimension(Dimension::Height, StyleSizeLength::points(10));
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, AssignedMutableStyleUpdatesProcessed) {
  YGNodeRef source = YGNodeNew();
  YGNodeStyleSetWidth(source, 70);
  YGNodeStyleSetMinHeight(source, 25);
  YGNodeStyleSetMaxHeight(source, 25);
  YGNodeRef node = YGNodeNew();
  resolveRef(node)->style() = resolveRef(source)->style();
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
  YGNodeFree(source);
}

TEST(ProcessedDimensionsTest, NearlyEqualMinAndMaxUseMax) {
  YGNodeRef node = YGNodeNew();
  YGNodeStyleSetWidth(node, 100);
  YGNodeStyleSetMinWidth(node, 40);
  YGNodeStyleSetMaxWidth(node, 40.00001f);
  EXPECT_TRUE(
      resolveRef(node)->getProcessedDimension(Dimension::Width) ==
      Style::SizeLength{StyleSizeLength::points(40.00001f)});
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, MovedNodeAndMovedStyleKeepProcessed) {
  Node source;
  source.style().setDimension(Dimension::Width, StyleSizeLength::points(70));
  source.style().setMinDimension(
      Dimension::Height, StyleSizeLength::points(25));
  source.style().setMaxDimension(
      Dimension::Height, StyleSizeLength::points(25));
  Node moved{std::move(source)};
  expectProcessedMatchesFresh(&moved);

  Node target;
  target.style() = std::move(moved.style());
  expectProcessedMatchesFresh(&target);
}

TEST(ProcessedDimensionsTest, ConfigAndWebDefaultsKeepProcessed) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetUseWebDefaults(config, true);
  YGConfigRef other = YGConfigNew();
  YGConfigSetUseWebDefaults(other, true);
  YGConfigSetPointScaleFactor(other, 3);
  YGNodeRef node = YGNodeNewWithConfig(config);
  expectProcessedMatchesFresh(node);
  YGNodeStyleSetWidth(node, 40);
  YGNodeSetConfig(node, other);
  expectProcessedMatchesFresh(node);
  YGNodeReset(node);
  expectProcessedMatchesFresh(node);
  YGNodeFree(node);
  YGConfigFree(config);
  YGConfigFree(other);
}

TEST(ProcessedDimensionsTest, EveryCSetterMatchesFreshCompute) {
  YGNodeRef node = YGNodeNew();
  for (const auto& setter : cSetters()) {
    for (float value : {YGUndefined, 0.0f, 25.0f, 60.0f}) {
      setter(node, value);
      expectProcessedMatchesFresh(node);
    }
  }
  YGNodeFree(node);
}

TEST(ProcessedDimensionsTest, RandomWritesKeepProcessedMatchingFresh) {
  for (uint32_t seed = 1; seed <= 16; ++seed) {
    std::mt19937 rng{seed};
    YGNodeRef a = YGNodeNew();
    YGNodeRef b = YGNodeNew();
    for (int step = 0; step < 300; ++step) {
      SCOPED_TRACE(
          "seed " + std::to_string(seed) + " step " + std::to_string(step));
      const bool useA = rng() % 2 == 0;
      YGNodeRef node = useA ? a : b;
      YGNodeRef other = useA ? b : a;
      switch (rng() % 6) {
        case 0: {
          const auto& setters = cSetters();
          const float values[] = {YGUndefined, 0.0f, 12.5f, 40.0f};
          setters[rng() % setters.size()](
              node, values[rng() % std::size(values)]);
          break;
        }
        case 1:
          randomStyleWrite(rng, node);
          break;
        case 2:
          resolveRef(node)->style() = resolveRef(other)->style();
          break;
        case 3:
          YGNodeCopyStyle(node, other);
          break;
        case 4: {
          YGNodeRef clone = YGNodeClone(node);
          expectProcessedMatchesFresh(clone);
          YGNodeFree(clone);
          break;
        }
        default:
          YGNodeReset(node);
          break;
      }
      expectProcessedMatchesFresh(a);
      expectProcessedMatchesFresh(b);
    }
    YGNodeFree(a);
    YGNodeFree(b);
  }
}

} // namespace facebook::yoga::test
