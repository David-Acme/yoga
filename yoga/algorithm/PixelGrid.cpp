/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/Yoga.h>

#include <yoga/algorithm/PixelGrid.h>
#include <yoga/numeric/Comparison.h>

#include <cmath>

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

template <bool withSubtree>
void roundLayoutResults(
    yoga::Node* const node,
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

  // The public absolute leading edges of this node. Its children's public
  // relative positions are measured from them, so each must be the edge that
  // this node's public position implies: an unscaled node keeps its unrounded
  // edge, a text node its parent's edge plus its floored position.
  double publicNodeLeft = roundedAbsoluteLeft + nodeLeft;
  double publicNodeTop = roundedAbsoluteTop + nodeTop;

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
      const auto roundedTextLeft = static_cast<float>(
          roundValueToPixelGrid(nodeLeft, pointScaleFactor, false, true));
      const auto roundedTextTop = static_cast<float>(
          roundValueToPixelGrid(nodeTop, pointScaleFactor, false, true));
      node->getLayout().setRoundedPosition(roundedTextLeft, PhysicalEdge::Left);
      node->getLayout().setRoundedPosition(roundedTextTop, PhysicalEdge::Top);
      publicNodeLeft = roundedAbsoluteLeft + roundedTextLeft;
      publicNodeTop = roundedAbsoluteTop + roundedTextTop;

      // We multiply dimension by scale factor and if the result is close to the
      // whole number, we don't have any fraction To verify if the result is
      // close to whole number we want to check both floor and ceil numbers

      const double scaledNodeWidth = nodeWidth * pointScaleFactor;
      const bool hasFractionalWidth =
          !yoga::inexactEquals(round(scaledNodeWidth), scaledNodeWidth);

      const double scaledNodeHeight = nodeHeight * pointScaleFactor;
      const bool hasFractionalHeight =
          !yoga::inexactEquals(round(scaledNodeHeight), scaledNodeHeight);

      node->getLayout().setRoundedDimension(
          Dimension::Width,
          !hasFractionalWidth
              ? static_cast<float>(round(scaledNodeWidth) / pointScaleFactor)
              : static_cast<float>(
                    roundValueToPixelGridDouble(
                        absoluteNodeRight, pointScaleFactor, true, false) -
                    roundValueToPixelGridDouble(
                        absoluteNodeLeft, pointScaleFactor, false, true)));

      node->getLayout().setRoundedDimension(
          Dimension::Height,
          !hasFractionalHeight
              ? static_cast<float>(round(scaledNodeHeight) / pointScaleFactor)
              : static_cast<float>(
                    roundValueToPixelGridDouble(
                        absoluteNodeBottom, pointScaleFactor, true, false) -
                    roundValueToPixelGridDouble(
                        absoluteNodeTop, pointScaleFactor, false, true)));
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
      publicNodeLeft = roundedNodeLeft;
      publicNodeTop = roundedNodeTop;

      node->getLayout().setRoundedPosition(
          static_cast<float>(roundedNodeLeft - roundedAbsoluteLeft),
          PhysicalEdge::Left);
      node->getLayout().setRoundedPosition(
          static_cast<float>(roundedNodeTop - roundedAbsoluteTop),
          PhysicalEdge::Top);
      node->getLayout().setRoundedDimension(
          Dimension::Width,
          static_cast<float>(roundedNodeRight - roundedNodeLeft));
      node->getLayout().setRoundedDimension(
          Dimension::Height,
          static_cast<float>(roundedNodeBottom - roundedNodeTop));
    }
  }

  if constexpr (withSubtree) {
    for (yoga::Node* child : node->getChildren()) {
      // A display: none subtree is zeroed out and stays so.
      if (child->getOwner() != node ||
          child->style().display() == Display::None) {
        continue;
      }
      roundLayoutResults<true>(
          child,
          absoluteNodeLeft,
          absoluteNodeTop,
          publicNodeLeft,
          publicNodeTop);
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
