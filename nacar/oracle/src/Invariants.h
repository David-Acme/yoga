/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "nacar/oracle/src/Layout.h"

namespace nacar::oracle {

/**
 * Pixel-grid tolerance of the public-position rule: for a checked node, its
 * absolute left and top edges times its own point scale must lie within this
 * distance of an integer.
 */
inline constexpr double GRID_TOLERANCE = 1e-3;

/**
 * Result of the public-position rule for one node. `chain` is the node first,
 * then its ancestors in model order up to the root; each ancestor's position
 * comes from that chain, not from YGNodeGetParent, because a clone's shared
 * child reports the original tree as its owner.
 *
 * The rule: a node whose own config has a non-zero point scale and whose
 * NodeType is not Text must have an absolute left edge and an absolute top edge
 * (each the sum of YGNodeLayoutGetLeft or Top over the chain) such that
 * edge * scale is within GRID_TOLERANCE of an integer. Other nodes pass. Right
 * and bottom edges are not checked here: they follow from the width and height.
 */
struct GridCheck {
  bool violated = false;
  /** Scales of the node and its parent, for clustering. */
  std::string shape;
  std::string detail;
};

inline std::string scaleText(float scale) {
  std::ostringstream text;
  text << scale;
  return text.str();
}

inline GridCheck gridCheck(const std::vector<YGNodeConstRef>& chain) {
  GridCheck result;
  if (chain.empty()) {
    return result;
  }
  const auto node = const_cast<YGNodeRef>(chain.front());
  const auto scale = YGConfigGetPointScaleFactor(YGNodeGetConfig(node));
  const auto parentScale = chain.size() > 1
      ? scaleText(YGConfigGetPointScaleFactor(
            YGNodeGetConfig(const_cast<YGNodeRef>(chain[1]))))
      : std::string{"none"};
  result.shape = "own=" + scaleText(scale) + " parent=" + parentScale;
  if (scale == 0.0F || YGNodeGetNodeType(chain.front()) == YGNodeTypeText) {
    return result;
  }
  double left = 0.0;
  double top = 0.0;
  for (const auto current : chain) {
    left += static_cast<double>(YGNodeLayoutGetLeft(current));
    top += static_cast<double>(YGNodeLayoutGetTop(current));
  }
  if (!std::isfinite(left) || !std::isfinite(top)) {
    return result;
  }
  const auto pixels = static_cast<double>(scale);
  const std::pair<const char*, double> edges[] = {{"left", left}, {"top", top}};
  for (const auto& [name, edge] : edges) {
    const double scaled = edge * pixels;
    if (std::fabs(scaled - std::round(scaled)) > GRID_TOLERANCE) {
      result.violated = true;
      result.detail = std::string{name} + "=" + std::to_string(edge) +
          " times scale " + scaleText(scale) + " = " + std::to_string(scaled);
      return result;
    }
  }
  return result;
}

/** Layout fields and dirty flags of a set of nodes, taken at one moment. */
struct NodeSnapshot {
  std::vector<LayoutValues> layouts;
  std::vector<bool> dirty;
};

inline NodeSnapshot snapshotOf(const std::vector<YGNodeConstRef>& nodes) {
  NodeSnapshot snapshot;
  for (const auto node : nodes) {
    snapshot.layouts.push_back(readLayout(node));
    snapshot.dirty.push_back(YGNodeIsDirty(node));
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
