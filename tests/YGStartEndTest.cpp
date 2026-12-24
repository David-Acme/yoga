/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// `start` and `end` in flex containers are the edges of the writing mode
// (css-align-3 section 4.1), where `flex-start` and `flex-end` follow the flex
// flow. Every expected box is the one Chrome 159 draws.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <array>
#include <initializer_list>

namespace start_end_test {

// The sizes of the two items: they fit, they overflow both axes, or they make
// two lines with room left over
enum class Items { Small, Large, Lines };

struct Case {
  YGFlexDirection direction;
  YGWrap wrap;
  YGDirection writing;
  bool start;
  Items items;
  // Left and top of the two items and of the absolute child
  std::array<float, 6> at;
};

// clang-format off
constexpr Case kChrome[] = {
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionLTR, true, Items::Small, {0, 0, 70, 10, 84, 0}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionLTR, true, Items::Large, {0, 0, 40, 50, 0, 0}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionLTR, true, Items::Lines, {0, 0, 60, 50, 0, 0}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionLTR, false, Items::Small, {80, 56, 0, 66, 0, 72}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionLTR, false, Items::Large, {30, -14, 0, 36, 84, 72}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionLTR, false, Items::Lines, {70, -14, 0, 36, 84, 72}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionRTL, true, Items::Small, {80, 0, 0, 10, 0, 0}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionRTL, true, Items::Large, {30, 0, 0, 50, 84, 0}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionRTL, true, Items::Lines, {70, 0, 0, 50, 84, 0}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionRTL, false, Items::Small, {0, 56, 70, 66, 84, 72}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionRTL, false, Items::Large, {0, -14, 40, 36, 0, 72}},
    {YGFlexDirectionColumn, YGWrapNoWrap, YGDirectionRTL, false, Items::Lines, {0, -14, 60, 36, 0, 72}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionLTR, true, Items::Small, {0, 0, 0, 10, 84, 0}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionLTR, true, Items::Large, {0, 0, 70, 0, 0, 0}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionLTR, true, Items::Lines, {0, 0, 30, 0, 0, 0}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionLTR, false, Items::Small, {80, 56, 70, 66, 0, 72}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionLTR, false, Items::Large, {-30, 30, 40, 36, 84, 72}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionLTR, false, Items::Lines, {30, 30, 60, 36, 84, 72}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionRTL, true, Items::Small, {80, 0, 70, 10, 0, 0}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionRTL, true, Items::Large, {30, 0, -30, 0, 84, 0}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionRTL, true, Items::Lines, {70, 0, 30, 0, 84, 0}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionRTL, false, Items::Small, {0, 56, 0, 66, 84, 72}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionRTL, false, Items::Large, {60, 30, 0, 36, 0, 72}},
    {YGFlexDirectionColumn, YGWrapWrap, YGDirectionRTL, false, Items::Lines, {40, 30, 0, 36, 0, 72}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionLTR, true, Items::Small, {0, 0, 0, 10, 84, 0}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionLTR, true, Items::Large, {60, 0, 0, 0, 0, 0}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionLTR, true, Items::Lines, {40, 0, 0, 0, 0, 0}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionLTR, false, Items::Small, {80, 56, 70, 66, 0, 72}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionLTR, false, Items::Large, {30, 30, -30, 36, 84, 72}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionLTR, false, Items::Lines, {70, 30, 30, 36, 84, 72}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionRTL, true, Items::Small, {80, 0, 70, 10, 0, 0}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionRTL, true, Items::Large, {-30, 0, 40, 0, 84, 0}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionRTL, true, Items::Lines, {30, 0, 60, 0, 84, 0}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionRTL, false, Items::Small, {0, 56, 0, 66, 84, 72}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionRTL, false, Items::Large, {0, 30, 70, 36, 0, 72}},
    {YGFlexDirectionColumn, YGWrapWrapReverse, YGDirectionRTL, false, Items::Lines, {0, 30, 30, 36, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionLTR, true, Items::Small, {0, 14, 70, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionLTR, true, Items::Large, {0, 44, 40, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionLTR, true, Items::Lines, {0, 44, 60, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionLTR, false, Items::Small, {80, 70, 0, 56, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionLTR, false, Items::Large, {30, 30, 0, -14, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionLTR, false, Items::Lines, {70, 30, 0, -14, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionRTL, true, Items::Small, {80, 14, 0, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionRTL, true, Items::Large, {30, 44, 0, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionRTL, true, Items::Lines, {70, 44, 0, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionRTL, false, Items::Small, {0, 70, 70, 56, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionRTL, false, Items::Large, {0, 30, 40, -14, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapNoWrap, YGDirectionRTL, false, Items::Lines, {0, 30, 60, -14, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionLTR, true, Items::Small, {0, 14, 0, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionLTR, true, Items::Large, {0, 0, 70, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionLTR, true, Items::Lines, {0, 0, 30, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionLTR, false, Items::Small, {80, 70, 70, 56, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionLTR, false, Items::Large, {-30, 30, 40, 36, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionLTR, false, Items::Lines, {30, 30, 60, 36, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionRTL, true, Items::Small, {80, 14, 70, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionRTL, true, Items::Large, {30, 0, -30, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionRTL, true, Items::Lines, {70, 0, 30, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionRTL, false, Items::Small, {0, 70, 0, 56, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionRTL, false, Items::Large, {60, 30, 0, 36, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrap, YGDirectionRTL, false, Items::Lines, {40, 30, 0, 36, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionLTR, true, Items::Small, {0, 14, 0, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionLTR, true, Items::Large, {60, 0, 0, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionLTR, true, Items::Lines, {40, 0, 0, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionLTR, false, Items::Small, {80, 70, 70, 56, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionLTR, false, Items::Large, {30, 30, -30, 36, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionLTR, false, Items::Lines, {70, 30, 30, 36, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionRTL, true, Items::Small, {80, 14, 70, 0, 0, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionRTL, true, Items::Large, {-30, 0, 40, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionRTL, true, Items::Lines, {30, 0, 60, 0, 84, 0}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionRTL, false, Items::Small, {0, 70, 0, 56, 84, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionRTL, false, Items::Large, {0, 30, 70, 36, 0, 72}},
    {YGFlexDirectionColumnReverse, YGWrapWrapReverse, YGDirectionRTL, false, Items::Lines, {0, 30, 30, 36, 0, 72}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionLTR, true, Items::Small, {0, 0, 20, 66, 0, 72}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionLTR, true, Items::Large, {0, 0, 70, 36, 0, 0}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionLTR, true, Items::Lines, {0, 0, 60, 40, 0, 0}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionLTR, false, Items::Small, {50, 70, 70, 0, 84, 0}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionLTR, false, Items::Large, {-30, 30, 40, 0, 84, 72}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionLTR, false, Items::Lines, {-10, 50, 50, 0, 84, 72}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionRTL, true, Items::Small, {80, 0, 50, 66, 84, 72}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionRTL, true, Items::Large, {30, 0, -30, 36, 84, 0}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionRTL, true, Items::Lines, {40, 0, -10, 40, 84, 0}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionRTL, false, Items::Small, {30, 70, 0, 0, 0, 0}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionRTL, false, Items::Large, {60, 30, 0, 0, 0, 72}},
    {YGFlexDirectionRow, YGWrapNoWrap, YGDirectionRTL, false, Items::Lines, {50, 50, 0, 0, 0, 72}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionLTR, true, Items::Small, {0, 0, 20, 0, 0, 72}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionLTR, true, Items::Large, {0, 0, 0, 50, 0, 0}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionLTR, true, Items::Lines, {0, 0, 0, 30, 0, 0}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionLTR, false, Items::Small, {50, 70, 70, 66, 84, 0}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionLTR, false, Items::Large, {30, -14, 40, 36, 84, 72}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionLTR, false, Items::Lines, {40, 10, 50, 40, 84, 72}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionRTL, true, Items::Small, {80, 0, 50, 0, 84, 72}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionRTL, true, Items::Large, {30, 0, 40, 50, 84, 0}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionRTL, true, Items::Lines, {40, 0, 50, 30, 84, 0}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionRTL, false, Items::Small, {30, 70, 0, 66, 0, 0}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionRTL, false, Items::Large, {0, -14, 0, 36, 0, 72}},
    {YGFlexDirectionRow, YGWrapWrap, YGDirectionRTL, false, Items::Lines, {0, 10, 0, 40, 0, 72}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionLTR, true, Items::Small, {0, 0, 20, 0, 0, 72}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionLTR, true, Items::Large, {0, 44, 0, 0, 0, 0}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionLTR, true, Items::Lines, {0, 40, 0, 0, 0, 0}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionLTR, false, Items::Small, {50, 70, 70, 66, 84, 0}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionLTR, false, Items::Large, {30, 30, 40, -14, 84, 72}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionLTR, false, Items::Lines, {40, 50, 50, 10, 84, 72}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionRTL, true, Items::Small, {80, 0, 50, 0, 84, 72}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionRTL, true, Items::Large, {30, 44, 40, 0, 84, 0}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionRTL, true, Items::Lines, {40, 40, 50, 0, 84, 0}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionRTL, false, Items::Small, {30, 70, 0, 66, 0, 0}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionRTL, false, Items::Large, {0, 30, 0, -14, 0, 72}},
    {YGFlexDirectionRow, YGWrapWrapReverse, YGDirectionRTL, false, Items::Lines, {0, 50, 0, 10, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionLTR, true, Items::Small, {30, 0, 0, 66, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionLTR, true, Items::Large, {60, 0, 0, 36, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionLTR, true, Items::Lines, {50, 0, 0, 40, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionLTR, false, Items::Small, {80, 70, 50, 0, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionLTR, false, Items::Large, {30, 30, -30, 0, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionLTR, false, Items::Lines, {40, 50, -10, 0, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionRTL, true, Items::Small, {50, 0, 70, 66, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionRTL, true, Items::Large, {-30, 0, 40, 36, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionRTL, true, Items::Lines, {-10, 0, 50, 40, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionRTL, false, Items::Small, {0, 70, 20, 0, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionRTL, false, Items::Large, {0, 30, 70, 0, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapNoWrap, YGDirectionRTL, false, Items::Lines, {0, 50, 60, 0, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionLTR, true, Items::Small, {30, 0, 0, 0, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionLTR, true, Items::Large, {0, 0, 0, 50, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionLTR, true, Items::Lines, {0, 0, 0, 30, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionLTR, false, Items::Small, {80, 70, 50, 66, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionLTR, false, Items::Large, {30, -14, 40, 36, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionLTR, false, Items::Lines, {40, 10, 50, 40, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionRTL, true, Items::Small, {50, 0, 70, 0, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionRTL, true, Items::Large, {30, 0, 40, 50, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionRTL, true, Items::Lines, {40, 0, 50, 30, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionRTL, false, Items::Small, {0, 70, 20, 66, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionRTL, false, Items::Large, {0, -14, 0, 36, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrap, YGDirectionRTL, false, Items::Lines, {0, 10, 0, 40, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionLTR, true, Items::Small, {30, 0, 0, 0, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionLTR, true, Items::Large, {0, 44, 0, 0, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionLTR, true, Items::Lines, {0, 40, 0, 0, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionLTR, false, Items::Small, {80, 70, 50, 66, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionLTR, false, Items::Large, {30, 30, 40, -14, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionLTR, false, Items::Lines, {40, 50, 50, 10, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionRTL, true, Items::Small, {50, 0, 70, 0, 84, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionRTL, true, Items::Large, {30, 44, 40, 0, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionRTL, true, Items::Lines, {40, 40, 50, 0, 84, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionRTL, false, Items::Small, {0, 70, 20, 66, 0, 0}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionRTL, false, Items::Large, {0, 30, 0, -14, 0, 72}},
    {YGFlexDirectionRowReverse, YGWrapWrapReverse, YGDirectionRTL, false, Items::Lines, {0, 50, 0, 10, 0, 72}},
};
// clang-format on

class Tree {
 public:
  Tree(YGFlexDirection direction, float width, float height) {
    YGConfigSetErrata(config_, YGErrataNone);
    root = node(width, height);
    YGNodeStyleSetFlexDirection(root, direction);
  }

  ~Tree() {
    YGNodeFreeRecursive(root);
    YGConfigFree(config_);
  }

  Tree(const Tree&) = delete;
  Tree& operator=(const Tree&) = delete;

  YGNodeRef add(float width, float height) {
    const YGNodeRef child = node(width, height);
    YGNodeInsertChild(root, child, YGNodeGetChildCount(root));
    return child;
  }

  void layout(YGDirection writing = YGDirectionLTR) {
    YGNodeCalculateLayout(root, YGUndefined, YGUndefined, writing);
  }

  YGConfigRef config() {
    return config_;
  }

  YGNodeRef root;

 private:
  YGNodeRef node(float width, float height) {
    const YGNodeRef result = YGNodeNewWithConfig(config_);
    YGNodeStyleSetMinWidth(result, 0);
    YGNodeStyleSetMinHeight(result, 0);
    YGNodeStyleSetWidth(result, width);
    YGNodeStyleSetHeight(result, height);
    return result;
  }

  YGConfigRef config_ = YGConfigNew();
};

void expectAt(YGNodeRef node, float left, float top) {
  EXPECT_FLOAT_EQ(left, YGNodeLayoutGetLeft(node));
  EXPECT_FLOAT_EQ(top, YGNodeLayoutGetTop(node));
}

} // namespace start_end_test

TEST(YogaTest, start_and_end_are_the_edges_of_the_writing_mode) {
  using namespace start_end_test;
  for (const Case& c : kChrome) {
    SCOPED_TRACE(
        testing::Message() << "direction " << c.direction << " wrap " << c.wrap
                           << " writing " << c.writing << " start " << c.start
                           << " items " << static_cast<int>(c.items));
    const bool row = c.direction == YGFlexDirectionRow ||
        c.direction == YGFlexDirectionRowReverse;
    const bool large = c.items == Items::Large;
    const bool lines = c.items == Items::Lines;
    const float firstWidth = large ? 70.0f
        : lines                    ? (row ? 60.0f : 30.0f)
                                   : 20.0f;
    const float firstHeight = large ? 50.0f
        : lines                     ? (row ? 30.0f : 50.0f)
                                    : 10.0f;
    const float secondWidth = large ? 60.0f
        : lines                     ? (row ? 50.0f : 40.0f)
                                    : 30.0f;
    const float secondHeight = large ? 44.0f
        : lines                      ? (row ? 40.0f : 44.0f)
                                     : 14.0f;
    const YGAlign align = c.start ? YGAlignStart : YGAlignEnd;
    const YGAlign other = c.start ? YGAlignEnd : YGAlignStart;

    Tree tree(c.direction, 100, 80);
    YGNodeStyleSetFlexWrap(tree.root, c.wrap);
    YGNodeStyleSetJustifyContent(
        tree.root, c.start ? YGJustifyStart : YGJustifyEnd);
    YGNodeStyleSetAlignItems(tree.root, align);
    YGNodeStyleSetAlignContent(tree.root, align);
    const YGNodeRef first = tree.add(firstWidth, firstHeight);
    const YGNodeRef second = tree.add(secondWidth, secondHeight);
    YGNodeStyleSetAlignSelf(second, other);
    const YGNodeRef absolute = tree.add(16, 8);
    YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
    if (c.items == Items::Small) {
      YGNodeStyleSetAlignSelf(absolute, other);
    }
    tree.layout(c.writing);

    expectAt(first, c.at[0], c.at[1]);
    expectAt(second, c.at[2], c.at[3]);
    expectAt(absolute, c.at[4], c.at[5]);
  }
}

TEST(YogaTest, auto_margins_take_the_free_space_before_start_and_end) {
  using namespace start_end_test;
  Tree main(YGFlexDirectionRow, 100, 50);
  YGNodeStyleSetJustifyContent(main.root, YGJustifyEnd);
  YGNodeStyleSetAlignItems(main.root, YGAlignStart);
  const YGNodeRef pushed = main.add(20, 10);
  YGNodeStyleSetMarginAuto(pushed, YGEdgeRight);
  const YGNodeRef last = main.add(20, 10);
  main.layout();
  expectAt(pushed, 0, 0);
  expectAt(last, 80, 0);

  Tree cross(YGFlexDirectionRow, 100, 50);
  YGNodeStyleSetAlignItems(cross.root, YGAlignEnd);
  const YGNodeRef top = cross.add(20, 10);
  YGNodeStyleSetMarginAuto(top, YGEdgeBottom);
  const YGNodeRef middle = cross.add(20, 10);
  YGNodeStyleSetMarginAuto(middle, YGEdgeTop);
  YGNodeStyleSetMarginAuto(middle, YGEdgeBottom);
  cross.layout();
  expectAt(top, 0, 0);
  expectAt(middle, 20, 20);

  // Without room the auto margin is zero and the item stays at the start
  Tree over(YGFlexDirectionRow, 100, 50);
  YGNodeStyleSetAlignItems(over.root, YGAlignEnd);
  const YGNodeRef tall = over.add(20, 70);
  YGNodeStyleSetMarginAuto(tall, YGEdgeTop);
  const YGNodeRef aligned = over.add(20, 70);
  over.layout();
  expectAt(tall, 0, 0);
  expectAt(aligned, 20, -20);
}

TEST(YogaTest, start_and_end_in_a_line_with_baseline_items) {
  using namespace start_end_test;
  for (const bool reversed : {false, true}) {
    SCOPED_TRACE(testing::Message() << "wrap-reverse " << reversed);
    Tree tree(YGFlexDirectionRow, 100, 50);
    YGNodeStyleSetFlexWrap(
        tree.root, reversed ? YGWrapWrapReverse : YGWrapWrap);
    YGNodeStyleSetAlignItems(tree.root, reversed ? YGAlignStart : YGAlignEnd);
    YGNodeStyleSetAlignContent(tree.root, reversed ? YGAlignEnd : YGAlignStart);
    const YGNodeRef high = tree.add(20, 30);
    YGNodeStyleSetAlignSelf(high, YGAlignBaseline);
    YGNodeStyleSetMargin(high, YGEdgeTop, 5);
    const YGNodeRef aligned = tree.add(20, 10);
    // A second baseline item only without wrap-reverse, where the engine places
    // it as Chrome does
    const YGNodeRef low = reversed ? nullptr : tree.add(20, 12);
    if (low != nullptr) {
      YGNodeStyleSetAlignSelf(low, YGAlignBaseline);
    }
    const YGNodeRef opposite = tree.add(20, 8);
    YGNodeStyleSetAlignSelf(opposite, reversed ? YGAlignEnd : YGAlignStart);
    tree.layout();
    expectAt(high, 0, reversed ? 20.0f : 5.0f);
    expectAt(aligned, 20, reversed ? 15.0f : 25.0f);
    if (low != nullptr) {
      expectAt(low, 40, 23);
      expectAt(opposite, 60, 0);
    } else {
      expectAt(opposite, 40, 42);
    }
  }
}

TEST(YogaTest, align_content_end_packs_the_lines_at_the_end) {
  using namespace start_end_test;
  Tree tree(YGFlexDirectionRow, 100, 50);
  YGNodeStyleSetFlexWrap(tree.root, YGWrapWrap);
  YGNodeStyleSetAlignContent(tree.root, YGAlignEnd);
  const YGNodeRef first = tree.add(60, YGUndefined);
  const YGNodeRef second = tree.add(60, 14);
  tree.layout();
  // No line is stretched, so the item without a height stays empty
  expectAt(first, 0, 36);
  EXPECT_FLOAT_EQ(0.0f, YGNodeLayoutGetHeight(first));
  expectAt(second, 0, 36);
}

TEST(YogaTest, legacy_flex_lines_keeps_the_old_answers_of_start_and_end) {
  using namespace start_end_test;
  Tree single(YGFlexDirectionRowReverse, 100, 50);
  YGConfigSetErrata(single.config(), YGErrataLegacyFlexLines);
  YGNodeStyleSetJustifyContent(single.root, YGJustifyStart);
  YGNodeStyleSetAlignItems(single.root, YGAlignStart);
  const YGNodeRef item = single.add(20, 10);
  const YGNodeRef absolute = single.add(16, 8);
  YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
  single.layout();
  // The item at the flex start of the main axis and the end of its line, the
  // absolute child at the flex start of both
  expectAt(item, 80, 40);
  expectAt(absolute, 84, 0);

  Tree lines(YGFlexDirectionRow, 100, 50);
  YGConfigSetErrata(lines.config(), YGErrataLegacyFlexLines);
  YGNodeStyleSetFlexWrap(lines.root, YGWrapWrap);
  YGNodeStyleSetAlignContent(lines.root, YGAlignEnd);
  const YGNodeRef first = lines.add(60, 10);
  const YGNodeRef second = lines.add(60, 14);
  lines.layout();
  expectAt(first, 0, 0);
  expectAt(second, 0, 10);

  // `align-content` moves the line and not the two items: Chrome has them at 10
  // and 30
  Tree moved(YGFlexDirectionRow, 100, 50);
  YGConfigSetErrata(moved.config(), YGErrataLegacyFlexLines);
  YGNodeStyleSetFlexWrap(moved.root, YGWrapWrap);
  YGNodeStyleSetAlignContent(moved.root, YGAlignCenter);
  const YGNodeRef start = moved.add(20, 10);
  YGNodeStyleSetAlignSelf(start, YGAlignStart);
  const YGNodeRef end = moved.add(20, 10);
  YGNodeStyleSetAlignSelf(end, YGAlignEnd);
  const YGNodeRef tall = moved.add(20, 30);
  moved.layout();
  expectAt(start, 0, 40);
  expectAt(end, 20, 40);
  expectAt(tall, 40, 10);
}

TEST(YogaTest, start_and_end_of_a_grid_do_not_turn_with_wrap_reverse) {
  using namespace start_end_test;
  Tree tree(YGFlexDirectionRow, 100, 50);
  YGNodeStyleSetDisplay(tree.root, YGDisplayGrid);
  YGNodeStyleSetFlexWrap(tree.root, YGWrapWrapReverse);
  YGNodeStyleSetAlignItems(tree.root, YGAlignStart);
  const YGNodeRef first = tree.add(20, 10);
  const YGNodeRef second = tree.add(20, 10);
  YGNodeStyleSetAlignSelf(second, YGAlignEnd);
  const YGNodeRef absolute = tree.add(16, 8);
  YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
  tree.layout();
  expectAt(first, 0, 0);
  expectAt(second, 0, 40);
  expectAt(absolute, 0, 0);
}

TEST(YogaTest, a_change_to_start_or_end_shows_in_a_laid_out_tree) {
  using namespace start_end_test;
  struct Values {
    YGJustify justify;
    YGAlign items;
    YGAlign content;
    YGAlign self;
  };
  const auto build = [](Tree& tree, const Values& values) {
    YGNodeStyleSetFlexWrap(tree.root, YGWrapWrapReverse);
    tree.add(60, 10);
    tree.add(60, 10);
    const YGNodeRef absolute = tree.add(16, 8);
    YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
    YGNodeStyleSetJustifyContent(tree.root, values.justify);
    YGNodeStyleSetAlignItems(tree.root, values.items);
    YGNodeStyleSetAlignContent(tree.root, values.content);
    YGNodeStyleSetAlignSelf(YGNodeGetChild(tree.root, 0), values.self);
    YGNodeStyleSetAlignSelf(absolute, values.self);
  };
  Values values{
      YGJustifyFlexStart, YGAlignFlexStart, YGAlignFlexStart, YGAlignAuto};
  Tree live(YGFlexDirectionRowReverse, 100, 50);
  build(live, values);
  live.layout();

  const auto check = [&] {
    YGNodeStyleSetJustifyContent(live.root, values.justify);
    YGNodeStyleSetAlignItems(live.root, values.items);
    YGNodeStyleSetAlignContent(live.root, values.content);
    YGNodeStyleSetAlignSelf(YGNodeGetChild(live.root, 0), values.self);
    YGNodeStyleSetAlignSelf(YGNodeGetChild(live.root, 2), values.self);
    live.layout();
    Tree fresh(YGFlexDirectionRowReverse, 100, 50);
    build(fresh, values);
    fresh.layout();
    for (size_t i = 0; i < 3; i++) {
      SCOPED_TRACE(testing::Message() << "child " << i);
      expectAt(
          YGNodeGetChild(live.root, i),
          YGNodeLayoutGetLeft(YGNodeGetChild(fresh.root, i)),
          YGNodeLayoutGetTop(YGNodeGetChild(fresh.root, i)));
    }
  };
  for (const auto justify : {YGJustifyStart, YGJustifyEnd}) {
    values.justify = justify;
    check();
  }
  for (const auto align : {YGAlignStart, YGAlignEnd}) {
    values.items = align;
    check();
    values.content = align;
    check();
    values.self = align;
    check();
  }
}
