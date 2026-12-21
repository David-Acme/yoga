/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

TEST(YGNonFiniteLayoutTest, ChildInsertedUnderHiddenSubtreeIsLaidOut) {
  YGNodeRef root = YGNodeNew();
  YGNodeRef hidden = YGNodeNew();
  YGNodeRef inner = YGNodeNew();
  YGNodeStyleSetDisplay(hidden, YGDisplayNone);
  YGNodeInsertChild(root, hidden, 0);
  YGNodeInsertChild(hidden, inner, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef added = YGNodeNew();
  YGNodeInsertChild(inner, added, 0);
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
  EXPECT_EQ(YGNodeLayoutGetWidth(added), 0.0f);
  EXPECT_EQ(YGNodeLayoutGetHeight(added), 0.0f);
  YGNodeFreeRecursive(root);
}
