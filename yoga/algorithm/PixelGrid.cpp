/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/Yoga.h>

#include <yoga/algorithm/PixelGrid.h>
#include <yoga/numeric/Comparison.h>

#include <bit>
#include <cmath>
#include <cstdint>

namespace facebook::yoga {

namespace {

double roundValueToPixelGridDouble(
    const double value,
    const double pointScaleFactor,
    const bool forceCeil,
    const bool forceFloor) {
  double scaledValue = value * pointScaleFactor;
  // We want to calculate `fractional` such that `floor(scaledValue) =
  // scaledValue
  // - fractional`.
  //
  // `copysign(x - trunc(x), x)` is bit-identical to `fmod(x, 1.0)` for every
  // double (including -0.0, infinities and NaN) but avoids the libm `fmod`
  // loop, which is slow on some platforms (e.g. Android's bionic). This
  // function runs six times per node on every layout pass.
  double fractional =
      std::copysign(scaledValue - std::trunc(scaledValue), scaledValue);
  if (fractional < 0) {
    // This branch is for handling negative numbers for `value`.
    //
    // Regarding `floor` and `ceil`. Note that for a number x, `floor(x) <= x <=
    // ceil(x)` even for negative numbers. Here are a couple of examples:
    //   - x =  2.2: floor( 2.2) =  2, ceil( 2.2) =  3
    //   - x = -2.2: floor(-2.2) = -3, ceil(-2.2) = -2
    //
    // Regarding `fmodf`. For fractional negative numbers, `fmodf` returns a
    // negative number. For example, `fmodf(-2.2) = -0.2`. However, we want
    // `fractional` to be the number such that subtracting it from `value` will
    // give us `floor(value)`. In the case of negative numbers, adding 1 to
    // `fmodf(value)` gives us this. Let's continue the example from above:
    //   - fractional = fmodf(-2.2) = -0.2
    //   - Add 1 to the fraction: fractional2 = fractional + 1 = -0.2 + 1 = 0.8
    //   - Finding the `floor`: -2.2 - fractional2 = -2.2 - 0.8 = -3
    ++fractional;
  }
  if (yoga::inexactEquals(fractional, 0)) {
    // First we check if the value is already rounded
    scaledValue = scaledValue - fractional;
  } else if (yoga::inexactEquals(fractional, 1.0)) {
    scaledValue = scaledValue - fractional + 1.0;
  } else if (forceCeil) {
    // Next we check if we need to use forced rounding
    scaledValue = scaledValue - fractional + 1.0;
  } else if (forceFloor) {
    scaledValue = scaledValue - fractional;
  } else {
    // Finally we just round the value
    scaledValue = scaledValue - fractional +
        (!std::isnan(fractional) &&
                 (fractional > 0.5 || yoga::inexactEquals(fractional, 0.5))
             ? 1.0
             : 0.0);
  }
  return (std::isnan(scaledValue) || std::isnan(pointScaleFactor))
      ? YGUndefined
      : scaledValue / pointScaleFactor;
}

// The public layout a node rounds to, and the edges its children round from.
struct NodeRounding {
  // Unrounded absolute leading edges.
  double absoluteLeft;
  double absoluteTop;
  // Public absolute leading edges. Children's public positions are relative to
  // them, so each is the edge that the node's public position implies: an
  // unscaled node keeps its unrounded edge, a text node its parent's edge plus
  // its floored position.
  double publicLeft;
  double publicTop;
  float left;
  float top;
  float width;
  float height;
};

NodeRounding computeNodeRounding(
    const yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop,
    const double roundedAbsoluteLeft,
    const double roundedAbsoluteTop) {
  const auto pointScaleFactor =
      static_cast<double>(node->getConfig()->getPointScaleFactor());

  const double nodeLeft =
      node->getLayout().unroundedPosition(PhysicalEdge::Left);
  const double nodeTop = node->getLayout().unroundedPosition(PhysicalEdge::Top);

  const double nodeWidth =
      node->getLayout().unroundedDimension(Dimension::Width);
  const double nodeHeight =
      node->getLayout().unroundedDimension(Dimension::Height);

  const double absoluteNodeLeft = absoluteLeft + nodeLeft;
  const double absoluteNodeTop = absoluteTop + nodeTop;

  const double absoluteNodeRight = absoluteNodeLeft + nodeWidth;
  const double absoluteNodeBottom = absoluteNodeTop + nodeHeight;

  // An unscaled node keeps the unrounded values that layout wrote.
  NodeRounding rounding{
      .absoluteLeft = absoluteNodeLeft,
      .absoluteTop = absoluteNodeTop,
      .publicLeft = roundedAbsoluteLeft + nodeLeft,
      .publicTop = roundedAbsoluteTop + nodeTop,
      .left = node->getLayout().position(PhysicalEdge::Left),
      .top = node->getLayout().position(PhysicalEdge::Top),
      .width = node->getLayout().dimension(Dimension::Width),
      .height = node->getLayout().dimension(Dimension::Height)};

  // A display: contents node has no box to round, so it passes its parent's
  // public edge on to its children.
  if (pointScaleFactor != 0.0 &&
      (node->style().display() != Display::Contents ||
       node->getOwner() == nullptr)) {
    // If a node has a custom measure function we never want to round down its
    // size as this could lead to unwanted text truncation.
    const bool textRounding = node->getNodeType() == NodeType::Text;

    if (textRounding) {
      // A text node keeps its floored relative position, which stays put across
      // relayouts.
      rounding.left = static_cast<float>(
          roundValueToPixelGrid(nodeLeft, pointScaleFactor, false, true));
      rounding.top = static_cast<float>(
          roundValueToPixelGrid(nodeTop, pointScaleFactor, false, true));
      rounding.publicLeft = roundedAbsoluteLeft + rounding.left;
      rounding.publicTop = roundedAbsoluteTop + rounding.top;

      // We multiply dimension by scale factor and if the result is close to the
      // whole number, we don't have any fraction To verify if the result is
      // close to whole number we want to check both floor and ceil numbers

      const double scaledNodeWidth = nodeWidth * pointScaleFactor;
      const bool hasFractionalWidth =
          !yoga::inexactEquals(round(scaledNodeWidth), scaledNodeWidth);

      const double scaledNodeHeight = nodeHeight * pointScaleFactor;
      const bool hasFractionalHeight =
          !yoga::inexactEquals(round(scaledNodeHeight), scaledNodeHeight);

      rounding.width = !hasFractionalWidth
          ? static_cast<float>(round(scaledNodeWidth) / pointScaleFactor)
          : static_cast<float>(
                roundValueToPixelGridDouble(
                    absoluteNodeRight, pointScaleFactor, true, false) -
                roundValueToPixelGridDouble(
                    absoluteNodeLeft, pointScaleFactor, false, true));

      rounding.height = !hasFractionalHeight
          ? static_cast<float>(round(scaledNodeHeight) / pointScaleFactor)
          : static_cast<float>(
                roundValueToPixelGridDouble(
                    absoluteNodeBottom, pointScaleFactor, true, false) -
                roundValueToPixelGridDouble(
                    absoluteNodeTop, pointScaleFactor, false, true));
    } else {
      // A node's size runs between its rounded absolute edges, and its position
      // is its rounded leading edge relative to its parent's, so a child that
      // shares an edge with its parent keeps sharing it once rounded.
      const double roundedNodeLeft = roundValueToPixelGridDouble(
          absoluteNodeLeft, pointScaleFactor, false, false);
      const double roundedNodeTop = roundValueToPixelGridDouble(
          absoluteNodeTop, pointScaleFactor, false, false);
      const double roundedNodeRight = roundValueToPixelGridDouble(
          absoluteNodeRight, pointScaleFactor, false, false);
      const double roundedNodeBottom = roundValueToPixelGridDouble(
          absoluteNodeBottom, pointScaleFactor, false, false);
      rounding.publicLeft = roundedNodeLeft;
      rounding.publicTop = roundedNodeTop;
      rounding.left = static_cast<float>(roundedNodeLeft - roundedAbsoluteLeft);
      rounding.top = static_cast<float>(roundedNodeTop - roundedAbsoluteTop);
      rounding.width = static_cast<float>(roundedNodeRight - roundedNodeLeft);
      rounding.height = static_cast<float>(roundedNodeBottom - roundedNodeTop);
    }
  }

  return rounding;
}

bool isSameValue(const float a, const float b) {
  return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}

// Whether rounding would change a public value of the node or of a node below
// it.
bool changesRounding(
    const yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop,
    const double roundedAbsoluteLeft,
    const double roundedAbsoluteTop) {
  const auto rounding = computeNodeRounding(
      node, absoluteLeft, absoluteTop, roundedAbsoluteLeft, roundedAbsoluteTop);
  const auto& layout = node->getLayout();
  if (!isSameValue(rounding.left, layout.position(PhysicalEdge::Left)) ||
      !isSameValue(rounding.top, layout.position(PhysicalEdge::Top)) ||
      !isSameValue(rounding.width, layout.dimension(Dimension::Width)) ||
      !isSameValue(rounding.height, layout.dimension(Dimension::Height))) {
    return true;
  }
  for (const yoga::Node* child : node->getChildren()) {
    if (child->style().display() != Display::None &&
        changesRounding(
            child,
            rounding.absoluteLeft,
            rounding.absoluteTop,
            rounding.publicLeft,
            rounding.publicTop)) {
      return true;
    }
  }
  return false;
}

template <bool withSubtree>
void roundLayoutResults(
    yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop,
    const double roundedAbsoluteLeft,
    const double roundedAbsoluteTop) {
  const auto rounding = computeNodeRounding(
      node, absoluteLeft, absoluteTop, roundedAbsoluteLeft, roundedAbsoluteTop);
  auto& layout = node->getLayout();
  layout.setRoundedPosition(rounding.left, PhysicalEdge::Left);
  layout.setRoundedPosition(rounding.top, PhysicalEdge::Top);
  layout.setRoundedDimension(Dimension::Width, rounding.width);
  layout.setRoundedDimension(Dimension::Height, rounding.height);

  if constexpr (withSubtree) {
    for (size_t i = 0; i < node->getChildCount(); i++) {
      yoga::Node* child = node->getChild(i);
      // A display: none subtree is zeroed out and stays so.
      if (child->style().display() == Display::None) {
        continue;
      }
      if (child->getOwner() != node) {
        // The subtree is shared with another tree, which must not change.
        // Clone it only if its rounding differs here.
        if (!changesRounding(
                child,
                rounding.absoluteLeft,
                rounding.absoluteTop,
                rounding.publicLeft,
                rounding.publicTop)) {
          continue;
        }
        node->cloneChildIfNeeded(i);
        child = node->getChild(i);
        child->setHasNewLayout(true);
        node->setHasNewLayout(true);
      }
      roundLayoutResults<true>(
          child,
          rounding.absoluteLeft,
          rounding.absoluteTop,
          rounding.publicLeft,
          rounding.publicTop);
    }
  }
}

// The pass as it was before the fix: it reads the layout the previous pass
// rounded, so a cached subtree keeps the pixel relation of its old position.
// Kept for configs that set Errata::PixelGridRoundingFeedsLayout.
template <bool withSubtree>
void roundLayoutResultsLegacy(
    yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop) {
  const auto pointScaleFactor =
      static_cast<double>(node->getConfig()->getPointScaleFactor());

  const double nodeLeft = node->getLayout().position(PhysicalEdge::Left);
  const double nodeTop = node->getLayout().position(PhysicalEdge::Top);

  const double nodeWidth = node->getLayout().dimension(Dimension::Width);
  const double nodeHeight = node->getLayout().dimension(Dimension::Height);

  const double absoluteNodeLeft = absoluteLeft + nodeLeft;
  const double absoluteNodeTop = absoluteTop + nodeTop;

  const double absoluteNodeRight = absoluteNodeLeft + nodeWidth;
  const double absoluteNodeBottom = absoluteNodeTop + nodeHeight;

  if (pointScaleFactor != 0.0) {
    // If a node has a custom measure function we never want to round down its
    // size as this could lead to unwanted text truncation.
    const bool textRounding = node->getNodeType() == NodeType::Text;

    node->getLayout().setRoundedPosition(
        roundValueToPixelGrid(nodeLeft, pointScaleFactor, false, textRounding),
        PhysicalEdge::Left);

    node->getLayout().setRoundedPosition(
        roundValueToPixelGrid(nodeTop, pointScaleFactor, false, textRounding),
        PhysicalEdge::Top);

    // We multiply dimension by scale factor and if the result is close to the
    // whole number, we don't have any fraction To verify if the result is close
    // to whole number we want to check both floor and ceil numbers

    const double scaledNodeWidth = nodeWidth * pointScaleFactor;
    const bool hasFractionalWidth =
        !yoga::inexactEquals(round(scaledNodeWidth), scaledNodeWidth);

    const double scaledNodeHeight = nodeHeight * pointScaleFactor;
    const bool hasFractionalHeight =
        !yoga::inexactEquals(round(scaledNodeHeight), scaledNodeHeight);

    node->getLayout().setRoundedDimension(
        Dimension::Width,
        textRounding && !hasFractionalWidth
            ? static_cast<float>(round(scaledNodeWidth) / pointScaleFactor)
            : static_cast<float>(
                  roundValueToPixelGridDouble(
                      absoluteNodeRight,
                      pointScaleFactor,
                      textRounding,
                      false) -
                  roundValueToPixelGridDouble(
                      absoluteNodeLeft,
                      pointScaleFactor,
                      false,
                      textRounding)));

    node->getLayout().setRoundedDimension(
        Dimension::Height,
        textRounding && !hasFractionalHeight
            ? static_cast<float>(round(scaledNodeHeight) / pointScaleFactor)
            : static_cast<float>(
                  roundValueToPixelGridDouble(
                      absoluteNodeBottom,
                      pointScaleFactor,
                      textRounding,
                      false) -
                  roundValueToPixelGridDouble(
                      absoluteNodeTop, pointScaleFactor, false, textRounding)));
  }

  if constexpr (withSubtree) {
    for (yoga::Node* child : node->getChildren()) {
      if (child->getOwner() != node) {
        continue;
      }
      roundLayoutResultsLegacy<true>(child, absoluteNodeLeft, absoluteNodeTop);
    }
  }
}

} // namespace

float roundValueToPixelGrid(
    const double value,
    const double pointScaleFactor,
    const bool forceCeil,
    const bool forceFloor) {
  return static_cast<float>(roundValueToPixelGridDouble(
      value, pointScaleFactor, forceCeil, forceFloor));
}

void roundNodeToPixelGrid(yoga::Node* const node) {
  if (node->hasErrata(Errata::PixelGridRoundingFeedsLayout)) {
    roundLayoutResultsLegacy<false>(node, 0.0, 0.0);
    return;
  }
  roundLayoutResults<false>(node, 0.0, 0.0, 0.0, 0.0);
}

void roundLayoutResultsToPixelGrid(
    yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop) {
  if (node->hasErrata(Errata::PixelGridRoundingFeedsLayout)) {
    roundLayoutResultsLegacy<true>(node, absoluteLeft, absoluteTop);
    return;
  }
  const auto pointScaleFactor =
      static_cast<double>(node->getConfig()->getPointScaleFactor());
  // An unscaled root has no pixel grid, so its edges stay unrounded.
  const double roundedAbsoluteLeft = pointScaleFactor == 0.0
      ? absoluteLeft
      : roundValueToPixelGridDouble(
            absoluteLeft, pointScaleFactor, false, false);
  const double roundedAbsoluteTop = pointScaleFactor == 0.0
      ? absoluteTop
      : roundValueToPixelGridDouble(
            absoluteTop, pointScaleFactor, false, false);
  roundLayoutResults<true>(
      node, absoluteLeft, absoluteTop, roundedAbsoluteLeft, roundedAbsoluteTop);
}

} // namespace facebook::yoga
