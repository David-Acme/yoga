/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Random histories, to count the layouts of a live tree that differ from a
// new one. against_upstream.py builds it with each engine.
//
//   histories <first seed> <seeds> <errata, -1 for the default> <grid 0|1>
//
// A history is a tree of 3 to 9 nodes and eight layouts, with one change of a
// style or of the owner's size before each layout after the first. The live
// run keeps one tree. The fresh run builds a tree for each layout, applies the
// same changes, and lays out only that step. With grid 1 half of the nodes
// start as grids or grid lanes. One line per seed:
//
//   <seed> <first step whose results differ, or -1> <non-finite 0|1>
//       <throws 0|1>
//
// A difference is any bit of left, top, width, height, right, bottom, margin or
// padding of any node.

#include <yoga/Yoga.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <random>
#include <vector>

namespace {

using Random = std::mt19937;

int pick(Random& r, int n) {
  return static_cast<int>(r() % static_cast<unsigned>(n));
}

float length(Random& r, int n) {
  return pick(r, 3) ? static_cast<float>(pick(r, n))
                    : static_cast<float>(pick(r, n * 10)) / 10.0f * 1.037f;
}

float percent(Random& r) {
  static constexpr std::array<float, 8> kValues =
      {0, 10, 25, 33.3f, 50, 75, 100, 130};
  return kValues[pick(r, 8)];
}

YGSize measureText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const auto words = reinterpret_cast<std::uintptr_t>(YGNodeGetContext(node));
  const float full = static_cast<float>(words) * 7.3f;
  const float got =
      widthMode == YGMeasureModeUndefined ? full : std::fmin(full, width);
  const float lines = std::ceil(full / std::fmax(got, 7.3f));
  const float tall = lines * 9.7f;
  return {
      widthMode == YGMeasureModeExactly ? width : got,
      heightMode == YGMeasureModeExactly ? height
          : heightMode == YGMeasureModeAtMost && words % 2
          ? std::fmin(tall, height)
          : tall};
}

template <class Points, class Percent>
void either(Random& r, YGNodeRef x, int n, Points points, Percent share) {
  if (pick(r, 2)) {
    points(x, length(r, n));
  } else {
    share(x, percent(r));
  }
}

template <class Set>
void track(Random& r, Set set) {
  static constexpr YGGridTrackType kTypes[] = {
      YGGridTrackTypeAuto,
      YGGridTrackTypePoints,
      YGGridTrackTypePercent,
      YGGridTrackTypeFr,
      YGGridTrackTypeMaxContent,
      YGGridTrackTypeFitContent};
  const auto type = kTypes[pick(r, 6)];
  const float value = type == YGGridTrackTypeFr
      ? static_cast<float>(1 + pick(r, 3))
      : type == YGGridTrackTypePercent ? percent(r)
                                       : length(r, 60);
  set(type, value);
}

void gridStyle(Random& r, YGNodeRef x) {
  const int kind = pick(r, 10);
  const int n = pick(r, 4);
  const int line = 1 + pick(r, 3);
  switch (kind) {
    case 0:
    case 1:
      YGNodeStyleSetGridTemplateColumnsCount(x, n);
      for (int i = 0; i < n; i++) {
        track(r, [&](auto type, float value) {
          YGNodeStyleSetGridTemplateColumn(x, i, type, value);
        });
      }
      break;
    case 2:
    case 3:
      YGNodeStyleSetGridTemplateRowsCount(x, n);
      for (int i = 0; i < n; i++) {
        track(r, [&](auto type, float value) {
          YGNodeStyleSetGridTemplateRow(x, i, type, value);
        });
      }
      break;
    case 4:
      YGNodeStyleSetGridAutoColumnsCount(x, 1);
      track(r, [&](auto type, float value) {
        YGNodeStyleSetGridAutoColumn(x, 0, type, value);
      });
      break;
    case 5:
      YGNodeStyleSetGridAutoRowsCount(x, 1);
      track(r, [&](auto type, float value) {
        YGNodeStyleSetGridAutoRow(x, 0, type, value);
      });
      break;
    case 6:
      YGNodeStyleSetGridAutoFlow(x, static_cast<YGGridAutoFlow>(n));
      break;
    case 7:
      if (n % 2) {
        YGNodeStyleSetGridColumnStart(x, line);
      } else {
        YGNodeStyleSetGridColumnStartSpan(x, line);
      }
      break;
    case 8:
      if (n % 2) {
        YGNodeStyleSetGridRowStart(x, line);
      } else {
        YGNodeStyleSetGridRowStartSpan(x, line);
      }
      break;
    case 9:
      YGNodeStyleSetDisplay(x, n % 2 ? YGDisplayGrid : YGDisplayGridLanes);
      break;
  }
}

void style(Random& r, YGNodeRef x, bool grid) {
  if (grid && pick(r, 3) == 0) {
    gridStyle(r, x);
    return;
  }
  static constexpr std::array<float, 4> kFactors = {0, 0.5f, 1, 2};
  static constexpr std::array<float, 4> kRatios = {0.5f, 1, 2, NAN};
  static constexpr std::array<YGDisplay, 5> kDisplays = {
      YGDisplayFlex,
      YGDisplayNone,
      YGDisplayContents,
      YGDisplayGrid,
      YGDisplayGrid};
  switch (pick(r, 30)) {
    case 0:
      YGNodeStyleSetFlexDirection(
          x, static_cast<YGFlexDirection>(pick(r, 4)));
      break;
    case 1:
      YGNodeStyleSetFlexWrap(x, static_cast<YGWrap>(pick(r, 3)));
      break;
    case 2:
      YGNodeStyleSetAlignItems(x, static_cast<YGAlign>(1 + pick(r, 5)));
      break;
    case 3:
      YGNodeStyleSetAlignSelf(x, static_cast<YGAlign>(pick(r, 6)));
      break;
    case 4:
      YGNodeStyleSetJustifyContent(x, static_cast<YGJustify>(pick(r, 6)));
      break;
    case 5:
    case 6:
      either(r, x, 90, YGNodeStyleSetWidth, YGNodeStyleSetWidthPercent);
      break;
    case 7:
    case 8:
      either(r, x, 90, YGNodeStyleSetHeight, YGNodeStyleSetHeightPercent);
      break;
    case 9:
    case 10:
      either(r, x, 70, YGNodeStyleSetMinWidth, YGNodeStyleSetMinWidthPercent);
      break;
    case 11:
    case 12:
      either(r, x, 70, YGNodeStyleSetMinHeight, YGNodeStyleSetMinHeightPercent);
      break;
    case 13:
    case 14:
      either(r, x, 60, YGNodeStyleSetMaxWidth, YGNodeStyleSetMaxWidthPercent);
      break;
    case 15:
    case 16:
      either(r, x, 60, YGNodeStyleSetMaxHeight, YGNodeStyleSetMaxHeightPercent);
      break;
    case 17:
    case 18:
      either(r, x, 60, YGNodeStyleSetFlexBasis, YGNodeStyleSetFlexBasisPercent);
      break;
    case 19:
      YGNodeStyleSetFlexGrow(x, kFactors[pick(r, 4)]);
      break;
    case 20:
      YGNodeStyleSetFlexShrink(x, kFactors[pick(r, 4)]);
      break;
    case 21: {
      const auto edge = static_cast<YGEdge>(pick(r, 9));
      if (pick(r, 4) == 0) {
        YGNodeStyleSetMarginAuto(x, edge);
      } else if (pick(r, 2)) {
        YGNodeStyleSetMargin(x, edge, length(r, 9));
      } else {
        YGNodeStyleSetMarginPercent(x, edge, static_cast<float>(pick(r, 20)));
      }
      break;
    }
    case 22: {
      const auto edge = static_cast<YGEdge>(pick(r, 9));
      if (pick(r, 2)) {
        YGNodeStyleSetPadding(x, edge, length(r, 9));
      } else {
        YGNodeStyleSetPaddingPercent(x, edge, static_cast<float>(pick(r, 20)));
      }
      break;
    }
    case 23:
      YGNodeStyleSetDisplay(x, kDisplays[pick(r, 5)]);
      break;
    case 24:
      YGNodeStyleSetPositionType(
          x, static_cast<YGPositionType>(pick(r, 3)));
      if (pick(r, 2)) {
        // Drawn in this order, so that every compiler draws the same history
        const float value = percent(r);
        const auto edge = static_cast<YGEdge>(pick(r, 4));
        YGNodeStyleSetPositionPercent(x, edge, value);
      }
      break;
    case 25:
      YGNodeStyleSetAspectRatio(x, kRatios[pick(r, 4)]);
      break;
    case 26:
      YGNodeStyleSetBoxSizing(x, static_cast<YGBoxSizing>(pick(r, 2)));
      break;
    case 27:
      YGNodeStyleSetOverflow(x, static_cast<YGOverflow>(pick(r, 3)));
      break;
    case 28:
      YGNodeStyleSetGap(x, YGGutterAll, length(r, 6));
      break;
    case 29:
      YGNodeStyleSetAlignContent(x, static_cast<YGAlign>(pick(r, 9)));
      break;
  }
}

struct Result {
  std::uint64_t hash = 0;
  bool nonFinite = false;
  bool throws = false;
};

void add(Result& result, float value) {
  if (!std::isfinite(value)) {
    result.nonFinite = true;
  }
  if (value == 0) {
    value = 0;
  }
  std::uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  result.hash = (result.hash ^ bits) * 1099511628211ull;
}

void hashTree(YGNodeRef node, Result& result) {
  for (auto get :
       {YGNodeLayoutGetLeft,
        YGNodeLayoutGetTop,
        YGNodeLayoutGetWidth,
        YGNodeLayoutGetHeight,
        YGNodeLayoutGetRight,
        YGNodeLayoutGetBottom}) {
    add(result, get(node));
  }
  for (int edge = 0; edge < 4; edge++) {
    add(result, YGNodeLayoutGetMargin(node, static_cast<YGEdge>(edge)));
    add(result, YGNodeLayoutGetPadding(node, static_cast<YGEdge>(edge)));
  }
  for (std::size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    hashTree(YGNodeGetChild(node, i), result);
  }
}

// The results of the history of a seed. With `only` at 0 or more, only that
// layout runs, on nodes that were never laid out before
std::array<Result, 8> run(int seed, long errata, bool grid, int only) {
  std::array<Result, 8> results{};
  Random r(seed * 7 + 3);
  YGConfigRef config = YGConfigNew();
  if (errata >= 0) {
    YGConfigSetErrata(config, static_cast<YGErrata>(errata));
  }
  if (pick(r, 2)) {
    YGConfigSetUseWebDefaults(config, true);
  }
  if (pick(r, 2)) {
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureWebFlexBasis, true);
  }
  if (grid) {
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureGridLanes, true);
  }
  static constexpr std::array<float, 4> kScales = {0, 1, 2, 1.5f};
  YGConfigSetPointScaleFactor(config, kScales[pick(r, 4)]);

  const int size = 3 + pick(r, 7);
  std::vector<YGNodeRef> nodes;
  std::vector<int> depth;
  for (int i = 0; i < size; i++) {
    YGNodeRef node = YGNodeNewWithConfig(config);
    int parent = -1;
    if (i) {
      do {
        parent = pick(r, i);
      } while (YGNodeHasMeasureFunc(nodes[parent]) || depth[parent] > 4);
    }
    if (i && pick(r, 3) == 0) {
      YGNodeSetContext(
          node,
          reinterpret_cast<void*>(
              static_cast<std::uintptr_t>(1 + pick(r, 14))));
      YGNodeSetMeasureFunc(node, measureText);
    }
    if (grid && !YGNodeHasMeasureFunc(node) && pick(r, 2)) {
      YGNodeStyleSetDisplay(
          node, pick(r, 2) ? YGDisplayGrid : YGDisplayGridLanes);
    }
    for (int j = 1 + pick(r, 5); j > 0; j--) {
      style(r, node, grid);
    }
    if (parent >= 0) {
      YGNodeInsertChild(
          nodes[parent], node, YGNodeGetChildCount(nodes[parent]));
    }
    nodes.push_back(node);
    depth.push_back(parent < 0 ? 0 : depth[parent] + 1);
  }

  const float width0 = 60 + length(r, 200);
  const float height0 = 60 + length(r, 200);
  float width = pick(r, 4) ? width0 : NAN;
  float height = pick(r, 2) ? height0 : NAN;
  static constexpr std::array<float, 4> kWidthSteps = {0.3f, -0.3f, 0.00005f, -7};
  static constexpr std::array<float, 4> kHeightSteps = {0.3f, -0.3f, 0.00005f, 9};
  for (int step = 0; step < 8; step++) {
    if (step) {
      switch (pick(r, 6)) {
        case 0:
          width = std::isnan(width) ? width0 : NAN;
          break;
        case 1:
          height = std::isnan(height) ? height0 : NAN;
          break;
        case 2:
          width = std::isnan(width) ? width0 : width + kWidthSteps[pick(r, 4)];
          break;
        case 3:
          height = std::isnan(height) ? height0
                                      : height + kHeightSteps[pick(r, 4)];
          break;
        default: {
          const int i = pick(r, size);
          style(r, nodes[i], grid);
        }
      }
    }
    if (only >= 0 && step != only) {
      continue;
    }
    Result& result = results[step];
    result.hash = 1469598103934665603ull;
    try {
      YGNodeCalculateLayout(nodes[0], width, height, YGDirectionLTR);
    } catch (const std::exception&) {
      result.throws = true;
    }
    hashTree(nodes[0], result);
    if (result.throws) {
      break;
    }
  }
  YGNodeFreeRecursive(nodes[0]);
  YGConfigFree(config);
  return results;
}

} // namespace

int main(int argc, char** argv) {
  if (argc != 5) {
    std::fprintf(stderr, "usage: histories <first> <seeds> <errata> <grid>\n");
    return 2;
  }
  const int first = std::atoi(argv[1]);
  const int count = std::atoi(argv[2]);
  const long errata = std::strtol(argv[3], nullptr, 0);
  const bool grid = std::atoi(argv[4]) != 0;

  for (int seed = first; seed < first + count; seed++) {
    const auto live = run(seed, errata, grid, -1);
    int differs = -1;
    bool nonFinite = false;
    bool throws = false;
    for (int step = 0; step < 8; step++) {
      const auto fresh = run(seed, errata, grid, step);
      const Result& a = live[step];
      const Result& b = fresh[step];
      nonFinite = nonFinite || a.nonFinite;
      throws = throws || a.throws || b.throws;
      if (differs < 0 && (a.hash != b.hash || a.throws != b.throws)) {
        differs = step;
      }
      if (a.throws) {
        break;
      }
    }
    std::printf("%d %d %d %d\n", seed, differs, nonFinite, throws);
    std::fflush(stdout);
  }
  return 0;
}
