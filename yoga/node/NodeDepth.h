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

// A node has one when it or a node below it has had a depth style set, so that
// the depth passes of a layout find such nodes without visiting the others, and
// allocate nothing.
struct NodeDepth {
  DepthStyle style;
};

} // namespace facebook::yoga
