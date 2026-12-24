/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

namespace facebook::yoga {

// Round a point value to the nearest physical pixel based on DPI
// (pointScaleFactor)
float roundValueToPixelGrid(
    double value,
    double pointScaleFactor,
    bool forceCeil,
    bool forceFloor);

// Round a root that was answered from its cache and given its position again,
// which `moved` says changed. Adds the nodes it computes to roundedNodes, as
// below.
void roundCachedRootToPixelGrid(
    yoga::Node* node,
    bool moved,
    int& roundedNodes);

// Round the layout results of a root node, and of the nodes below it whose
// public values can have changed since they were last rounded, to the pixel
// grid.
void roundLayoutResultsToPixelGrid(yoga::Node* node, int& roundedNodes);

// Make the next rounding visit the node and its owners: something below them
// changed without a layout of theirs.
void markRoundingStaleUpwards(yoga::Node* node);

// Whether every public value in the tree is the one that rounding the whole
// tree would write now. Changes nothing. For tests and the oracle.
bool isRoundedAsByFullPass(yoga::Node* root);

} // namespace facebook::yoga
