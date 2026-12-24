/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <yoga/algorithm/Flatten.h>
#include <yoga/algorithm/FlexDirection.h>
#include <yoga/algorithm/GridContainer.h>
#include <yoga/node/Node.h>

namespace facebook::yoga {

// `start` and `end` are the last values of both enums, after `baseline` and
// `stretch`, so that one comparison tells them from the rest
static_assert(Align::Baseline < Align::Start && Align::Start < Align::End);
static_assert(
    Justify::Stretch < Justify::Start && Justify::Start < Justify::End);

/**
 * `start` and `end` are the edges of a container's writing mode
 * (css-align-3 section 4.1). Flex layout places by its flow, so they become
 * `flex-start` or `flex-end`: the other way round on an axis that runs against
 * the writing mode, as `*-reverse` makes the main axis and `wrap-reverse` the
 * cross axis (css-flexbox-1 section 5).
 */
template <typename T>
constexpr T flexRelative(T align, bool isReversedAxis) {
  return (align == T::Start) != isReversedAxis ? T::FlexStart : T::FlexEnd;
}

// A value of `justify-content` of a flex container, in the terms of its flow
inline Justify toFlexJustification(const yoga::Node* node, Justify justify) {
  if (justify >= Justify::Start && !node->hasErrata(Errata::LegacyFlexLines))
      [[unlikely]] {
    const FlexDirection flexDirection = node->style().flexDirection();
    return flexRelative(
        justify,
        flexDirection == FlexDirection::RowReverse ||
            flexDirection == FlexDirection::ColumnReverse);
  }
  return justify;
}

// The same for `align-content`, `align-items` and `align-self`
inline Align toFlexCrossAlignment(const yoga::Node* node, Align align) {
  if (align >= Align::Start && !node->hasErrata(Errata::LegacyFlexLines))
      [[unlikely]] {
    return flexRelative(align, node->style().flexWrap() == Wrap::WrapReverse);
  }
  return align;
}

// Out of line: few items are aligned by `start` or `end`. Grid aligns by both
// itself
YOGA_NOINLINE
#if __has_cpp_attribute(gnu::cold)
[[gnu::cold]]
#endif
inline Align resolveStartOrEndOfItem(const yoga::Node* node, Align align) {
  return isFlexContainer(node) ? toFlexCrossAlignment(node, align) : align;
}

inline Align resolveChildAlignment(
    const yoga::Node* node,
    const yoga::Node* child) {
  const Align align = child->style().alignSelf() == Align::Auto
      ? node->style().alignItems()
      : child->style().alignSelf();

  // Almost no item is aligned by its baseline, `start` or `end`
  if (align >= Align::Baseline) {
    // The display last
    if (align == Align::Baseline && isColumn(node->style().flexDirection()) &&
        isFlexContainer(node)) {
      return Align::FlexStart;
    }
    if (align >= Align::Start) [[unlikely]] {
      return resolveStartOrEndOfItem(node, align);
    }
  }

  return align;
}

inline Justify resolveChildJustification(
    const yoga::Node* node,
    const yoga::Node* child) {
  return child->style().justifySelf() == Justify::Auto
      ? node->style().justifyItems()
      : child->style().justifySelf();
}

// The direction an item's auto margins resolve against. Items without one skip
// the lookup
inline Direction resolveAutoMarginDirection(
    const yoga::Node* node,
    const yoga::Node* child,
    const Direction direction) {
  if (!child->style().hasAutoMargin() ||
      node->hasErrata(Errata::FlexAutoMarginUsesContainerDirection)) {
    return direction;
  }
  return child->resolveDirection(direction);
}

// Whether the item has an auto margin on either side of `axis`. Start wins over
// Left, so which side is auto depends on the direction the edges are read in
inline bool hasAutoMarginOnAxis(
    const yoga::Node* node,
    const yoga::Node* child,
    const FlexDirection axis,
    const Direction direction) {
  if (!child->style().hasAutoMargin()) {
    return false;
  }
  const Direction autoMarginDirection =
      resolveAutoMarginDirection(node, child, direction);
  return child->style().flexStartMarginIsAuto(axis, autoMarginDirection) ||
      child->style().flexEndMarginIsAuto(axis, autoMarginDirection);
}

/**
 * Fallback alignment to use on overflow
 * https://www.w3.org/TR/css-align-3/#distribution-values
 */
constexpr Align fallbackAlignment(Align align) {
  switch (align) {
      // Fallback to flex-start
    case Align::SpaceBetween:
    case Align::Stretch:
      return Align::FlexStart;

    // Fallback to safe center. TODO (T208209388): This should be aligned to
    // Start instead of FlexStart (for row-reverse containers)
    case Align::SpaceAround:
    case Align::SpaceEvenly:
      return Align::FlexStart;
    default:
      return align;
  }
}

/**
 * Fallback alignment to use on overflow
 * https://www.w3.org/TR/css-align-3/#distribution-values
 */
constexpr Justify fallbackAlignment(Justify align) {
  switch (align) {
      // Fallback to flex-start
    case Justify::SpaceBetween:
      // TODO: Support `justify-content: stretch`
      // case Justify::Stretch:
      return Justify::FlexStart;

    // Fallback to safe center. TODO (T208209388): This should be aligned to
    // Start instead of FlexStart (for row-reverse containers)
    case Justify::SpaceAround:
    case Justify::SpaceEvenly:
      return Justify::FlexStart;
    default:
      return align;
  }
}

} // namespace facebook::yoga
