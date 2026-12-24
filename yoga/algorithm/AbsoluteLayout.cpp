/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>

#include <yoga/algorithm/AbsoluteLayout.h>
#include <yoga/algorithm/Align.h>
#include <yoga/algorithm/BoundAxis.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/GridContainer.h>
#include <yoga/algorithm/MaxContent.h>
#include <yoga/algorithm/TrailingPosition.h>
#include <yoga/algorithm/grid/GridLayout.h>

namespace facebook::yoga {

// A grid container places its absolute children as grid layout places its
// items: against the padding box, in the inline and block axes, by their
// self-alignment. flex-direction and flex-wrap do not apply to it
static bool followsFlexFlow(const yoga::Node* const parent) {
  return !isGridContainer(parent) ||
      parent->hasErrata(Errata::GridAbsoluteLegacyStaticPosition);
}

// Whether a child without insets is placed inside the padding of its parent. A
// grid places it in its content box, or in its padding box when the grid is the
// containing block (css-grid-1 §9.2)
static bool isPlacedInsidePadding(
    const yoga::Node* const containingNode,
    const yoga::Node* const parent,
    const yoga::Node* const child) {
  if (isGridContainer(parent)) {
    return parent != containingNode &&
        !parent->hasErrata(Errata::GridAbsoluteLegacyStaticPosition);
  }
  return !child->hasErrata(
      Errata::AbsolutePositionWithoutInsetsExcludesPadding);
}

static inline void setFlexStartLayoutPosition(
    const yoga::Node* const parent,
    yoga::Node* child,
    const Direction direction,
    const FlexDirection axis,
    const float containingBlockWidth,
    const bool insidePadding,
    const AbsoluteArea* const area) {
  float position = child->style().computeFlexStartMargin(
                       axis, direction, containingBlockWidth) +
      parent->getLayout().border(flexStartEdge(axis));
  if (area != nullptr) {
    position += area->at(flexStartEdge(axis));
  }

  if (insidePadding) {
    position += parent->getLayout().padding(flexStartEdge(axis));
  }

  child->setLayoutPosition(position, flexStartEdge(axis));
}

static inline void setFlexEndLayoutPosition(
    const yoga::Node* const parent,
    yoga::Node* child,
    const Direction direction,
    const FlexDirection axis,
    const float containingBlockWidth,
    const bool insidePadding,
    const AbsoluteArea* const area) {
  float flexEndPosition = parent->getLayout().border(flexEndEdge(axis)) +
      child->style().computeFlexEndMargin(
          axis, direction, containingBlockWidth);
  if (area != nullptr) {
    flexEndPosition += area->at(flexEndEdge(axis));
  }

  if (insidePadding) {
    flexEndPosition += parent->getLayout().padding(flexEndEdge(axis));
  }

  child->setLayoutPosition(
      getPositionOfOppositeEdge(flexEndPosition, axis, parent, child),
      flexStartEdge(axis));
}

static inline void setCenterLayoutPosition(
    const yoga::Node* const parent,
    yoga::Node* child,
    const Direction direction,
    const FlexDirection axis,
    const float containingBlockWidth,
    const bool insidePadding,
    const AbsoluteArea* const area) {
  float parentContentBoxSize =
      parent->getLayout().measuredDimension(dimension(axis)) -
      parent->getLayout().border(flexStartEdge(axis)) -
      parent->getLayout().border(flexEndEdge(axis));
  if (area != nullptr) {
    parentContentBoxSize -=
        area->at(flexStartEdge(axis)) + area->at(flexEndEdge(axis));
  }

  if (insidePadding) {
    parentContentBoxSize -= parent->getLayout().padding(flexStartEdge(axis));
    parentContentBoxSize -= parent->getLayout().padding(flexEndEdge(axis));
  }

  const float childOuterSize =
      child->getLayout().measuredDimension(dimension(axis)) +
      child->style().computeMarginForAxis(axis, containingBlockWidth);

  float position = (parentContentBoxSize - childOuterSize) / 2.0f +
      parent->getLayout().border(flexStartEdge(axis)) +
      child->style().computeFlexStartMargin(
          axis, direction, containingBlockWidth);

  if (insidePadding) {
    position += parent->getLayout().padding(flexStartEdge(axis));
  }
  if (area != nullptr) {
    position += area->at(flexStartEdge(axis));
  }

  child->setLayoutPosition(position, flexStartEdge(axis));
}

static void justifyAbsoluteChild(
    const yoga::Node* const parent,
    yoga::Node* child,
    const Direction direction,
    const FlexDirection mainAxis,
    const float containingBlockWidth,
    const bool insidePadding,
    const AbsoluteArea* const area) {
  const Justify justify = isGridContainer(parent)
      ? resolveChildJustification(parent, child)
      : toFlexJustification(parent, parent->style().justifyContent());
  switch (justify) {
    case Justify::Start:
    case Justify::Auto:
    case Justify::Stretch:
    case Justify::FlexStart:
    case Justify::SpaceBetween:
      setFlexStartLayoutPosition(
          parent,
          child,
          direction,
          mainAxis,
          containingBlockWidth,
          insidePadding,
          area);
      break;
    case Justify::End:
    case Justify::FlexEnd:
      setFlexEndLayoutPosition(
          parent,
          child,
          direction,
          mainAxis,
          containingBlockWidth,
          insidePadding,
          area);
      break;
    case Justify::Center:
    case Justify::SpaceAround:
    case Justify::SpaceEvenly:
      setCenterLayoutPosition(
          parent,
          child,
          direction,
          mainAxis,
          containingBlockWidth,
          insidePadding,
          area);
      break;
  }
}

static void alignAbsoluteChild(
    const yoga::Node* const parent,
    yoga::Node* child,
    const Direction direction,
    const FlexDirection crossAxis,
    const float containingBlockWidth,
    const bool insidePadding,
    const AbsoluteArea* const area) {
  Align itemAlign = resolveChildAlignment(parent, child);
  // A grid reads `start` and `end` below, as its items do
  if (isFlexContainer(parent)) {
    itemAlign = toFlexCrossAlignment(parent, itemAlign);
  }
  if (followsFlexFlow(parent) &&
      parent->style().flexWrap() == Wrap::WrapReverse) {
    if (itemAlign == Align::FlexEnd) {
      itemAlign = Align::FlexStart;
    } else if (itemAlign != Align::Center) {
      itemAlign = Align::FlexEnd;
    }
  }

  switch (itemAlign) {
    case Align::Start:
    case Align::Auto:
    case Align::FlexStart:
    case Align::Baseline:
    case Align::SpaceAround:
    case Align::SpaceBetween:
    case Align::Stretch:
    case Align::SpaceEvenly:
      setFlexStartLayoutPosition(
          parent,
          child,
          direction,
          crossAxis,
          containingBlockWidth,
          insidePadding,
          area);
      break;
    case Align::End:
    case Align::FlexEnd:
      setFlexEndLayoutPosition(
          parent,
          child,
          direction,
          crossAxis,
          containingBlockWidth,
          insidePadding,
          area);
      break;
    case Align::Center:
      setCenterLayoutPosition(
          parent,
          child,
          direction,
          crossAxis,
          containingBlockWidth,
          insidePadding,
          area);
      break;
  }
}

/*
 * Absolutely positioned nodes do not participate in flex layout and thus their
 * positions can be determined independently from the rest of their siblings.
 * For each axis there are essentially two cases:
 *
 * 1) The node has insets defined. In this case we can just use these to
 *    determine the position of the node.
 * 2) The node does not have insets defined. In this case we look at the style
 *    of the parent to position the node. Things like justify content and
 *    align content will move absolute children around. If none of these
 *    special properties are defined, the child is positioned at the start
 *    (defined by flex direction) of the leading flex line.
 *
 * This function does that positioning for the given axis. The spec has more
 * information on this topic: https://www.w3.org/TR/css-flexbox-1/#abspos-items
 */
static void positionAbsoluteChild(
    const yoga::Node* const containingNode,
    const yoga::Node* const parent,
    yoga::Node* child,
    const Direction direction,
    const FlexDirection axis,
    const bool isMainAxis,
    const float containingBlockWidth,
    const float containingBlockHeight,
    const AbsoluteArea* const area) {
  const bool isAxisRow = isRow(axis);
  const float containingBlockSize =
      isAxisRow ? containingBlockWidth : containingBlockHeight;

  // The inline-start position takes priority over the end position in the case
  // that they are both set and the node has a fixed width. Thus we only have 2
  // cases here: if inline-start is defined and if inline-end is defined.
  //
  // Despite checking inline-start to honor prioritization of insets, we write
  // to the flex-start edge because this algorithm works by positioning on the
  // flex-start edge and then filling in the flex-end direction at the end if
  // necessary.
  if (child->style().isInlineStartPositionDefined(axis, direction) &&
      !child->style().isInlineStartPositionAuto(axis, direction)) {
    float positionRelativeToInlineStart =
        child->style().computeInlineStartPosition(
            axis, direction, containingBlockSize) +
        containingNode->style().computeInlineStartBorder(axis, direction) +
        child->style().computeInlineStartMargin(
            axis, direction, containingBlockSize);
    if (area != nullptr) {
      positionRelativeToInlineStart +=
          area->at(inlineStartEdge(axis, direction));
    }
    const float positionRelativeToFlexStart =
        inlineStartEdge(axis, direction) != flexStartEdge(axis)
        ? getPositionOfOppositeEdge(
              positionRelativeToInlineStart, axis, containingNode, child)
        : positionRelativeToInlineStart;

    child->setLayoutPosition(positionRelativeToFlexStart, flexStartEdge(axis));
  } else if (
      child->style().isInlineEndPositionDefined(axis, direction) &&
      !child->style().isInlineEndPositionAuto(axis, direction)) {
    float positionRelativeToInlineStart =
        containingNode->getLayout().measuredDimension(dimension(axis)) -
        child->getLayout().measuredDimension(dimension(axis)) -
        containingNode->style().computeInlineEndBorder(axis, direction) -
        child->style().computeInlineEndMargin(
            axis, direction, containingBlockSize) -
        child->style().computeInlineEndPosition(
            axis, direction, containingBlockSize);
    if (area != nullptr) {
      positionRelativeToInlineStart -= area->at(inlineEndEdge(axis, direction));
    }
    const float positionRelativeToFlexStart =
        inlineStartEdge(axis, direction) != flexStartEdge(axis)
        ? getPositionOfOppositeEdge(
              positionRelativeToInlineStart, axis, containingNode, child)
        : positionRelativeToInlineStart;

    child->setLayoutPosition(positionRelativeToFlexStart, flexStartEdge(axis));
  } else {
    const bool insidePadding =
        isPlacedInsidePadding(containingNode, parent, child);
    // The static position of a deeper descendant comes from its own parent
    const AbsoluteArea* const alignmentArea =
        parent == containingNode ? area : nullptr;
    isMainAxis ? justifyAbsoluteChild(
                     parent,
                     child,
                     direction,
                     axis,
                     containingBlockWidth,
                     insidePadding,
                     alignmentArea)
               : alignAbsoluteChild(
                     parent,
                     child,
                     direction,
                     axis,
                     containingBlockWidth,
                     insidePadding,
                     alignmentArea);
  }
}

void layoutAbsoluteChild(
    const yoga::Node* const containingNode,
    const yoga::Node* const node,
    yoga::Node* const child,
    const float containingBlockWidth,
    const float containingBlockHeight,
    const SizingMode widthMode,
    const Direction direction,
    LayoutData& layoutMarkerData,
    const uint32_t depth,
    const uint32_t generationCount,
    const AbsoluteArea* const area) {
  // For grid containers, use inline (Row) and block (Column) axes for
  // positioning, since grid alignment properties (justify-self, align-self)
  // operate on inline/block axes, not main/cross axes based on flex-direction.
  const FlexDirection mainAxis = isGridContainer(node)
      ? resolveDirection(FlexDirection::Row, direction)
      : resolveDirection(node->style().flexDirection(), direction);
  const FlexDirection crossAxis = isGridContainer(node)
      ? FlexDirection::Column
      : resolveCrossDirection(mainAxis, direction);
  const bool isMainAxisRow = isRow(mainAxis);

  // A flex container's layout writes all four edges of its children. A grid's
  // writes none here, and the edges of an earlier layout would stay
  if (isGridContainer(node)) {
    for (const PhysicalEdge edge :
         {PhysicalEdge::Left,
          PhysicalEdge::Top,
          PhysicalEdge::Right,
          PhysicalEdge::Bottom}) {
      child->setLayoutPosition(0.0f, edge);
    }
  }

  float childWidth = YGUndefined;
  float childHeight = YGUndefined;
  SizingMode childWidthSizingMode = SizingMode::MaxContent;
  SizingMode childHeightSizingMode = SizingMode::MaxContent;

  auto marginRow = child->style().computeMarginForAxis(
      FlexDirection::Row, containingBlockWidth);
  auto marginColumn = child->style().computeMarginForAxis(
      FlexDirection::Column, containingBlockWidth);

  if (child->hasDefiniteLength(Dimension::Width, containingBlockWidth)) {
    childWidth = child
                     ->getResolvedDimension(
                         direction,
                         Dimension::Width,
                         containingBlockWidth,
                         containingBlockWidth)
                     .unwrap() +
        marginRow;
  } else {
    // If the child doesn't have a specified width, compute the width based on
    // the left/right offsets if they're defined. A `max-content` width
    // ignores them.
    if (child->style().isFlexStartPositionDefined(
            FlexDirection::Row, direction) &&
        child->style().isFlexEndPositionDefined(
            FlexDirection::Row, direction) &&
        !child->style().isFlexStartPositionAuto(
            FlexDirection::Row, direction) &&
        !child->style().isFlexEndPositionAuto(FlexDirection::Row, direction) &&
        !child->getProcessedDimension(Dimension::Width).isMaxContent()) {
      childWidth =
          containingNode->getLayout().measuredDimension(Dimension::Width) -
          (containingNode->style().computeFlexStartBorder(
               FlexDirection::Row, direction) +
           containingNode->style().computeFlexEndBorder(
               FlexDirection::Row, direction)) -
          (child->style().computeFlexStartPosition(
               FlexDirection::Row, direction, containingBlockWidth) +
           child->style().computeFlexEndPosition(
               FlexDirection::Row, direction, containingBlockWidth));
      if (area != nullptr) {
        childWidth -=
            area->at(PhysicalEdge::Left) + area->at(PhysicalEdge::Right);
      }
      childWidth = boundAxis(
          child,
          FlexDirection::Row,
          direction,
          childWidth,
          containingBlockWidth,
          containingBlockWidth);
    }
  }

  if (child->hasDefiniteLength(Dimension::Height, containingBlockHeight)) {
    childHeight = child
                      ->getResolvedDimension(
                          direction,
                          Dimension::Height,
                          containingBlockHeight,
                          containingBlockWidth)
                      .unwrap() +
        marginColumn;
  } else {
    // If the child doesn't have a specified height, compute the height based
    // on the top/bottom offsets if they're defined. A `max-content` height
    // ignores them.
    if (child->style().isFlexStartPositionDefined(
            FlexDirection::Column, direction) &&
        child->style().isFlexEndPositionDefined(
            FlexDirection::Column, direction) &&
        !child->style().isFlexStartPositionAuto(
            FlexDirection::Column, direction) &&
        !child->style().isFlexEndPositionAuto(
            FlexDirection::Column, direction) &&
        !child->getProcessedDimension(Dimension::Height).isMaxContent()) {
      childHeight =
          containingNode->getLayout().measuredDimension(Dimension::Height) -
          (containingNode->style().computeFlexStartBorder(
               FlexDirection::Column, direction) +
           containingNode->style().computeFlexEndBorder(
               FlexDirection::Column, direction)) -
          (child->style().computeFlexStartPosition(
               FlexDirection::Column, direction, containingBlockHeight) +
           child->style().computeFlexEndPosition(
               FlexDirection::Column, direction, containingBlockHeight));
      if (area != nullptr) {
        childHeight -=
            area->at(PhysicalEdge::Top) + area->at(PhysicalEdge::Bottom);
      }
      childHeight = boundAxis(
          child,
          FlexDirection::Column,
          direction,
          childHeight,
          containingBlockHeight,
          containingBlockWidth);
    }
  }

  // A minimum above the maximum is the size, however it was found
  const FloatOptional winningMinWidth = minDimensionAboveMax(
      child,
      direction,
      Dimension::Width,
      containingBlockWidth,
      containingBlockWidth);
  if (winningMinWidth.isDefined()) {
    childWidth = winningMinWidth.unwrap() + marginRow;
  }
  const FloatOptional winningMinHeight = minDimensionAboveMax(
      child,
      direction,
      Dimension::Height,
      containingBlockHeight,
      containingBlockWidth);
  if (winningMinHeight.isDefined()) {
    childHeight = winningMinHeight.unwrap() + marginColumn;
  }

  // Exactly one dimension needs to be defined for us to be able to do aspect
  // ratio calculation. One dimension being the anchor and the other being
  // flexible.
  const auto& childStyle = child->style();
  if (yoga::isUndefined(childWidth) ^ yoga::isUndefined(childHeight)) {
    if (childStyle.aspectRatio().isDefined()) {
      if (yoga::isUndefined(childWidth)) {
        childWidth = boundTransferredSize(
            child,
            FlexDirection::Row,
            direction,
            (childHeight - marginColumn) * childStyle.aspectRatio().unwrap(),
            marginRow,
            containingBlockWidth,
            containingBlockWidth);
        // The height's minimum and maximum also bound a `max-content` width
        // through the ratio (css-sizing-4 §4.4)
        if (yoga::isDefined(childWidth) &&
            child->getProcessedDimension(Dimension::Width).isMaxContent()) {
          childWidth = marginRow +
              boundByTransferredHeightLimits(
                           child,
                           childWidth - marginRow,
                           child->resolveDirection(direction),
                           containingBlockWidth,
                           containingBlockHeight);
        }
      } else if (
          yoga::isUndefined(childHeight) &&
          !child->getProcessedDimension(Dimension::Height).isMaxContent()) {
        childHeight = boundTransferredSize(
            child,
            FlexDirection::Column,
            direction,
            (childWidth - marginRow) / childStyle.aspectRatio().unwrap(),
            marginColumn,
            containingBlockHeight,
            containingBlockWidth);
      }
    }
  }

  // If we're still missing one or the other dimension, measure the content.
  if (yoga::isUndefined(childWidth) || yoga::isUndefined(childHeight)) {
    // A `max-content` width takes no limit from the containing block, only
    // from the child's own maximum
    const bool hasMaxContentWidth = yoga::isUndefined(childWidth) &&
        child->getProcessedDimension(Dimension::Width).isMaxContent();
    const bool hasMaxContentHeight = yoga::isUndefined(childHeight) &&
        child->getProcessedDimension(Dimension::Height).isMaxContent();
    // The ratio may replace a height that only the content gave
    const bool hasContentHeight = yoga::isUndefined(childHeight);
    childWidthSizingMode = yoga::isUndefined(childWidth)
        ? SizingMode::MaxContent
        : SizingMode::StretchFit;
    childHeightSizingMode = yoga::isUndefined(childHeight)
        ? SizingMode::MaxContent
        : SizingMode::StretchFit;

    // If the size of the owner is defined then try to constrain the absolute
    // child to that size as well. This allows text within the absolute child
    // to wrap to the size of its owner. This is the same behavior as many
    // browsers implement.
    // In a grid area the content wraps to the area, as css-position-3 §4 says
    // of every containing block
    if ((!isMainAxisRow || area != nullptr) && yoga::isUndefined(childWidth) &&
        widthMode != SizingMode::MaxContent &&
        yoga::isDefined(containingBlockWidth) && containingBlockWidth > 0 &&
        !hasMaxContentWidth) {
      childWidth = containingBlockWidth;
      childWidthSizingMode = SizingMode::FitContent;
    }
    if (hasMaxContentWidth) {
      constrainMaxSizeForMode(
          child,
          direction,
          FlexDirection::Row,
          containingBlockWidth,
          containingBlockWidth,
          &childWidthSizingMode,
          &childWidth);
    }

    calculateLayoutInternal(
        child,
        childWidth,
        childHeight,
        direction,
        childWidthSizingMode,
        childHeightSizingMode,
        containingBlockWidth,
        containingBlockHeight,
        false,
        LayoutPassReason::kAbsMeasureChild,
        layoutMarkerData,
        depth,
        generationCount);
    childWidth = child->getLayout().measuredDimension(Dimension::Width) +
        child->style().computeMarginForAxis(
            FlexDirection::Row, containingBlockWidth);
    childHeight = child->getLayout().measuredDimension(Dimension::Height) +
        child->style().computeMarginForAxis(
            FlexDirection::Column, containingBlockWidth);
    if (hasMaxContentWidth || hasMaxContentHeight) {
      clearPercentageFlexBases(child);
    }
    if ((hasMaxContentWidth || hasMaxContentHeight) &&
        childStyle.aspectRatio().isDefined()) {
      // The aspect ratio transfers the width to a `max-content` height, which
      // is no smaller than the content, and a `max-content` width to an auto
      // height (css-sizing-4 §4.2)
      const Direction childDirection = child->resolveDirection(direction);
      float width = child->getLayout().measuredDimension(Dimension::Width);
      if (hasMaxContentWidth) {
        width = boundByTransferredHeightLimits(
            child,
            width,
            childDirection,
            containingBlockWidth,
            containingBlockHeight);
        childWidth = marginRow + width;
      }
      if (hasContentHeight) {
        const float height = hasMaxContentHeight
            ? maxContentHeightWithAspectRatio(
                  child,
                  width,
                  childDirection,
                  containingBlockWidth,
                  containingBlockHeight)
            : boundTransferredSize(
                  child,
                  FlexDirection::Column,
                  childDirection,
                  transferAspectRatio(
                      child,
                      width,
                      Dimension::Width,
                      childDirection,
                      containingBlockWidth),
                  0.0f,
                  containingBlockHeight,
                  containingBlockWidth);
        // A transfer that is not a size leaves the content's height
        if (yoga::isDefined(height)) {
          childHeight = marginColumn + height;
        }
      }
    }
  }

  calculateLayoutInternal(
      child,
      childWidth,
      childHeight,
      direction,
      SizingMode::StretchFit,
      SizingMode::StretchFit,
      containingBlockWidth,
      containingBlockHeight,
      true,
      LayoutPassReason::kAbsLayout,
      layoutMarkerData,
      depth,
      generationCount);

  positionAbsoluteChild(
      containingNode,
      node,
      child,
      direction,
      mainAxis,
      true /*isMainAxis*/,
      containingBlockWidth,
      containingBlockHeight,
      area);
  positionAbsoluteChild(
      containingNode,
      node,
      child,
      direction,
      crossAxis,
      false /*isMainAxis*/,
      containingBlockWidth,
      containingBlockHeight,
      area);
}

// Whether a change in the children of a node would dirty it. A change in a
// dirty node dirties no other
static bool tellsOfNewAbsolutes(const yoga::Node* const node) {
  if (node->isDirty()) {
    return false;
  }
  for (const auto child : node->getLayoutChildren()) {
    if (child->isDirty()) {
      return false;
    }
  }
  return true;
}

AbsoluteDescendants layoutAbsoluteDescendants(
    yoga::Node* containingNode,
    yoga::Node* currentNode,
    SizingMode widthSizingMode,
    Direction currentNodeDirection,
    LayoutData& layoutMarkerData,
    uint32_t currentDepth,
    uint32_t generationCount,
    float currentNodeLeftOffsetFromContainingBlock,
    float currentNodeTopOffsetFromContainingBlock,
    float containingNodeAvailableInnerWidth,
    float containingNodeAvailableInnerHeight,
    const GridLines* const gridLines) {
  auto result = AbsoluteDescendants::None;
  for (auto child : currentNode->getLayoutChildren()) {
    if (child->style().display() == Display::None) {
      continue;
    } else if (child->style().positionType() == PositionType::Absolute) {
      if (currentNode != containingNode) {
        // The child is placed in the box that its parent was laid out with. A
        // layout that an ancestor's cache answered leaves the parent the size
        // of whichever measurement came last
        LayoutResults& layout = currentNode->getLayout();
        layout.setMeasuredDimension(
            Dimension::Width, layout.rawDimension(Dimension::Width));
        layout.setMeasuredDimension(
            Dimension::Height, layout.rawDimension(Dimension::Height));
      }
      const bool absoluteErrata =
          currentNode->hasErrata(Errata::AbsolutePercentAgainstInnerSize);
      float containingBlockWidth = absoluteErrata
          ? containingNodeAvailableInnerWidth
          : containingNode->getLayout().measuredDimension(Dimension::Width) -
              containingNode->style().computeBorderForAxis(FlexDirection::Row);
      float containingBlockHeight = absoluteErrata
          ? containingNodeAvailableInnerHeight
          : containingNode->getLayout().measuredDimension(Dimension::Height) -
              containingNode->style().computeBorderForAxis(
                  FlexDirection::Column);

      std::optional<AbsoluteArea> area;
      if (gridLines != nullptr) {
        const float paddingBoxWidth =
            containingNode->getLayout().measuredDimension(Dimension::Width) -
            containingNode->style().computeBorderForAxis(FlexDirection::Row);
        const float paddingBoxHeight =
            containingNode->getLayout().measuredDimension(Dimension::Height) -
            containingNode->style().computeBorderForAxis(FlexDirection::Column);
        area = gridAreaOfAbsoluteChild(
            *gridLines, child, paddingBoxWidth, paddingBoxHeight);
        if (area) {
          containingBlockWidth = paddingBoxWidth -
              area->at(PhysicalEdge::Left) - area->at(PhysicalEdge::Right);
          containingBlockHeight = paddingBoxHeight -
              area->at(PhysicalEdge::Top) - area->at(PhysicalEdge::Bottom);
        }
      }

      layoutAbsoluteChild(
          containingNode,
          currentNode,
          child,
          containingBlockWidth,
          containingBlockHeight,
          widthSizingMode,
          currentNodeDirection,
          layoutMarkerData,
          currentDepth,
          generationCount,
          area ? &*area : nullptr);

      result = std::max(
          result,
          child->getHasNewLayout() ? AbsoluteDescendants::HaveNewLayout
                                   : AbsoluteDescendants::Unchanged);

      /*
       * At this point the child has its position set but only on its the
       * parent's flexStart edge. Additionally, this position should be
       * interpreted relative to the containing block of the child if it had
       * insets defined. So we need to adjust the position by subtracting the
       * the parents offset from the containing block. However, getting that
       * offset is complicated since the two nodes can have different main/cross
       * axes.
       */
      const FlexDirection parentMainAxis = resolveDirection(
          followsFlexFlow(currentNode) ? currentNode->style().flexDirection()
                                       : FlexDirection::Row,
          currentNodeDirection);
      const FlexDirection parentCrossAxis =
          resolveCrossDirection(parentMainAxis, currentNodeDirection);

      const bool horizontalInsetsDefined =
          child->style().horizontalInsetsDefined();
      const bool verticalInsetsDefined = child->style().verticalInsetsDefined();
      if (needsTrailingPosition(parentMainAxis)) {
        const bool mainInsetsDefined = isRow(parentMainAxis)
            ? horizontalInsetsDefined
            : verticalInsetsDefined;
        setChildTrailingPosition(
            mainInsetsDefined ? containingNode : currentNode,
            child,
            parentMainAxis);
      }
      if (needsTrailingPosition(parentCrossAxis)) {
        const bool crossInsetsDefined = isRow(parentCrossAxis)
            ? horizontalInsetsDefined
            : verticalInsetsDefined;
        setChildTrailingPosition(
            crossInsetsDefined ? containingNode : currentNode,
            child,
            parentCrossAxis);
      }

      /*
       * At this point we know the left and top physical edges of the child are
       * set with positions that are relative to the containing block if insets
       * are defined
       */
      const float childLeftPosition = child->layoutPosition(PhysicalEdge::Left);
      const float childTopPosition = child->layoutPosition(PhysicalEdge::Top);

      const float childLeftOffsetFromParent = horizontalInsetsDefined
          ? (childLeftPosition - currentNodeLeftOffsetFromContainingBlock)
          : childLeftPosition;
      const float childTopOffsetFromParent = verticalInsetsDefined
          ? (childTopPosition - currentNodeTopOffsetFromContainingBlock)
          : childTopPosition;

      child->setLayoutPosition(childLeftOffsetFromParent, PhysicalEdge::Left);
      child->setLayoutPosition(childTopOffsetFromParent, PhysicalEdge::Top);
    } else if (
        child->style().positionType() == PositionType::Static &&
        !child->alwaysFormsContainingBlock()) {
      if (!child->hasNoAbsoluteBelow()) {
        auto below = AbsoluteDescendants::None;
        if (child->getChildCount() > 0) {
          // We may write new layout results for absolute descendants of "child"
          // which are positioned relative to the current containing block
          // instead of their parent. "child" may not be dirty, or have new
          // constraints, so absolute positioning may be the first time during
          // this layout pass that we need to mutate these descendants. Make
          // sure the path of nodes to them is mutable before positioning.
          child->cloneChildrenIfNeeded();
          const Direction childDirection =
              child->resolveDirection(currentNodeDirection);
          // By now all descendants of the containing block that are not
          // absolute will have their positions set for left and top.
          const float childLeftOffsetFromContainingBlock =
              currentNodeLeftOffsetFromContainingBlock +
              child->layoutPosition(PhysicalEdge::Left);
          const float childTopOffsetFromContainingBlock =
              currentNodeTopOffsetFromContainingBlock +
              child->layoutPosition(PhysicalEdge::Top);

          below = layoutAbsoluteDescendants(
              containingNode,
              child,
              widthSizingMode,
              childDirection,
              layoutMarkerData,
              currentDepth + 1,
              generationCount,
              childLeftOffsetFromContainingBlock,
              childTopOffsetFromContainingBlock,
              containingNodeAvailableInnerWidth,
              containingNodeAvailableInnerHeight,
              gridLines);
        }
        if (below == AbsoluteDescendants::HaveNewLayout) {
          // The child was not laid out, so nothing else says its subtree was
          // written
          child->getLayout().markRoundingStale();
        } else if (below == AbsoluteDescendants::None) {
          if (tellsOfNewAbsolutes(child)) {
            child->setHasNoAbsoluteBelow();
          } else {
            below = AbsoluteDescendants::Unchanged;
          }
        }
        result = std::max(result, below);
      }

      const bool hasNewLayout = result == AbsoluteDescendants::HaveNewLayout;
      cleanupContentsNodesRecursively(
          child, /* didPerformLayout */ hasNewLayout);
      if (hasNewLayout) {
        child->setHasNewLayout(hasNewLayout);
      }
    }
  }
  return result;
}
} // namespace facebook::yoga
