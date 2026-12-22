/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

// An item spanning two tracks aligns in the space up to the nearest next item,
// here the one in its second track
TEST(YogaTest, grid_lanes_alignment_stops_at_the_nearest_next_item) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);

  YGNodeRef root = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(root, YGDisplayGridLanes);
  YGNodeStyleSetWidth(root, 100);
  YGNodeStyleSetHeight(root, 200);
  YGNodeStyleSetGridTemplateColumnsCount(root, 2);
  YGNodeStyleSetGridTemplateColumn(root, 0, YGGridTrackTypePoints, 50);
  YGNodeStyleSetGridTemplateColumn(root, 1, YGGridTrackTypePoints, 50);

  YGNodeRef spanning = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridColumnStart(spanning, 1);
  YGNodeStyleSetGridColumnEndSpan(spanning, 2);
  YGNodeStyleSetAlignSelf(spanning, YGAlignCenter);
  YGNodeStyleSetHeight(spanning, 10);
  YGNodeInsertChild(root, spanning, 0);

  YGNodeRef below = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridColumnStart(below, 2);
  YGNodeStyleSetHeight(below, 10);
  YGNodeInsertChild(root, below, 1);

  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);

  EXPECT_FLOAT_EQ(0, YGNodeLayoutGetTop(spanning));
  EXPECT_FLOAT_EQ(10, YGNodeLayoutGetTop(below));

  YGNodeFreeRecursive(root);
  YGConfigFree(config);
}
