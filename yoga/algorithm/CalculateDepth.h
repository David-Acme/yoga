/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/node/Node.h>
#include <yoga/node/NodeDepth.h>

namespace facebook::yoga {

// The depth to measure a 3D leaf with, as the last offerDepth left it
inline float offeredDepth(const DepthLeaf& leaf) {
  return leaf.offeredMode == YGMeasureModeUndefined ? YGUndefined
                                                    : leaf.offered;
}

// Run before the 2D layout of `root`: offers each 3D leaf under it the depth
// around it, and marks those whose offer changed dirty.
void offerDepth(Node* root, float ownerDepth);

// The depth passes of a layout, run after the 2D layout of `root`.
// `ownerDepth` is the depth of the box around the root, YGUndefined when there
// is none. The first one with a depth gives the root a record, to keep it.
void calculateDepthLayout(Node* root, float ownerDepth);

// The depth results of a node, as its last 3D layout left them
DepthLayout depthLayoutOf(const Node* node);

} // namespace facebook::yoga
