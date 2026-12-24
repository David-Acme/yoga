/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/enums/PhysicalEdge.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <array>

namespace facebook::yoga {

struct GridLines;

// The part of the padding box of a containing block that is the containing
// block of one child, as distances from its four edges, indexed by PhysicalEdge
struct AbsoluteArea {
  std::array<float, 4> insets{};

  float at(PhysicalEdge edge) const {
    return insets[static_cast<size_t>(edge)];
  }
};

void layoutAbsoluteChild(
    const yoga::Node* containingNode,
    const yoga::Node* node,
    yoga::Node* child,
    float containingBlockWidth,
    float containingBlockHeight,
    SizingMode widthMode,
    Direction direction,
    LayoutData& layoutMarkerData,
    uint32_t depth,
    uint32_t generationCount,
    const AbsoluteArea* area = nullptr);

enum class AbsoluteDescendants : uint8_t {
  // And the node searched would be told of a new one
  None,
  Unchanged,
  HaveNewLayout,
};

AbsoluteDescendants layoutAbsoluteDescendants(
    yoga::Node* containingNode,
    yoga::Node* currentNode,
    SizingMode widthSizingMode,
    Direction currentNodeDirection,
    LayoutData& layoutMarkerData,
    uint32_t currentDepth,
    uint32_t generationCount,
    float currentNodeMainOffsetFromContainingBlock,
    float currentNodeCrossOffsetFromContainingBlock,
    float containingNodeAvailableInnerWidth,
    float containingNodeAvailableInnerHeight,
    const GridLines* gridLines = nullptr);

} // namespace facebook::yoga
