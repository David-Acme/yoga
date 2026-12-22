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

// The depth passes of a layout, run after the 2D layout of `root`, which they
// only read. `ownerWidth` and `ownerDepth` are the size of the box around the
// root, YGUndefined when there is none.
void calculateDepthLayout(Node* root, float ownerWidth, float ownerDepth);

// The depth results of a node. A node without a depth record sets no depth
// style and has none below it, so its results follow from its parent's.
DepthLayout depthLayoutOf(const Node* node);

} // namespace facebook::yoga
