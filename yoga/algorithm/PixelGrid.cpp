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

bool isSameValue(const float a, const float b) {
  return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}

// Writes the public layout of a node and, withSubtree, of the nodes below it.
// With write false it changes nothing and returns whether any value would
// change. One function for both, so that the two cannot differ and the write
// pass pays nothing for the check.
template <bool withSubtree, bool write>
bool roundLayoutResults(
    yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop,
    const double roundedAbsoluteLeft,
    const double roundedAbsoluteTop,
    int& roundedNodes) {
  roundedNodes++;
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
    float left = 0;
    float top = 0;
    float width = 0;
    float height = 0;

    if (textRounding) {
      // A text node keeps its floored relative position, which stays put across
      // relayouts.
      left = static_cast<float>(
          roundValueToPixelGrid(nodeLeft, pointScaleFactor, false, true));
      top = static_cast<float>(
          roundValueToPixelGrid(nodeTop, pointScaleFactor, false, true));
      publicNodeLeft = roundedAbsoluteLeft + left;
      publicNodeTop = roundedAbsoluteTop + top;

      // A size is whole if it scales to a whole number of pixels, or is the
      // float nearest to one: its float error can exceed the tolerance once
      // scaled (128.03 at a scale of 100).
      const double scaledNodeWidth = nodeWidth * pointScaleFactor;
      const double wholeNodeWidth = round(scaledNodeWidth);
      const bool hasFractionalWidth =
          !yoga::inexactEquals(wholeNodeWidth, scaledNodeWidth) &&
          static_cast<float>(wholeNodeWidth / pointScaleFactor) !=
              static_cast<float>(nodeWidth);

      const double scaledNodeHeight = nodeHeight * pointScaleFactor;
      const double wholeNodeHeight = round(scaledNodeHeight);
      const bool hasFractionalHeight =
          !yoga::inexactEquals(wholeNodeHeight, scaledNodeHeight) &&
          static_cast<float>(wholeNodeHeight / pointScaleFactor) !=
              static_cast<float>(nodeHeight);

      width = !hasFractionalWidth
          ? static_cast<float>(wholeNodeWidth / pointScaleFactor)
          : static_cast<float>(
                roundValueToPixelGridDouble(
                    absoluteNodeRight, pointScaleFactor, true, false) -
                roundValueToPixelGridDouble(
                    absoluteNodeLeft, pointScaleFactor, false, true));

      height = !hasFractionalHeight
          ? static_cast<float>(wholeNodeHeight / pointScaleFactor)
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
      publicNodeLeft = roundedNodeLeft;
      publicNodeTop = roundedNodeTop;
      left = static_cast<float>(roundedNodeLeft - roundedAbsoluteLeft);
      top = static_cast<float>(roundedNodeTop - roundedAbsoluteTop);
      width = static_cast<float>(roundedNodeRight - roundedNodeLeft);
      height = static_cast<float>(roundedNodeBottom - roundedNodeTop);
    }

    auto& layout = node->getLayout();
    if constexpr (write) {
      layout.setRoundedPosition(left, PhysicalEdge::Left);
      layout.setRoundedPosition(top, PhysicalEdge::Top);
      layout.setRoundedDimension(Dimension::Width, width);
      layout.setRoundedDimension(Dimension::Height, height);
    } else if (
        !isSameValue(left, layout.position(PhysicalEdge::Left)) ||
        !isSameValue(top, layout.position(PhysicalEdge::Top)) ||
        !isSameValue(width, layout.dimension(Dimension::Width)) ||
        !isSameValue(height, layout.dimension(Dimension::Height))) {
      return true;
    }
  }

  if constexpr (withSubtree) {
    size_t nextIndex = 0;
    for (yoga::Node* child : node->getChildren()) {
      const size_t index = nextIndex++;
      // A display: none subtree is zeroed out and stays so.
      if (child->style().display() == Display::None) {
        continue;
      }
      if constexpr (write) {
        if (child->getOwner() != node) {
          // The subtree is shared with another tree, which must not change.
          // Clone it only if its rounding differs here.
          if (!roundLayoutResults<true, false>(
                  child,
                  absoluteNodeLeft,
                  absoluteNodeTop,
                  publicNodeLeft,
                  publicNodeTop,
                  roundedNodes)) {
            continue;
          }
          node->cloneChildIfNeeded(index);
          child = node->getChild(index);
          child->setHasNewLayout(true);
        }
        roundLayoutResults<true, true>(
            child,
            absoluteNodeLeft,
            absoluteNodeTop,
            publicNodeLeft,
            publicNodeTop,
            roundedNodes);
      } else if (
          roundLayoutResults<true, false>(
              child,
              absoluteNodeLeft,
              absoluteNodeTop,
              publicNodeLeft,
              publicNodeTop,
              roundedNodes)) {
        return true;
      }
    }
  }
  return false;
}

// The pass as it was before the fix: it reads the layout the previous pass
// rounded, so a cached subtree keeps the pixel relation of its old position.
// Kept for configs that set Errata::PixelGridRoundingFeedsLayout.
void roundLayoutResultsLegacy(
    yoga::Node* const node,
    const double absoluteLeft,
    const double absoluteTop,
    int& roundedNodes) {
  roundedNodes++;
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
    //
    // A size that is the float nearest to a whole pixel is whole too. Its float
    // error can exceed the tolerance once scaled (128.03 at a scale of 100),
    // and a size rounded on an earlier pass, as in a cached subtree, has to
    // keep its value when it's rounded again.

    const double scaledNodeWidth = nodeWidth * pointScaleFactor;
    const double roundedNodeWidth = textRounding ? round(scaledNodeWidth) : 0.0;
    const bool hasFractionalWidth = textRounding &&
        !yoga::inexactEquals(roundedNodeWidth, scaledNodeWidth) &&
        static_cast<float>(roundedNodeWidth / pointScaleFactor) !=
            static_cast<float>(nodeWidth);

    const double scaledNodeHeight = nodeHeight * pointScaleFactor;
    const double roundedNodeHeight =
        textRounding ? round(scaledNodeHeight) : 0.0;
    const bool hasFractionalHeight = textRounding &&
        !yoga::inexactEquals(roundedNodeHeight, scaledNodeHeight) &&
        static_cast<float>(roundedNodeHeight / pointScaleFactor) !=
            static_cast<float>(nodeHeight);

    node->getLayout().setRoundedDimension(
        Dimension::Width,
        textRounding && !hasFractionalWidth
            ? static_cast<float>(roundedNodeWidth / pointScaleFactor)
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
            ? static_cast<float>(roundedNodeHeight / pointScaleFactor)
            : static_cast<float>(
                  roundValueToPixelGridDouble(
                      absoluteNodeBottom,
                      pointScaleFactor,
                      textRounding,
                      false) -
                  roundValueToPixelGridDouble(
                      absoluteNodeTop, pointScaleFactor, false, textRounding)));
  }

  for (yoga::Node* child : node->getChildren()) {
    if (child->getOwner() != node) {
      continue;
    }
    roundLayoutResultsLegacy(
        child, absoluteNodeLeft, absoluteNodeTop, roundedNodes);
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

void roundNodeToPixelGrid(yoga::Node* const node, int& roundedNodes) {
  // A root that was just given its position and size again: the two passes
  // round it alike, so no erratum applies.
  roundLayoutResults<false, true>(node, 0.0, 0.0, 0.0, 0.0, roundedNodes);
}

void roundLayoutResultsToPixelGrid(
    yoga::Node* const node,
    int& roundedNodes) {
  if (node->hasErrata(Errata::PixelGridRoundingFeedsLayout)) {
    roundLayoutResultsLegacy(node, 0.0, 0.0, roundedNodes);
    return;
  }
  roundLayoutResults<true, true>(node, 0.0, 0.0, 0.0, 0.0, roundedNodes);
}

bool isRoundedAsByFullPass(yoga::Node* const root) {
  int visited = 0;
  return !roundLayoutResults<true, false>(root, 0.0, 0.0, 0.0, 0.0, visited);
}

} // namespace facebook::yoga
