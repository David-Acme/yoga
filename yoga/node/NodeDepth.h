/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <array>

#include <yoga/YGNodeDepth.h>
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

// A node has one when it or a node below it has had a depth style set, so that
// the depth passes of a layout find such nodes without visiting the others, and
// allocate nothing.
struct NodeDepth {
  DepthStyle style;
  DepthLayout layout;
  // The depth the content gives the node, kept from one depth pass to the next
  float contentDepth{0.0f};
};

} // namespace facebook::yoga
