/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/node/LayoutResults.h>

namespace facebook::yoga {

TEST(YogaTest, layout_results_equality_of_identical_results) {
  LayoutResults exact;
  exact.setDimension(Dimension::Width, 5.0F);
  exact.setPosition(PhysicalEdge::Left, 4.5F);
  LayoutResults same;
  same.setDimension(Dimension::Width, 5.0F);
  same.setPosition(PhysicalEdge::Left, 4.5F);

  EXPECT_TRUE(exact == same);
}

TEST(YogaTest, layout_results_equality_compares_unrounded_dimension) {
  LayoutResults exact;
  exact.setDimension(Dimension::Width, 5.0F);
  LayoutResults rounded;
  rounded.setRoundedDimension(Dimension::Width, 5.0F);

  EXPECT_EQ(exact.dimension(Dimension::Width), 5.0F);
  EXPECT_EQ(rounded.dimension(Dimension::Width), 5.0F);
  EXPECT_FALSE(exact == rounded);
}

TEST(YogaTest, layout_results_equality_compares_unrounded_position) {
  LayoutResults exact;
  exact.setPosition(PhysicalEdge::Left, 4.5F);
  LayoutResults rounded;
  rounded.setRoundedPosition(4.5F, PhysicalEdge::Left);

  EXPECT_EQ(exact.position(PhysicalEdge::Left), 4.5F);
  EXPECT_EQ(rounded.position(PhysicalEdge::Left), 4.5F);
  EXPECT_FALSE(exact == rounded);
}

} // namespace facebook::yoga
