/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * The depth axis, a third layout axis that a tree may leave unused.
 *
 * Experimental: C and C++ only, and names, types and results may still change.
 * See nacar/docs/reference/depth.md.
 */

#pragma once

#include <yoga/YGEnums.h>
#include <yoga/YGMacros.h>
#include <yoga/YGNode.h>
#include <yoga/YGValue.h>

YG_EXTERN_C_BEGIN

/** The two faces of a node that are perpendicular to the depth axis. */
YG_ENUM_DECL(YGDepthEdge, YGDepthEdgeBack, YGDepthEdgeFront)

/** Where a node sits along the depth axis of its parent. */
YG_ENUM_DECL(
    YGDepthAlign,
    YGDepthAlignAuto,
    YGDepthAlignBack,
    YGDepthAlignCenter,
    YGDepthAlignFront,
    YGDepthAlignStretch)

/** A size along all three axes. */
typedef struct YGSize3D {
  float width;
  float height;
  float depth;
} YGSize3D;

/**
 * Measures a 3D leaf: the width, height and depth offered, each with its mode,
 * as YGMeasureFunc has them for width and height. All three are content box
 * sizes. The 2D layout calls it for the width and height, and a 3D layout calls
 * it once more, with both exactly those of the content box, for the depth.
 *
 * The depth offered is undefined where nothing bounds it, at most where
 * something does, and exactly where the depth of the node does not come from
 * its content, in which case the depth returned is not used.
 */
typedef YGSize3D (*YGMeasureFunc3D)(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode);

/**
 * Gives a leaf a measure function for all three axes. A node has one measure
 * function: this one and that of YGNodeSetMeasureFunc replace each other, and
 * NULL from either removes it. Setting another function marks the node dirty.
 *
 * What the function returns must follow from its arguments and from what is
 * reported with YGNodeMarkDirty.
 */
YG_EXPORT void YGNodeSetMeasureFunc3D(
    YGNodeRef node,
    YGMeasureFunc3D measureFunc);

YG_EXPORT void YGNodeStyleSetDepth(YGNodeRef node, float depth);
YG_EXPORT void YGNodeStyleSetDepthPercent(YGNodeRef node, float depth);
YG_EXPORT void YGNodeStyleSetDepthAuto(YGNodeRef node);
/** Defaults to auto. */
YG_EXPORT YGValue YGNodeStyleGetDepth(YGNodeConstRef node);

YG_EXPORT void YGNodeStyleSetMinDepth(YGNodeRef node, float minDepth);
YG_EXPORT void YGNodeStyleSetMinDepthPercent(YGNodeRef node, float minDepth);
YG_EXPORT YGValue YGNodeStyleGetMinDepth(YGNodeConstRef node);

YG_EXPORT void YGNodeStyleSetMaxDepth(YGNodeRef node, float maxDepth);
YG_EXPORT void YGNodeStyleSetMaxDepthPercent(YGNodeRef node, float maxDepth);
YG_EXPORT YGValue YGNodeStyleGetMaxDepth(YGNodeConstRef node);

YG_EXPORT void
YGNodeStyleSetDepthPadding(YGNodeRef node, YGDepthEdge edge, float padding);
YG_EXPORT void YGNodeStyleSetDepthPaddingPercent(
    YGNodeRef node,
    YGDepthEdge edge,
    float padding);
YG_EXPORT YGValue
YGNodeStyleGetDepthPadding(YGNodeConstRef node, YGDepthEdge edge);

YG_EXPORT void
YGNodeStyleSetDepthPosition(YGNodeRef node, YGDepthEdge edge, float position);
YG_EXPORT void YGNodeStyleSetDepthPositionPercent(
    YGNodeRef node,
    YGDepthEdge edge,
    float position);
YG_EXPORT void YGNodeStyleSetDepthPositionAuto(
    YGNodeRef node,
    YGDepthEdge edge);
YG_EXPORT YGValue
YGNodeStyleGetDepthPosition(YGNodeConstRef node, YGDepthEdge edge);

YG_EXPORT void YGNodeStyleSetDepthAlignItems(
    YGNodeRef node,
    YGDepthAlign alignItems);
/** Defaults to YGDepthAlignBack. */
YG_EXPORT YGDepthAlign YGNodeStyleGetDepthAlignItems(YGNodeConstRef node);

YG_EXPORT void YGNodeStyleSetDepthAlignSelf(
    YGNodeRef node,
    YGDepthAlign alignSelf);
/** Defaults to YGDepthAlignAuto, the parent's align items. */
YG_EXPORT YGDepthAlign YGNodeStyleGetDepthAlignSelf(YGNodeConstRef node);

/**
 * Offers each 3D leaf the depth around it, lays out the tree as
 * YGNodeCalculateLayout does, then finds the depth and z of every node.
 * `availableDepth` is the depth of the box around the root, YGUndefined when
 * there is none; a root with an auto depth takes it. A 3D leaf whose depth
 * offered changed is measured again.
 *
 * Depth edits leave the 2D tree clean, so YGNodeIsDirty does not report them:
 * call this after them. YGNodeCalculateLayout does not compute depth.
 *
 * It allocates nothing, except the record of the root the first time it is
 * given a depth.
 */
YG_EXPORT void YGNodeCalculateLayout3D(
    YGNodeRef node,
    float availableWidth,
    float availableHeight,
    float availableDepth,
    YGDirection ownerDirection);

/**
 * The depth of the node, along z, not rounded to pixels. 0 before a 3D layout,
 * and after YGNodeRemoveChild or YGNodeSwapChild takes the node out, or a
 * layout under display: none, as the 2D results are reset then.
 *
 * A node that sets no depth style, with none below it, keeps no depth or z of
 * its own: they are read from its parent's last 3D layout. So it has none, and
 * reads 0, from the moment its parent changes until it is laid out again, also
 * where the 2D results are kept, as on the new child of YGNodeSwapChild.
 */
YG_EXPORT float YGNodeLayoutGetDepth(YGNodeConstRef node);
/**
 * The distance from the back face of the parent to that of the node, towards
 * the viewer, not rounded to pixels.
 */
YG_EXPORT float YGNodeLayoutGetZ(YGNodeConstRef node);

YG_EXTERN_C_END
