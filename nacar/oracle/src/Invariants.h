/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <yoga/numeric/Comparison.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "nacar/oracle/src/Layout.h"

namespace nacar::oracle {

/**
 * Tolerance of the public-position rule, in points: a public edge or size must
 * match its expected value within this distance.
 */
inline constexpr double GRID_TOLERANCE = 1e-3;

/** YGErrataPixelGridRoundingFeedsLayout, written out so that the oracle builds
 * on a Yoga without it. */
inline constexpr std::uint32_t ROUNDING_FEEDS_LAYOUT = 1U << 16;

// The three ways Yoga snaps to the pixel grid of `scale`. Whether a value is a
// whole or a half pixel is Yoga's own inexactEquals, so both use one tolerance.

/** The fraction of a pixel above the grid line below `scaled`. */
inline double pixelFraction(double scaled) {
  return scaled - std::floor(scaled);
}

/** Rounds to the grid, halves up. */
inline double roundToGrid(double value, double scale) {
  using facebook::yoga::inexactEquals;
  const auto scaled = value * scale;
  const auto fraction = pixelFraction(scaled);
  const bool up = !inexactEquals(fraction, 0.0) &&
      (inexactEquals(fraction, 1.0) || fraction > 0.5 ||
       inexactEquals(fraction, 0.5));
  return (std::floor(scaled) + (up ? 1.0 : 0.0)) / scale;
}

/** Floors to the grid; a value on a grid line stays on it. */
inline double floorToGrid(double value, double scale) {
  const auto scaled = value * scale;
  const bool up = facebook::yoga::inexactEquals(pixelFraction(scaled), 1.0);
  return (std::floor(scaled) + (up ? 1.0 : 0.0)) / scale;
}

/** Ceils to the grid; a value on a grid line stays on it. */
inline double ceilToGrid(double value, double scale) {
  const auto scaled = value * scale;
  const bool up = !facebook::yoga::inexactEquals(pixelFraction(scaled), 0.0);
  return (std::floor(scaled) + (up ? 1.0 : 0.0)) / scale;
}

/** How the public-position rule treats a node, by its own config and type. */
enum class GridKind { Unrounded, Text, Scaled };

/**
 * One axis of a node. The public edges are sums of YGNodeLayoutGetLeft or Top
 * over the node's chain; the unrounded ones are the same sums over the
 * reference chain.
 */
struct Axis {
  std::string name;
  double edge = 0.0;
  double parentEdge = 0.0;
  double size = 0.0;
  double unroundedEdge = 0.0;
  double unroundedParentEdge = 0.0;
  double unroundedSize = 0.0;
};

/**
 * Result of the public-position rule for one node. `chain` is the node first,
 * then its ancestors in model order up to the root. `reference` holds the same
 * nodes in an unrounded tree whose configs all have point scale 0, so its
 * edges are the unrounded absolute edges.
 *
 * The rule covers every node with a box, by its own point scale s and type:
 * - s = 0: the public relative position and size equal the unrounded ones.
 * - Text: the public left (and top) equals the parent's public edge plus the
 *   unrounded relative position floored to the grid of s. The public width
 *   (and height) is the unrounded one if it is a whole number of pixels, or the
 *   float nearest to one, else the right edge rounded up minus the left edge
 *   rounded down.
 * - otherwise: the public left (and top) equals the unrounded edge rounded to
 *   the grid of s, and the public right (and bottom) equals the unrounded right
 *   (bottom) edge rounded to that grid.
 *
 * A node inside display: none, or with display: contents below the root, has
 * no box. A root with ROUNDING_FEEDS_LAYOUT asks for another pass.
 */
struct GridCheck {
  bool violated = false;
  /** Node kind and scales of the node and its parent, for clustering. */
  std::string shape;
  std::string detail;
};

inline std::string scaleText(float scale) {
  std::ostringstream text;
  text << scale;
  return text.str();
}

inline GridKind gridKindOf(YGNodeConstRef node) {
  if (YGConfigGetPointScaleFactor(
          YGNodeGetConfig(const_cast<YGNodeRef>(node))) == 0.0F) {
    return GridKind::Unrounded;
  }
  return YGNodeGetNodeType(node) == YGNodeTypeText ? GridKind::Text
                                                   : GridKind::Scaled;
}

inline std::string kindText(GridKind kind) {
  switch (kind) {
    case GridKind::Unrounded:
      return "unrounded";
    case GridKind::Text:
      return "text";
    case GridKind::Scaled:
      return "scaled";
  }
  return "";
}

inline double sumAlong(
    const std::vector<YGNodeConstRef>& chain,
    float (*position)(YGNodeConstRef),
    std::size_t from) {
  double sum = 0.0;
  for (auto index = from; index < chain.size(); ++index) {
    sum += static_cast<double>(position(chain[index]));
  }
  return sum;
}

inline Axis axisOf(
    const char* name,
    const std::vector<YGNodeConstRef>& chain,
    const std::vector<YGNodeConstRef>& reference,
    float (*position)(YGNodeConstRef),
    float (*size)(YGNodeConstRef)) {
  return Axis{
      .name = name,
      .edge = sumAlong(chain, position, 0),
      .parentEdge = sumAlong(chain, position, 1),
      .size = static_cast<double>(size(chain.front())),
      .unroundedEdge = sumAlong(reference, position, 0),
      .unroundedParentEdge = sumAlong(reference, position, 1),
      .unroundedSize = static_cast<double>(size(reference.front())),
  };
}

inline std::string
edgeProblem(const std::string& what, double actual, double expected) {
  if (std::fabs(actual - expected) <= GRID_TOLERANCE) {
    return {};
  }
  return what + " public " + std::to_string(actual) + " expected " +
      std::to_string(expected);
}

/** The first way `axis` breaks the rule; empty when it holds or is not finite.
 */
inline std::string axisProblem(const Axis& axis, double scale, GridKind kind) {
  const double values[] = {
      axis.edge,
      axis.parentEdge,
      axis.size,
      axis.unroundedEdge,
      axis.unroundedParentEdge,
      axis.unroundedSize};
  for (const auto value : values) {
    if (!std::isfinite(value)) {
      return {};
    }
  }
  const auto relative = axis.unroundedEdge - axis.unroundedParentEdge;
  if (kind == GridKind::Unrounded) {
    const auto start =
        edgeProblem(axis.name, axis.edge, axis.parentEdge + relative);
    return !start.empty()
        ? start
        : edgeProblem(axis.name + " size", axis.size, axis.unroundedSize);
  }
  if (kind == GridKind::Text) {
    const auto start = edgeProblem(
        axis.name, axis.edge, axis.parentEdge + floorToGrid(relative, scale));
    if (!start.empty()) {
      return start;
    }
    const auto pixels = axis.unroundedSize * scale;
    const auto whole = std::round(pixels) / scale;
    const auto size =
        facebook::yoga::inexactEquals(std::round(pixels), pixels) ||
            static_cast<float>(whole) == static_cast<float>(axis.unroundedSize)
        ? whole
        : ceilToGrid(axis.unroundedEdge + axis.unroundedSize, scale) -
            floorToGrid(axis.unroundedEdge, scale);
    return edgeProblem(axis.name + " size", axis.size, size);
  }
  const auto start =
      edgeProblem(axis.name, axis.edge, roundToGrid(axis.unroundedEdge, scale));
  if (!start.empty()) {
    return start;
  }
  return edgeProblem(
      axis.name + " end",
      axis.edge + axis.size,
      roundToGrid(axis.unroundedEdge + axis.unroundedSize, scale));
}

/** Whether the rule says nothing about the first node of the chain. */
inline bool isOutsideGridRule(const std::vector<YGNodeConstRef>& chain) {
  const auto rootErrata = static_cast<std::uint32_t>(
      YGConfigGetErrata(YGNodeGetConfig(const_cast<YGNodeRef>(chain.back()))));
  return (rootErrata & ROUNDING_FEEDS_LAYOUT) != 0 ||
      (chain.size() > 1 &&
       YGNodeStyleGetDisplay(chain.front()) == YGDisplayContents) ||
      std::any_of(chain.begin(), chain.end(), [](YGNodeConstRef node) {
           return YGNodeStyleGetDisplay(node) == YGDisplayNone;
         });
}

inline GridCheck gridCheck(
    const std::vector<YGNodeConstRef>& chain,
    const std::vector<YGNodeConstRef>& reference) {
  GridCheck result;
  if (chain.empty() || chain.size() != reference.size() ||
      isOutsideGridRule(chain)) {
    return result;
  }
  const auto node = const_cast<YGNodeRef>(chain.front());
  const auto scale = YGConfigGetPointScaleFactor(YGNodeGetConfig(node));
  const auto parentScale = chain.size() > 1
      ? scaleText(YGConfigGetPointScaleFactor(
            YGNodeGetConfig(const_cast<YGNodeRef>(chain[1]))))
      : std::string{"none"};
  const auto kind = gridKindOf(chain.front());
  result.shape =
      kindText(kind) + " own=" + scaleText(scale) + " parent=" + parentScale;
  const auto pixels = static_cast<double>(scale);
  const Axis axes[] = {
      axisOf(
          "left", chain, reference, YGNodeLayoutGetLeft, YGNodeLayoutGetWidth),
      axisOf(
          "top", chain, reference, YGNodeLayoutGetTop, YGNodeLayoutGetHeight)};
  for (const auto& axis : axes) {
    result.detail = axisProblem(axis, pixels, kind);
    if (!result.detail.empty()) {
      result.violated = true;
      return result;
    }
  }
  return result;
}

/** Layout fields and dirty flags of a set of nodes, taken at one moment. */
struct NodeSnapshot {
  std::vector<LayoutValues> layouts;
  std::vector<bool> dirty;
  std::vector<bool> overflows;
};

inline NodeSnapshot snapshotOf(const std::vector<YGNodeConstRef>& nodes) {
  NodeSnapshot snapshot;
  for (const auto node : nodes) {
    snapshot.layouts.push_back(readLayout(node));
    snapshot.dirty.push_back(YGNodeIsDirty(node));
    snapshot.overflows.push_back(YGNodeLayoutGetHadOverflow(node));
  }
  return snapshot;
}

/** The first difference from a snapshot. `found` is false when none. */
struct Difference {
  bool found = false;
  std::size_t node = 0;
  std::string what;
};

/** Bit-exact comparison of every layout field with the snapshot. */
inline Difference layoutDifference(
    const NodeSnapshot& snapshot,
    const std::vector<YGNodeConstRef>& nodes) {
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    const auto now = readLayout(nodes[index]);
    for (std::size_t field = 0; field < LAYOUT_FIELD_COUNT; ++field) {
      if (bitsOf(now[field]) != bitsOf(snapshot.layouts[index][field])) {
        return Difference{
            .found = true, .node = index, .what = LAYOUT_FIELD_NAMES[field]};
      }
    }
  }
  return {};
}

/** Dirty flags compared with the snapshot. */
inline Difference dirtyDifference(
    const NodeSnapshot& snapshot,
    const std::vector<YGNodeConstRef>& nodes) {
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    if (YGNodeIsDirty(nodes[index]) != snapshot.dirty[index]) {
      return Difference{.found = true, .node = index, .what = "dirty"};
    }
  }
  return {};
}

} // namespace nacar::oracle
