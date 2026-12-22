/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/enums/Display.h>
#include <yoga/enums/ExperimentalFeature.h>
#include <yoga/node/Node.h>

namespace facebook::yoga {

// Whether `node` lays out its items as a grid container: a grid, or grid lanes
// with their experimental feature on. Without it grid lanes are a flex
// container
inline bool isGridContainer(const yoga::Node* const node) {
  const Display display = node->style().display();
  // Both displays first: they are one comparison for the many boxes that are
  // neither
  return (display == Display::Grid || display == Display::GridLanes) &&
      (display == Display::Grid ||
       node->getConfig()->isExperimentalFeatureEnabled(
           ExperimentalFeature::GridLanes));
}

} // namespace facebook::yoga
