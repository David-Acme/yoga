/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <array>
#include <cstdint>

#include <yoga/YGNodeDepth.h>
#include <yoga/enums/Direction.h>
#include <yoga/style/StyleLength.h>
#include <yoga/style/StyleSizeLength.h>

namespace facebook::yoga {

// The depth style of a node. Edges are indexed by YGDepthEdge.
struct DepthStyle {
  StyleSizeLength depth{StyleSizeLength::ofAuto()};
  StyleSizeLength minDepth{};
  StyleSizeLength maxDepth{};
  std::array<StyleLength, 2> padding{};
  std::array<StyleLength, 2> position{};
  YGDepthAlign alignItems{YGDepthAlignBack};
  YGDepthAlign alignSelf{YGDepthAlignAuto};

  bool operator==(const DepthStyle&) const = default;
};

// The results of the depth passes. z is the distance from the parent's back
// face to the node's back face.
struct DepthLayout {
  float depth{0.0f};
  float z{0.0f};
  // What the children are placed within, resolved by the same layout
  float paddingBack{0.0f};
  float paddingFront{0.0f};
  YGDepthAlign alignItems{YGDepthAlignBack};
};

// What a node with a 3D measure function keeps
struct DepthLeaf {
  // Null on every other node
  YGMeasureFunc3D measure{nullptr};
  // The depth of the content box that the pass before the 2D layout offered,
  // which the measurements of the 2D layout read. 0 when undefined.
  float offered{0.0f};
  YGMeasureMode offeredMode{YGMeasureModeUndefined};
  // The depth measured after a 2D layout, with what it was measured for. The
  // node being marked dirty drops it.
  bool isMeasured{false};
  Direction direction{Direction::Inherit};
  uint32_t configVersion{0};
  float width{0.0f};
  float height{0.0f};
  float depth{0.0f};
};

// A node has one when it or a node below it has had a depth style or a 3D
// measure function set, so that the depth passes of a layout find such nodes
// without visiting the others, and allocate nothing.
struct NodeDepth {
  DepthStyle style;
  DepthLayout layout;
  // The depth the content gives the node, kept from one depth pass to the next
  float contentDepth{0.0f};
  DepthLeaf leaf;
};

} // namespace facebook::yoga
