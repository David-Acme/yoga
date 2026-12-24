/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#if NACAR_ORACLE_HAS_DEPTH_LEAVES
#include <yoga/node/Node.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Random.h"

/** The depth axis of a run with RunOptions::depth. Its styles and 3D measure
 * functions are edited from each step's entropy, apart from the planner, so the
 * 2D edits of a seed are those of a run without them; the fresh tree copies the
 * live depth styles and functions. */

namespace nacar::oracle {

inline constexpr std::uint64_t DEPTH_SALT = 0xD3B7'4A2F'9C15'86E1ULL;
inline constexpr std::uint64_t DEPTH_LEAF_SALT = 0x3A91'E6C4'07BD'52F9ULL;

/** A node's depth and z, as bits. */
using DepthValues = std::array<std::uint32_t, 2>;

#if NACAR_ORACLE_HAS_DEPTH

inline DepthValues readDepth(YGNodeConstRef node) {
  return {bitsOf(YGNodeLayoutGetDepth(node)), bitsOf(YGNodeLayoutGetZ(node))};
}

inline bool isFinite(const DepthValues& values) {
  return std::isfinite(std::bit_cast<float>(values[0])) &&
      std::isfinite(std::bit_cast<float>(values[1]));
}

/** The depth available around the root in the layout of a step. */
inline float availableDepth(std::uint64_t entropy) {
  Random random{~entropy ^ DEPTH_SALT};
  return random.below(3) == 0 ? YGUndefined
                              : static_cast<float>(random.below(200));
}

inline void layoutWithDepth(
    YGNodeRef root,
    float width,
    float height,
    YGDirection direction,
    std::uint64_t entropy) {
  YGNodeCalculateLayout3D(
      root, width, height, availableDepth(entropy), direction);
}

/** One to four random depth styles on random nodes of `nodes`. */
inline void editDepth(
    std::uint64_t entropy,
    const std::vector<YGNodeRef>& nodes) {
  if (nodes.empty()) {
    return;
  }
  Random random{entropy ^ DEPTH_SALT};
  const auto length = [&random] {
    return static_cast<float>(random.below(240)) / 4.0F - 4.0F;
  };
  for (auto count = random.below(4) + 1; count > 0; --count) {
    const auto node =
        nodes[random.below(static_cast<std::uint32_t>(nodes.size()))];
    const auto edge = random.below(2) == 0 ? YGDepthEdgeBack : YGDepthEdgeFront;
    const auto percent = static_cast<float>(25 * random.below(6));
    const auto align = static_cast<YGDepthAlign>(random.below(5));
    switch (random.below(14)) {
      case 0:
        YGNodeStyleSetDepth(node, length());
        break;
      case 1:
        YGNodeStyleSetDepthPercent(node, percent);
        break;
      case 2:
        YGNodeStyleSetDepthAuto(node);
        break;
      case 3:
        YGNodeStyleSetMinDepth(node, length());
        break;
      case 4:
        YGNodeStyleSetMinDepthPercent(node, percent);
        break;
      case 5:
        YGNodeStyleSetMaxDepth(node, length());
        break;
      case 6:
        YGNodeStyleSetMaxDepthPercent(node, percent);
        break;
      case 7:
        YGNodeStyleSetDepthPadding(node, edge, length() / 4.0F);
        break;
      case 8:
        YGNodeStyleSetDepthPaddingPercent(node, edge, percent / 5.0F);
        break;
      case 9:
        YGNodeStyleSetDepthPosition(node, edge, length() / 2.0F);
        break;
      case 10:
        YGNodeStyleSetDepthPositionPercent(node, edge, percent);
        break;
      case 11:
        YGNodeStyleSetDepthPosition(node, edge, YGUndefined);
        break;
      case 12:
        YGNodeStyleSetDepthAlignItems(node, align);
        break;
      default:
        YGNodeStyleSetDepthAlignSelf(node, align);
        break;
    }
  }
}

#if NACAR_ORACLE_HAS_DEPTH_LEAVES

/** A model of the leaf's parameters, which shrinks as a whole to the depth it
 * is offered. Its depth also shrinks with a box narrower than it. */
inline YGSize3D solidSize(
    const LeafParams& leaf,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  const float sum = leaf.width * 3.0F + leaf.height;
  const float natural =
      std::isfinite(sum) ? std::fabs(std::fmod(sum, 160.0F)) : 0.0F;
  const float scale = depthMode != YGMeasureModeUndefined && natural > 0
      ? std::min(1.0F, depth / natural)
      : 1.0F;
  const LeafParams scaled{
      .width = leaf.width * scale, .height = leaf.height * scale};
  const YGSize size =
      measureParams(scaled, width, widthMode, height, heightMode);
  const float crop = scaled.width > 0
      ? std::clamp(size.width / scaled.width, 0.0F, 1.0F)
      : 1.0F;
  return {
      .width = size.width,
      .height = size.height,
      .depth =
          depthMode == YGMeasureModeExactly ? depth : natural * scale * crop};
}

inline YGSize3D measureSolid(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  return solidSize(
      *static_cast<const LeafParams*>(YGNodeGetContext(node)),
      width,
      widthMode,
      height,
      heightMode,
      depth,
      depthMode);
}

/** The control of measureSolid: the depth offered changes none of its sizes. */
inline YGSize3D measureSolidBlind(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float /*depth*/,
    YGMeasureMode /*depthMode*/) {
  return solidSize(
      *static_cast<const LeafParams*>(YGNodeGetContext(node)),
      width,
      widthMode,
      height,
      heightMode,
      YGUndefined,
      YGMeasureModeUndefined);
}

/** The 3D measure function of a node, which the public API does not report. */
inline YGMeasureFunc3D measureFunc3DOf(YGNodeConstRef node) {
  const auto* record = facebook::yoga::resolveRef(node)->getDepth();
  return record == nullptr ? nullptr : record->leaf.measure;
}

/** Gives some measured nodes of `nodes` a 3D measure function, and now and then
 * one of them its 2D function back. The setters also make the node a text node,
 * which the planner does not know about, so the node type is put back. */
inline void editDepthLeaves(
    std::uint64_t entropy,
    const std::vector<YGNodeRef>& nodes,
    bool blind) {
  Random random{entropy ^ DEPTH_LEAF_SALT};
  for (const auto node : nodes) {
    if (!YGNodeHasMeasureFunc(node)) {
      continue;
    }
    const auto type = YGNodeGetNodeType(node);
    if (measureFunc3DOf(node) == nullptr) {
      if (random.below(3) == 0) {
        YGNodeSetMeasureFunc3D(node, blind ? measureSolidBlind : measureSolid);
      }
    } else if (random.below(32) == 0) {
      YGNodeSetMeasureFunc(node, measureLeaf);
      YGNodeMarkDirty(node);
    }
    YGNodeSetNodeType(node, type);
  }
}

#else

inline void editDepthLeaves(
    std::uint64_t /*entropy*/,
    const std::vector<YGNodeRef>& /*nodes*/,
    bool /*blind*/) {}

#endif

/** Gives `to`, a node with no depth style yet, the depth style of `from` and,
 * when it has one, its 3D measure function. */
inline void copyDepthStyle(YGNodeConstRef from, YGNodeRef to) {
  const auto set =
      [](YGValue value, auto&& points, auto&& percent, auto&& automatic) {
        if (value.unit == YGUnitPoint) {
          points(value.value);
        } else if (value.unit == YGUnitPercent) {
          percent(value.value);
        } else if (value.unit == YGUnitAuto) {
          automatic();
        }
      };
  const auto none = [] {};
  set(
      YGNodeStyleGetDepth(from),
      [to](float value) { YGNodeStyleSetDepth(to, value); },
      [to](float value) { YGNodeStyleSetDepthPercent(to, value); },
      [to] { YGNodeStyleSetDepthAuto(to); });
  // A depth set to NaN is undefined, not the default auto
  if (YGNodeStyleGetDepth(from).unit == YGUnitUndefined) {
    YGNodeStyleSetDepth(to, YGUndefined);
  }
  set(
      YGNodeStyleGetMinDepth(from),
      [to](float value) { YGNodeStyleSetMinDepth(to, value); },
      [to](float value) { YGNodeStyleSetMinDepthPercent(to, value); },
      none);
  set(
      YGNodeStyleGetMaxDepth(from),
      [to](float value) { YGNodeStyleSetMaxDepth(to, value); },
      [to](float value) { YGNodeStyleSetMaxDepthPercent(to, value); },
      none);
  for (const auto edge : {YGDepthEdgeBack, YGDepthEdgeFront}) {
    set(
        YGNodeStyleGetDepthPadding(from, edge),
        [to, edge](float value) {
          YGNodeStyleSetDepthPadding(to, edge, value);
        },
        [to, edge](float value) {
          YGNodeStyleSetDepthPaddingPercent(to, edge, value);
        },
        none);
    set(
        YGNodeStyleGetDepthPosition(from, edge),
        [to, edge](float value) {
          YGNodeStyleSetDepthPosition(to, edge, value);
        },
        [to, edge](float value) {
          YGNodeStyleSetDepthPositionPercent(to, edge, value);
        },
        [to, edge] { YGNodeStyleSetDepthPositionAuto(to, edge); });
  }
  YGNodeStyleSetDepthAlignItems(to, YGNodeStyleGetDepthAlignItems(from));
  YGNodeStyleSetDepthAlignSelf(to, YGNodeStyleGetDepthAlignSelf(from));
#if NACAR_ORACLE_HAS_DEPTH_LEAVES
  if (const auto measure = measureFunc3DOf(from)) {
    const auto type = YGNodeGetNodeType(to);
    YGNodeSetMeasureFunc3D(to, measure);
    YGNodeSetNodeType(to, type);
  }
#endif
}

#else

inline DepthValues readDepth(YGNodeConstRef /*node*/) {
  return {};
}

inline bool isFinite(const DepthValues& /*values*/) {
  return true;
}

inline void layoutWithDepth(
    YGNodeRef root,
    float width,
    float height,
    YGDirection direction,
    std::uint64_t /*entropy*/) {
  YGNodeCalculateLayout(root, width, height, direction);
}

inline void editDepth(
    std::uint64_t /*entropy*/,
    const std::vector<YGNodeRef>& /*nodes*/) {}

inline void editDepthLeaves(
    std::uint64_t /*entropy*/,
    const std::vector<YGNodeRef>& /*nodes*/,
    bool /*blind*/) {}

inline void copyDepthStyle(YGNodeConstRef /*from*/, YGNodeRef /*to*/) {}

#endif

} // namespace nacar::oracle
