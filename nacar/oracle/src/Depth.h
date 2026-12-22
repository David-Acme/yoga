/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Random.h"

/** The depth axis of a run with RunOptions::depth. Its styles are edited from
 * each step's entropy, apart from the planner, so the 2D edits of a seed are
 * those of a run without them; the fresh tree copies the live depth styles. */

namespace nacar::oracle {

inline constexpr std::uint64_t DEPTH_SALT = 0xD3B7'4A2F'9C15'86E1ULL;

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

/** Gives `to`, a node with no depth style yet, the depth style of `from`. */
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

inline void copyDepthStyle(YGNodeConstRef /*from*/, YGNodeRef /*to*/) {}

#endif

} // namespace nacar::oracle
