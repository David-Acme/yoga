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

// Rounds a coordinate in physical pixels to a whole one
#if __has_cpp_attribute(gnu::always_inline)
[[gnu::always_inline]]
#endif
inline double
roundPixel(double scaledValue, const bool forceCeil, const bool forceFloor) {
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
  return scaledValue;
}

double roundValueToPixelGridDouble(
    const double value,
    const double pointScaleFactor,
    const bool forceCeil,
    const bool forceFloor) {
  const double scaledValue =
      roundPixel(value * pointScaleFactor, forceCeil, forceFloor);
  return (std::isnan(scaledValue) || std::isnan(pointScaleFactor))
      ? YGUndefined
      : scaledValue / pointScaleFactor;
}

// std::round, the same bits for every value, without the call into libm that
// spills the pass's registers
double roundHalfAway(const double value) {
  return std::trunc(value + std::copysign(0.49999999999999994, value));
}

// Which NaN arithmetic gives depends on the processor, so only one is written
float canonical(const float value) {
  return std::isnan(value) ? YGUndefined : value;
}

bool isSameValue(const float a, const float b) {
  return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}

// The frame a node's children are rounded in: physical pixels at the node's
// scale, counted from the whole pixel its leading edge is in. What rounding
// writes below the node does not depend on which pixel that is, unless a node
// there has another scale. At scale 0 nothing is rounded: the pixels are points
// and the whole pixel is 0.
struct PixelFrame {
  double scale;
  double wholeLeft;
  double wholeTop;
  // The unrounded leading edge, from that pixel
  double left;
  double top;
  // The public leading edge, from that pixel
  double publicLeft;
  double publicTop;
  // Whether the node and every node above it have hasNewLayout, so that the
  // code that embeds Yoga reads its children
  bool flagged;

  // A coordinate counted from the frame's pixel, in points from the origin
  double points(const double whole, const double edge) const {
    return scale == 0 ? edge : (whole + edge) / scale;
  }
};

struct RoundingPass {
  uint32_t epoch;
  int& roundedNodes;
  // A node that another tree may hold was written below
  bool wroteShared = false;
};

struct Rounded {
  // Without writing: some public value is not the one this pass writes.
  // Writing: one was changed below a node that did not have the flag
  bool differs;
  // The subtree comes out the same wherever a whole number of pixels takes it
  bool uniform;
};

// Splits a coordinate into its whole pixel and the part in [0, 1) above it
void splitPixel(const double value, double& whole, double& part) {
  whole = std::floor(value);
  part = value - whole;
  // A value just below a whole pixel
  if (part >= 1.0) {
    whole += 1.0;
    part -= 1.0;
  }
}

// Writes the public layout of a node and, withSubtree, of the nodes below it.
// With write false it changes nothing and returns whether any value would
// change. With skip, a subtree that already holds what the pass would write is
// not visited. One function for all, so that they cannot differ.
template <bool withSubtree, bool write, bool skip>
Rounded roundLayoutResults(
    yoga::Node* const node,
    const PixelFrame& parent,
    RoundingPass& pass);

template <bool write, bool skip>
Rounded roundChildren(
    yoga::Node* const node,
    const PixelFrame& frame,
    RoundingPass& pass) {
  Rounded result{false, true};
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
        const Rounded shared =
            roundLayoutResults<true, false, skip>(child, frame, pass);
        if (!shared.differs) {
          result.uniform &= shared.uniform;
          continue;
        }
        node->cloneChildIfNeeded(index);
        child = node->getChild(index);
        child->setHasNewLayout(true);
      }
    }
    // A node without children has no frame and nothing to skip: the pass for
    // one node does it, without what the recursion needs
    const Rounded rounded = child->getChildren().empty()
        ? roundLayoutResults<false, write, skip>(child, frame, pass)
        : roundLayoutResults<true, write, skip>(child, frame, pass);
    result.uniform &= rounded.uniform;
    result.differs |= rounded.differs;
    if constexpr (!write) {
      if (rounded.differs) {
        return {true, false};
      }
    }
  }
  return result;
}

template <bool withSubtree, bool write, bool skip>
Rounded roundLayoutResults(
    yoga::Node* const node,
    const PixelFrame& parent,
    RoundingPass& pass) {
  pass.roundedNodes++;

  // A display: contents node has no box to round: its children are rounded in
  // its parent's frame
  if (node->style().display() == Display::Contents &&
      node->getOwner() != nullptr) {
    if constexpr (withSubtree) {
      PixelFrame frame = parent;
      frame.flagged = parent.flagged && node->getHasNewLayout();
      const Rounded result = roundChildren<write, skip>(node, frame, pass);
      if constexpr (write) {
        if (result.differs) {
          node->setHasNewLayout(true);
        }
      }
      return result;
    } else {
      return {false, true};
    }
  }

  auto& layout = node->getLayout();
  const auto scale =
      static_cast<double>(node->getConfig()->getPointScaleFactor());
  const bool sameScale = scale == parent.scale;
  double factor = scale;
  if (scale == 0) [[unlikely]] {
    factor = 1;
  }

  const double nodeLeft = layout.unroundedPosition(PhysicalEdge::Left);
  const double nodeTop = layout.unroundedPosition(PhysicalEdge::Top);
  const double nodeWidth = layout.rawDimension(Dimension::Width);
  const double nodeHeight = layout.rawDimension(Dimension::Height);

  // The leading edges of this node, and its parent's public ones, in this
  // node's pixels from the parent's whole pixel
  double wholeLeft = parent.wholeLeft;
  double wholeTop = parent.wholeTop;
  double x = 0;
  double y = 0;
  double originLeft = parent.publicLeft;
  double originTop = parent.publicTop;
  if (sameScale) [[likely]] {
    x = parent.left + nodeLeft * factor;
    y = parent.top + nodeTop * factor;
  } else {
    // Another scale has other pixels: count from the origin again
    x = (parent.points(parent.wholeLeft, parent.left) + nodeLeft) * factor;
    y = (parent.points(parent.wholeTop, parent.top) + nodeTop) * factor;
    originLeft = parent.points(parent.wholeLeft, parent.publicLeft) * factor;
    originTop = parent.points(parent.wholeTop, parent.publicTop) * factor;
    wholeLeft = 0;
    wholeTop = 0;
  }

  // The public leading edges of this node. Its children's public relative
  // positions are measured from them, so each must be the edge that this node's
  // public position implies: an unscaled node keeps its unrounded edge, a text
  // node its parent's edge plus its floored position.
  double edgeLeft = originLeft + nodeLeft * factor;
  double edgeTop = originTop + nodeTop * factor;

  // If a node has a custom measure function we never want to round down its
  // size as this could lead to unwanted text truncation.
  const bool textRounding = node->getNodeType() == NodeType::Text;

  // Whether the code that embeds Yoga reads this node already
  const bool flagged = parent.flagged && node->getHasNewLayout();
  bool changed = false;

  if (scale != 0.0) {
    float left = 0;
    float top = 0;
    float width = 0;
    float height = 0;

    if (textRounding) {
      // A text node keeps its floored relative position, which stays put across
      // relayouts.
      const double flooredLeft = roundPixel(nodeLeft * scale, false, true);
      const double flooredTop = roundPixel(nodeTop * scale, false, true);
      left = static_cast<float>(flooredLeft / scale);
      top = static_cast<float>(flooredTop / scale);
      // Its children are measured from the edge its public position implies,
      // which is the float's and need not be a whole pixel
      edgeLeft = originLeft + static_cast<double>(left) * scale;
      edgeTop = originTop + static_cast<double>(top) * scale;

      // A size is whole if it scales to a whole number of pixels, or is the
      // float nearest to one: its float error can exceed the tolerance once
      // scaled (128.03 at a scale of 100).
      const double scaledNodeWidth = nodeWidth * scale;
      const double wholeNodeWidth = roundHalfAway(scaledNodeWidth);
      const bool hasFractionalWidth =
          !yoga::inexactEquals(wholeNodeWidth, scaledNodeWidth) &&
          static_cast<float>(wholeNodeWidth / scale) !=
              static_cast<float>(nodeWidth);

      const double scaledNodeHeight = nodeHeight * scale;
      const double wholeNodeHeight = roundHalfAway(scaledNodeHeight);
      const bool hasFractionalHeight =
          !yoga::inexactEquals(wholeNodeHeight, scaledNodeHeight) &&
          static_cast<float>(wholeNodeHeight / scale) !=
              static_cast<float>(nodeHeight);

      width = static_cast<float>(
          (!hasFractionalWidth ? wholeNodeWidth
                               : roundPixel(x + scaledNodeWidth, true, false) -
                   roundPixel(x, false, true)) /
          scale);
      height = static_cast<float>(
          (!hasFractionalHeight
               ? wholeNodeHeight
               : roundPixel(y + scaledNodeHeight, true, false) -
                   roundPixel(y, false, true)) /
          scale);
    } else {
      // A node's size runs between its rounded absolute edges, and its position
      // is its rounded leading edge relative to its parent's, so a child that
      // shares an edge with its parent keeps sharing it once rounded.
      edgeLeft = roundPixel(x, false, false);
      edgeTop = roundPixel(y, false, false);
      const double right = roundPixel(x + nodeWidth * scale, false, false);
      const double bottom = roundPixel(y + nodeHeight * scale, false, false);
      if (sameScale) [[likely]] {
        left = static_cast<float>((edgeLeft - originLeft) / scale);
        top = static_cast<float>((edgeTop - originTop) / scale);
      } else {
        left = static_cast<float>(
            edgeLeft / scale -
            parent.points(parent.wholeLeft, parent.publicLeft));
        top = static_cast<float>(
            edgeTop / scale - parent.points(parent.wholeTop, parent.publicTop));
      }
      width = static_cast<float>((right - edgeLeft) / scale);
      height = static_cast<float>((bottom - edgeTop) / scale);
    }

    // One test for the four: a sum with a NaN in it is a NaN
    if (std::isnan(left + top + width + height)) [[unlikely]] {
      left = canonical(left);
      top = canonical(top);
      width = canonical(width);
      height = canonical(height);
    }

    const auto differs = [&] {
      return !isSameValue(left, layout.position(PhysicalEdge::Left)) ||
          !isSameValue(top, layout.position(PhysicalEdge::Top)) ||
          !isSameValue(width, layout.dimension(Dimension::Width)) ||
          !isSameValue(height, layout.dimension(Dimension::Height));
    };
    if constexpr (write) {
      // Only a node that is not read already needs to say that it changed
      if (!flagged) {
        changed = differs();
      }
      layout.setRoundedPosition(left, PhysicalEdge::Left);
      layout.setRoundedPosition(top, PhysicalEdge::Top);
      layout.setRoundedDimension(Dimension::Width, width);
      layout.setRoundedDimension(Dimension::Height, height);
    } else if (differs()) {
      return {true, false};
    }
  }

  // Flags a node whose values, or whose subtree's, this pass changed
  const auto flagChange = [&](const bool hasChanged) {
    if constexpr (write) {
      if (hasChanged) {
        node->setHasNewLayout(true);
      }
    }
    return hasChanged;
  };

  if constexpr (!withSubtree) {
    return {flagChange(changed), sameScale};
  } else {
    PixelFrame frame{scale, 0, 0, x, y, edgeLeft, edgeTop, flagged};
    if (scale != 0) {
      double whole = 0;
      splitPixel(x, whole, frame.left);
      frame.wholeLeft = wholeLeft + whole;
      frame.publicLeft -= whole;
      splitPixel(y, whole, frame.top);
      frame.wholeTop = wholeTop + whole;
      frame.publicTop -= whole;
    }
    // Nothing is written at scale 0, so there the frame changes nothing
    const double phaseLeft = scale == 0 ? 0 : frame.left;
    const double phaseTop = scale == 0 ? 0 : frame.top;
    const bool samePhase = layout.hasRoundingPhase(phaseLeft, phaseTop);
    const uint32_t roundedAt = layout.roundingEpoch();
    if constexpr (skip) {
      if (roundedAt == pass.epoch && samePhase) {
        return {flagChange(changed), sameScale};
      }
    }
    if constexpr (write) {
      // Writing below a node another tree may hold changes that tree too
      if ((roundedAt == 0 || !samePhase) && node->isMarkedShared()) {
        pass.wroteShared = true;
      }
    }

    Rounded result = roundChildren<write, skip>(node, frame, pass);
    // A Text node's children are measured from an edge that its own floored
    // position gives, which its phase does not say
    result.uniform &= !(textRounding && scale != 0);
    if constexpr (write) {
      layout.setRounded(
          phaseLeft,
          phaseTop,
          result.uniform ? pass.epoch : LayoutResults::kRoundedInPlace);
    }
    return {flagChange(changed || result.differs), sameScale && result.uniform};
  }
}

// The frame the layout root is placed in: the origin
PixelFrame rootFrame(const yoga::Node* const node) {
  return {
      static_cast<double>(node->getConfig()->getPointScaleFactor()),
      0,
      0,
      0,
      0,
      0,
      0,
      true};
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

void roundRootOnly(yoga::Node* const node, int& roundedNodes) {
  // A root that was just given its position and size again: the two passes
  // round it alike, so no erratum applies.
  RoundingPass pass{roundingEpoch(), roundedNodes};
  roundLayoutResults<false, true, false>(node, rootFrame(node), pass);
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

void roundLayoutResultsToPixelGrid(yoga::Node* const node, int& roundedNodes) {
  if (node->hasErrata(Errata::PixelGridRoundingFeedsLayout)) {
    roundLayoutResultsLegacy(node, 0.0, 0.0, roundedNodes);
    // It wrote values that no phase describes
    invalidateRounding();
    return;
  }
  RoundingPass pass{roundingEpoch(), roundedNodes};
  roundLayoutResults<true, true, true>(node, rootFrame(node), pass);
  if (pass.wroteShared) {
    invalidateRounding();
  }
}

void roundCachedRootToPixelGrid(
    yoga::Node* const node,
    const bool moved,
    int& roundedNodes) {
  // Nothing was laid out. The legacy pass rounds only what it laid out. For the
  // other, an unmoved root with a current stamp has nothing below to write
  if (node->hasErrata(Errata::PixelGridRoundingFeedsLayout) ||
      (!moved && node->getLayout().roundingEpoch() == roundingEpoch())) {
    roundRootOnly(node, roundedNodes);
  } else {
    roundLayoutResultsToPixelGrid(node, roundedNodes);
  }
}

void markRoundingStaleUpwards(yoga::Node* node) {
  bool shared = false;
  for (; node != nullptr; node = node->getOwner()) {
    node->getLayout().markRoundingStale();
    shared = shared || node->isMarkedShared();
  }
  if (shared) {
    invalidateRounding();
  }
}

bool isRoundedAsByFullPass(yoga::Node* const root) {
  int visited = 0;
  RoundingPass pass{roundingEpoch(), visited};
  return !roundLayoutResults<true, false, false>(root, rootFrame(root), pass)
              .differs;
}

} // namespace facebook::yoga
