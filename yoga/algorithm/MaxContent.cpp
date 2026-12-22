/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/FlexBasis.h>
#include <yoga/algorithm/MaxContent.h>

namespace facebook::yoga {

// Records the border-box size `size` as the processed size of `node` on
// `dimension`, so that its container does not stretch it. A processed
// dimension is the box's own size, to which a content box adds its padding and
// border.
static void recordCrossSize(
    yoga::Node* const node,
    const Dimension dimension,
    const float size,
    const Direction direction,
    const float ownerWidth) {
  const auto& style = node->style();
  node->setProcessedDimension(
      dimension,
      StyleSizeLength::points(
          style.boxSizing() == BoxSizing::ContentBox ? size -
                  style.computePaddingAndBorderForDimension(
                      direction, dimension, ownerWidth)
                                                     : size));
}

SizedAxis resolveMaxContentCrossSize(
    yoga::Node* const node,
    const FlexDirection crossAxis,
    const float mainSize,
    const Direction direction,
    const float ownerWidth,
    const float ownerHeight,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount) {
  const bool isWidth = isRow(crossAxis);
  const auto& style = node->style();
  const Direction nodeDirection = node->resolveDirection(direction);
  const Dimension crossDimension = dimension(crossAxis);
  if (isWidth && style.aspectRatio().isDefined()) {
    // In a column, the aspect ratio transfers the main size to the width. A
    // transfer that is not a size leaves the content's width
    const float width = boundTransferredSize(
        node,
        crossAxis,
        nodeDirection,
        transferAspectRatio(
            node,
            mainSize -
                style.computeMarginForAxis(FlexDirection::Column, ownerWidth),
            Dimension::Height,
            nodeDirection,
            ownerWidth),
        0.0f,
        ownerWidth,
        ownerWidth);
    if (yoga::isDefined(width)) {
      recordCrossSize(node, crossDimension, width, nodeDirection, ownerWidth);
      return {
          width + style.computeMarginForAxis(crossAxis, ownerWidth),
          SizingMode::StretchFit};
    }
  }
  // Measure the item at its main size and its max-content cross size
  calculateLayoutInternal(
      node,
      isWidth ? YGUndefined : mainSize,
      isWidth ? mainSize : YGUndefined,
      direction,
      isWidth ? SizingMode::MaxContent : SizingMode::StretchFit,
      isWidth ? SizingMode::StretchFit : SizingMode::MaxContent,
      ownerWidth,
      ownerHeight,
      false,
      LayoutPassReason::kFlexMeasure,
      layoutMarkerData,
      depth,
      generationCount);
  float borderBoxSize = node->getLayout().measuredDimension(crossDimension);
  float crossSize = YGUndefined;
  // A height without an aspect ratio is laid out at the height its own layout
  // finds, under which percentages stay unresolved as they do in browsers
  SizingMode crossSizingMode = SizingMode::MaxContent;
  if (isWidth) {
    // The item is laid out next at this width, which its children's
    // percentages resolve against (css-sizing-3 §5.2.1)
    clearPercentageFlexBases(node);
    crossSize =
        borderBoxSize + style.computeMarginForAxis(crossAxis, ownerWidth);
    crossSizingMode = SizingMode::StretchFit;
  } else if (style.aspectRatio().isDefined()) {
    // The item is laid out next at this height, which its aspect ratio gives
    clearPercentageFlexBases(node);
    borderBoxSize = maxContentHeightWithAspectRatio(
        node,
        node->getLayout().measuredDimension(Dimension::Width),
        nodeDirection,
        ownerWidth,
        ownerHeight);
    crossSize =
        borderBoxSize + style.computeMarginForAxis(crossAxis, ownerWidth);
    crossSizingMode = SizingMode::StretchFit;
  }
  recordCrossSize(
      node, crossDimension, borderBoxSize, nodeDirection, ownerWidth);
  return {crossSize, crossSizingMode};
}

bool tryComputeMaxContentFlexBasis(
    const yoga::Node* const node,
    yoga::Node* const child,
    const float width,
    const SizingMode widthMode,
    const float height,
    const float ownerWidth,
    const float ownerHeight,
    const SizingMode heightMode,
    const Direction direction,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount,
    const Style::SizeLength styleFlexBasis,
    const bool percentWidthIsIndefinite) {
  const auto mainAxis =
      resolveDirection(node->style().flexDirection(), direction);
  const bool isMainAxisRow = isRow(mainAxis);
  const Style::SizeLength childWidth =
      child->getProcessedDimension(Dimension::Width);
  const Style::SizeLength childHeight =
      child->getProcessedDimension(Dimension::Height);
  // A `max-content` flex basis is the max-content main size, whatever the
  // item's width or height (css-flexbox-1 §7.2.3)
  const bool hasMaxContentWidth =
      (styleFlexBasis.isMaxContent() && isMainAxisRow) ||
      childWidth.isMaxContent();
  const bool hasMaxContentHeight =
      (styleFlexBasis.isMaxContent() && !isMainAxisRow) ||
      childHeight.isMaxContent();
  // Return to the ordinary path for an item whose only `max-content` is a
  // minimum or maximum, and for the call below, which reads the item's
  // `max-content` sizes as auto
  if (!hasMaxContentWidth && !hasMaxContentHeight) {
    return false;
  }
  // A `max-content` size takes no limit from the container and is not
  // stretched (css-sizing-3 §3.2), so measure the item as though that size
  // were auto and the container gave no size on its axis. A percentage width
  // that the ordinary path reads as indefinite reads as auto here too.
  if (hasMaxContentWidth ||
      (percentWidthIsIndefinite && childWidth.isPercent())) {
    child->setProcessedDimension(Dimension::Width, StyleSizeLength::ofAuto());
  }
  if (hasMaxContentHeight) {
    child->setProcessedDimension(Dimension::Height, StyleSizeLength::ofAuto());
  }
  // Row contributions change the result only where `takesRowContributions`
  // is set, so one instantiation serves both kinds of children loop
  computeFlexBasisForChild<true>(
      node,
      child,
      hasMaxContentWidth ? YGUndefined : width,
      hasMaxContentWidth ? SizingMode::MaxContent : widthMode,
      hasMaxContentHeight ? YGUndefined : height,
      ownerWidth,
      ownerHeight,
      hasMaxContentHeight ? SizingMode::MaxContent : heightMode,
      direction,
      layoutMarkerData,
      depth,
      generationCount,
      StyleSizeLength::ofAuto(),
      false,
      node->hasErrata(Errata::FlexBasisKeptBetweenPasses));
  // The item is laid out next at its flexed main size
  clearPercentageFlexBases(child);
  child->setProcessedDimension(Dimension::Width, childWidth);
  child->setProcessedDimension(Dimension::Height, childHeight);
  if (hasMaxContentWidth && !isMainAxisRow &&
      child->style().aspectRatio().isDefined() &&
      (hasMaxContentHeight ||
       !child->hasDefiniteLength(Dimension::Height, ownerHeight))) {
    // The aspect ratio transfers the `max-content` width to the height, which
    // is the flex base size (css-flexbox-1 §9.2, step 3B), unless the item's
    // definite height gave the flex base size without a measurement
    const float transferred = boundTransferredSize(
        child,
        mainAxis,
        direction,
        transferAspectRatio(
            child,
            child->getLayout().measuredDimension(Dimension::Width),
            Dimension::Width,
            direction,
            ownerWidth),
        0.0f,
        ownerHeight,
        ownerWidth);
    // A transfer that is not a size leaves the content's height
    if (yoga::isDefined(transferred)) {
      child->setLayoutComputedFlexBasis(FloatOptional(
          yoga::maxOrDefined(
              transferred,
              paddingAndBorderForAxis(
                  child, mainAxis, direction, ownerWidth))));
    }
  } else if (
      hasMaxContentWidth && isMainAxisRow &&
      child->style().aspectRatio().isDefined()) {
    // The height's minimum and maximum bound the `max-content` width through
    // the ratio (css-sizing-4 §4.4)
    child->setLayoutComputedFlexBasis(
        FloatOptional(boundByTransferredHeightLimits(
            child,
            child->getLayout().computedFlexBasis.unwrap(),
            direction,
            ownerWidth,
            ownerHeight)));
  }
  return true;
}

// Clones the children of `node` that another tree shares, and the children of
// its display: contents children, which its flex-basis loop visits as its own
static void cloneLayoutChildrenIfNeeded(yoga::Node* const node) {
  node->cloneChildrenIfNeeded();
  for (const auto child : node->getChildren()) {
    if (child->style().display() == Display::Contents) {
      cloneLayoutChildrenIfNeeded(child);
    }
  }
}

void clearPercentageFlexBases(yoga::Node* const node) {
  // Only the erratum reuses a stored basis
  if (!node->hasErrata(Errata::FlexBasisKeptBetweenPasses)) {
    return;
  }
  // Clone first so that the clear reaches no child another tree shares
  cloneLayoutChildrenIfNeeded(node);
  for (const auto child : node->getLayoutChildren()) {
    if (child->style().flexBasis().isPercent()) {
      child->setLayoutComputedFlexBasis(FloatOptional{});
    }
  }
}

float transferAspectRatio(
    const yoga::Node* const node,
    const float size,
    const Dimension from,
    const Direction direction,
    const float ownerWidth) {
  if (usesContentBoxAspectRatio(node)) {
    return transferContentBoxAspectRatio(
        node->style(), size, from, direction, ownerWidth);
  }
  const float ratio = node->style().aspectRatio().unwrap();
  return from == Dimension::Width ? size / ratio : size * ratio;
}

float boundByTransferredHeightLimits(
    const yoga::Node* const node,
    const float width,
    const Direction direction,
    const float ownerWidth,
    const float ownerHeight) {
  const auto& style = node->style();
  const FloatOptional minHeight = style.resolvedMinDimension(
      direction, Dimension::Height, ownerHeight, ownerWidth);
  const FloatOptional maxHeight = style.resolvedMaxDimension(
      direction, Dimension::Height, ownerHeight, ownerWidth);
  // A limit that transfers past the float range, and no maximum width bounds,
  // is no limit
  const auto transferredWidth = [&](FloatOptional limit) {
    return boundTransferredSize(
        node,
        FlexDirection::Row,
        direction,
        transferAspectRatio(
            node, limit.unwrap(), Dimension::Height, direction, ownerWidth),
        0.0f,
        ownerWidth,
        ownerWidth);
  };
  float boundedWidth = width;
  if (maxHeight.isDefined()) {
    boundedWidth =
        yoga::minOrDefined(boundedWidth, transferredWidth(maxHeight));
  }
  if (minHeight.isDefined()) {
    boundedWidth =
        yoga::maxOrDefined(boundedWidth, transferredWidth(minHeight));
  }
  return boundedWidth;
}

float maxContentHeightWithAspectRatio(
    const yoga::Node* const node,
    const float width,
    const Direction direction,
    const float ownerWidth,
    const float ownerHeight) {
  const auto& layout = node->getLayout();
  const float transferredHeight = boundTransferredSize(
      node,
      FlexDirection::Column,
      direction,
      transferAspectRatio(node, width, Dimension::Width, direction, ownerWidth),
      0.0f,
      ownerHeight,
      ownerWidth);
  // Without a height from the ratio, the content gives it
  if (yoga::isUndefined(transferredHeight)) {
    return layout.measuredDimension(Dimension::Height);
  }
  // The content's height is the box's automatic minimum, which a `min-height`
  // or clipping turns off (css-sizing-4 §4.3)
  const auto& style = node->style();
  const auto minHeight = style.minDimension(Dimension::Height);
  if ((minHeight.isUndefined() || minHeight.isAuto()) &&
      style.overflow() == Overflow::Visible) {
    return yoga::maxOrDefined(
        transferredHeight, layout.measuredDimension(Dimension::Height));
  }
  return transferredHeight;
}

std::pair<SizedAxis, SizedAxis> resolveMaxContentRootSize(
    yoga::Node* const node,
    const Direction ownerDirection,
    const float ownerWidth,
    const float ownerHeight,
    SizedAxis width,
    SizedAxis height,
    LayoutData& layoutMarkerData,
    const uint32_t generationCount) {
  // A `max-content` axis is sized as though the owner gave no size on it,
  // within the root's maximum, rather than filling the owner
  const bool hasMaxContentWidth =
      node->getProcessedDimension(Dimension::Width).isMaxContent();
  const bool hasMaxContentHeight =
      node->getProcessedDimension(Dimension::Height).isMaxContent();
  if (hasMaxContentWidth && width.sizingMode == SizingMode::StretchFit) {
    width = {YGUndefined, SizingMode::MaxContent};
  }
  if (hasMaxContentHeight && height.sizingMode == SizingMode::StretchFit) {
    height = {YGUndefined, SizingMode::MaxContent};
  }
  if (node->style().aspectRatio().isUndefined()) {
    return {width, height};
  }
  const Direction direction = node->resolveDirection(ownerDirection);
  const float marginRow =
      node->style().computeMarginForAxis(FlexDirection::Row, ownerWidth);
  const float marginColumn =
      node->style().computeMarginForAxis(FlexDirection::Column, ownerWidth);
  if (hasMaxContentWidth && height.sizingMode == SizingMode::StretchFit) {
    const float transferredWidth = boundTransferredSize(
        node,
        FlexDirection::Row,
        direction,
        transferAspectRatio(
            node,
            height.size - marginColumn,
            Dimension::Height,
            direction,
            ownerWidth),
        0.0f,
        ownerWidth,
        ownerWidth);
    if (yoga::isDefined(transferredWidth)) {
      return {
          {marginRow +
               boundByTransferredHeightLimits(
                   node, transferredWidth, direction, ownerWidth, ownerHeight),
           SizingMode::StretchFit},
          height};
    }
  }
  // Measure the root for the width, and for the content height that a
  // `max-content` height is no smaller than
  calculateLayoutInternal(
      node,
      width.size,
      height.size,
      ownerDirection,
      width.sizingMode,
      height.sizingMode,
      ownerWidth,
      ownerHeight,
      false,
      LayoutPassReason::kInitial,
      layoutMarkerData,
      0, // tree root
      generationCount);
  clearPercentageFlexBases(node);
  float measuredWidth = node->getLayout().measuredDimension(Dimension::Width);
  if (hasMaxContentWidth) {
    measuredWidth = boundByTransferredHeightLimits(
        node, measuredWidth, direction, ownerWidth, ownerHeight);
  }
  // A `max-content` height is no smaller than the content. Otherwise the width
  // gives an inexact height, and a transfer that is not a size leaves it
  float measuredHeight = YGUndefined;
  if (hasMaxContentHeight) {
    measuredHeight = maxContentHeightWithAspectRatio(
        node, measuredWidth, direction, ownerWidth, ownerHeight);
  } else if (height.sizingMode != SizingMode::StretchFit) {
    measuredHeight = boundTransferredSize(
        node,
        FlexDirection::Column,
        direction,
        transferAspectRatio(
            node, measuredWidth, Dimension::Width, direction, ownerWidth),
        0.0f,
        ownerHeight,
        ownerWidth);
  }
  return {
      {measuredWidth + marginRow, SizingMode::StretchFit},
      yoga::isDefined(measuredHeight)
          ? SizedAxis{measuredHeight + marginColumn, SizingMode::StretchFit}
          : height};
}

} // namespace facebook::yoga
