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

// Whether `node` lays out its items as a flex container: a flex box, or grid
// lanes without their experimental feature
inline bool isFlexContainer(const yoga::Node* const node) {
  const Display display = node->style().display();
  return display == Display::Flex ||
      (display == Display::GridLanes && !isGridContainer(node));
}

// Whether the items of a grid container make one row: grid lanes with one row
// and no columns, or a grid that fills columns and states at most one row
inline bool isOneRowGrid(const yoga::Node* const node) {
  const Style& style = node->style();
  const size_t rows = style.gridTemplateRows().size();
  if (style.gridTemplateRowsRepeat().type != GridAutoRepeat::None ||
      style.gridTemplateAreas().rowCount > 1) {
    return false;
  }
  if (style.display() == Display::GridLanes) {
    return rows == 1 && style.gridTemplateColumns().empty();
  }
  return rows <= 1 &&
      (style.gridAutoFlow() == GridAutoFlow::Column ||
       style.gridAutoFlow() == GridAutoFlow::ColumnDense);
}

} // namespace facebook::yoga
