/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// A value that was set and then cleared with YGUndefined, and one cleared
// before it was ever set, lay out and read back like one that was never set.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace {

struct Setter {
  std::string name;
  std::function<void(YGNodeRef, float)> set;
  // A value that changes the layout of some node
  float value;
  std::function<YGValue(YGNodeConstRef)> get;
};

// A number read back as a value, for the getters that answer with a float
template <float (*Get)(YGNodeConstRef)>
YGValue number(YGNodeConstRef node) {
  return {Get(node), YGUnitUndefined};
}

// YGValue's own comparison ignores the number of an undefined value, which is
// where the getters that answer with a float put theirs
bool same(YGValue a, YGValue b) {
  return a.unit == b.unit &&
      (a.value == b.value ||
       (YGFloatIsUndefined(a.value) && YGFloatIsUndefined(b.value)));
}

std::vector<Setter> setters() {
  std::vector<Setter> list{
      {"width", YGNodeStyleSetWidth, 40, YGNodeStyleGetWidth},
      {"width percent", YGNodeStyleSetWidthPercent, 30, YGNodeStyleGetWidth},
      {"height", YGNodeStyleSetHeight, 40, YGNodeStyleGetHeight},
      {"height percent", YGNodeStyleSetHeightPercent, 30, YGNodeStyleGetHeight},
      {"min width", YGNodeStyleSetMinWidth, 250, YGNodeStyleGetMinWidth},
      {"min width percent",
       YGNodeStyleSetMinWidthPercent,
       90,
       YGNodeStyleGetMinWidth},
      {"min height", YGNodeStyleSetMinHeight, 150, YGNodeStyleGetMinHeight},
      {"min height percent",
       YGNodeStyleSetMinHeightPercent,
       90,
       YGNodeStyleGetMinHeight},
      {"max width", YGNodeStyleSetMaxWidth, 20, YGNodeStyleGetMaxWidth},
      {"max width percent",
       YGNodeStyleSetMaxWidthPercent,
       10,
       YGNodeStyleGetMaxWidth},
      {"max height", YGNodeStyleSetMaxHeight, 5, YGNodeStyleGetMaxHeight},
      {"max height percent",
       YGNodeStyleSetMaxHeightPercent,
       2,
       YGNodeStyleGetMaxHeight},
      {"flex basis", YGNodeStyleSetFlexBasis, 150, YGNodeStyleGetFlexBasis},
      {"flex basis percent",
       YGNodeStyleSetFlexBasisPercent,
       40,
       YGNodeStyleGetFlexBasis},
      {"flex", YGNodeStyleSetFlex, 2, number<YGNodeStyleGetFlex>},
      {"flex grow", YGNodeStyleSetFlexGrow, 3, number<YGNodeStyleGetFlexGrow>},
      {"flex shrink",
       YGNodeStyleSetFlexShrink,
       5,
       number<YGNodeStyleGetFlexShrink>},
      {"aspect ratio",
       YGNodeStyleSetAspectRatio,
       2,
       number<YGNodeStyleGetAspectRatio>},
  };

  struct EdgeSetter {
    const char* name;
    void (*set)(YGNodeRef, YGEdge, float);
    float value;
    YGValue (*get)(YGNodeConstRef, YGEdge);
  };
  const auto border = [](YGNodeConstRef node, YGEdge edge) {
    return YGValue{YGNodeStyleGetBorder(node, edge), YGUnitUndefined};
  };
  const std::array<EdgeSetter, 7> edgeSetters{{
      {"margin", YGNodeStyleSetMargin, 7, YGNodeStyleGetMargin},
      {"margin percent", YGNodeStyleSetMarginPercent, 4, YGNodeStyleGetMargin},
      {"padding", YGNodeStyleSetPadding, 9, YGNodeStyleGetPadding},
      {"padding percent",
       YGNodeStyleSetPaddingPercent,
       5,
       YGNodeStyleGetPadding},
      {"border", YGNodeStyleSetBorder, 3, border},
      {"position", YGNodeStyleSetPosition, 11, YGNodeStyleGetPosition},
      {"position percent",
       YGNodeStyleSetPositionPercent,
       6,
       YGNodeStyleGetPosition},
  }};
  for (const auto& edgeSetter : edgeSetters) {
    for (int edge = YGEdgeLeft; edge <= YGEdgeAll; edge++) {
      const auto set = edgeSetter.set;
      const auto get = edgeSetter.get;
      list.push_back(
          {std::string(edgeSetter.name) + " " +
               YGEdgeToString(static_cast<YGEdge>(edge)),
           [set, edge](YGNodeRef node, float value) {
             set(node, static_cast<YGEdge>(edge), value);
           },
           edgeSetter.value,
           [get, edge](YGNodeConstRef node) {
             return get(node, static_cast<YGEdge>(edge));
           }});
    }
  }

  struct GutterSetter {
    const char* name;
    void (*set)(YGNodeRef, YGGutter, float);
    float value;
  };
  constexpr std::array<GutterSetter, 2> gutterSetters{{
      {"gap", YGNodeStyleSetGap, 13},
      {"gap percent", YGNodeStyleSetGapPercent, 7},
  }};
  for (const auto& gutterSetter : gutterSetters) {
    for (const auto gutter : {YGGutterColumn, YGGutterRow, YGGutterAll}) {
      const auto set = gutterSetter.set;
      list.push_back(
          {std::string(gutterSetter.name) + " " + YGGutterToString(gutter),
           [set, gutter](YGNodeRef node, float value) {
             set(node, gutter, value);
           },
           gutterSetter.value,
           [gutter](YGNodeConstRef node) {
             return YGNodeStyleGetGap(node, gutter);
           }});
    }
  }
  return list;
}

enum class Container { Column, Row, Grid, Lanes };
// Whether the items of the container have more content than it can hold
enum class Room { Short, Plenty };

YGSize measureText(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  constexpr float natural = 60;
  const bool isNarrower =
      widthMode != YGMeasureModeUndefined && width < natural;
  return {isNarrower ? width : natural, isNarrower ? 20.0f : 10.0f};
}

struct Tree {
  std::shared_ptr<YGConfig> config;
  std::unique_ptr<YGNode, void (*)(YGNodeRef)> root{
      nullptr,
      YGNodeFreeRecursive};
  // The container and one child of each kind
  std::array<YGNodeRef, 5> targets{};
};

Tree makeTree(Container container, Room room, YGErrata errata) {
  Tree tree;
  tree.config = {YGConfigNew(), YGConfigFree};
  YGConfigSetErrata(tree.config.get(), errata);
  YGConfigSetExperimentalFeatureEnabled(
      tree.config.get(), YGExperimentalFeatureGridLanes, true);
  const auto add = [&](YGNodeRef parent) {
    const YGNodeRef node = YGNodeNewWithConfig(tree.config.get());
    YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
    return node;
  };

  // The container fills the one cell of a grid, so it is stretched to a size
  // that its own style did not ask for
  tree.root.reset(YGNodeNewWithConfig(tree.config.get()));
  YGNodeStyleSetDisplay(tree.root.get(), YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(tree.root.get(), 1);
  YGNodeStyleSetGridTemplateColumn(
      tree.root.get(),
      0,
      YGGridTrackTypePoints,
      room == Room::Short ? 300.0f : 900.0f);
  YGNodeStyleSetGridTemplateRowsCount(tree.root.get(), 1);
  YGNodeStyleSetGridTemplateRow(
      tree.root.get(),
      0,
      YGGridTrackTypePoints,
      room == Room::Short ? 60.0f : 500.0f);
  const YGNodeRef root = add(tree.root.get());
  if (container == Container::Row) {
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  } else if (container != Container::Column) {
    YGNodeStyleSetDisplay(
        root,
        container == Container::Grid ? YGDisplayGrid : YGDisplayGridLanes);
    YGNodeStyleSetGridTemplateColumnsCount(root, 2);
    for (size_t i = 0; i < 2; i++) {
      YGNodeStyleSetGridTemplateColumn(root, i, YGGridTrackTypeFr, 1);
    }
  }

  // A scroll container with content larger than any track
  const YGNodeRef scrolls = add(root);
  YGNodeStyleSetOverflow(scrolls, YGOverflowHidden);
  const YGNodeRef wide = add(scrolls);
  YGNodeStyleSetWidth(wide, 500);
  YGNodeStyleSetHeight(wide, 100);
  const YGNodeRef tall = add(root);
  const YGNodeRef tallContent = add(tall);
  YGNodeStyleSetWidth(tallContent, 30);
  YGNodeStyleSetHeight(tallContent, 35);
  const YGNodeRef text = add(root);
  YGNodeSetMeasureFunc(text, measureText);
  const YGNodeRef box = add(root);
  const YGNodeRef content = add(box);
  YGNodeStyleSetWidth(content, 80);
  YGNodeStyleSetHeight(content, 15);
  const YGNodeRef absolute = add(root);
  YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
  YGNodeSetMeasureFunc(absolute, measureText);

  tree.targets = {root, scrolls, text, box, absolute};
  return tree;
}

void collect(YGNodeConstRef node, std::vector<float>& layout) {
  layout.push_back(YGNodeLayoutGetLeft(node));
  layout.push_back(YGNodeLayoutGetTop(node));
  layout.push_back(YGNodeLayoutGetRight(node));
  layout.push_back(YGNodeLayoutGetBottom(node));
  layout.push_back(YGNodeLayoutGetWidth(node));
  layout.push_back(YGNodeLayoutGetHeight(node));
  for (const auto edge : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) {
    layout.push_back(YGNodeLayoutGetMargin(node, edge));
    layout.push_back(YGNodeLayoutGetPadding(node, edge));
    layout.push_back(YGNodeLayoutGetBorder(node, edge));
  }
  layout.push_back(YGNodeLayoutGetHadOverflow(node) ? 1.0f : 0.0f);
  auto* const mutableNode = const_cast<YGNodeRef>(node);
  for (size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    collect(YGNodeGetChild(mutableNode, i), layout);
  }
}

std::vector<float> layoutOf(const Tree& tree) {
  YGNodeCalculateLayout(
      tree.root.get(), YGUndefined, YGUndefined, YGDirectionLTR);
  std::vector<float> layout;
  collect(tree.root.get(), layout);
  return layout;
}

class YGClearedStyleTest
    : public testing::TestWithParam<std::tuple<Container, Room, YGErrata>> {};

TEST_P(YGClearedStyleTest, lays_out_as_never_set) {
  const auto [container, room, errata] = GetParam();
  const Tree never = makeTree(container, room, errata);
  const auto untouched = layoutOf(never);
  std::vector<std::string> failures;

  for (const auto& setter : setters()) {
    for (size_t target = 0; target < 5; target++) {
      const auto check = [&](const Tree& tree, const char* history) {
        const auto note = [&](const char* what) {
          failures.push_back(
              setter.name + " on node " + std::to_string(target) + ", " +
              history + what);
        };
        if (layoutOf(tree) != untouched) {
          note("");
        }
        if (!same(
                setter.get(tree.targets[target]),
                setter.get(never.targets[target]))) {
          note(": read back");
        }
      };

      const Tree fresh = makeTree(container, room, errata);
      setter.set(fresh.targets[target], YGUndefined);
      check(fresh, "cleared on a new node");

      const Tree unseen = makeTree(container, room, errata);
      setter.set(unseen.targets[target], setter.value);
      setter.set(unseen.targets[target], YGUndefined);
      check(unseen, "set and cleared");

      const Tree live = makeTree(container, room, errata);
      setter.set(live.targets[target], setter.value);
      layoutOf(live);
      setter.set(live.targets[target], YGUndefined);
      check(live, "cleared after a layout");
    }
  }

  EXPECT_EQ(failures, std::vector<std::string>{});
}

// Otherwise the comparison above would prove nothing about it
TEST(YGClearedStyle, every_setter_of_the_table_changes_a_layout) {
  std::vector<std::string> idle;
  std::vector<std::string> blind;
  for (const auto& setter : setters()) {
    const Tree written = makeTree(Container::Column, Room::Short, YGErrataNone);
    const auto unset = setter.get(written.targets[0]);
    setter.set(written.targets[0], setter.value);
    if (same(setter.get(written.targets[0]), unset)) {
      blind.push_back(setter.name);
    }

    bool hasEffect = false;
    for (const auto container :
         {Container::Column,
          Container::Row,
          Container::Grid,
          Container::Lanes}) {
      for (const auto room : {Room::Short, Room::Plenty}) {
        const auto untouched =
            layoutOf(makeTree(container, room, YGErrataNone));
        for (size_t target = 0; target < 5 && !hasEffect; target++) {
          const Tree tree = makeTree(container, room, YGErrataNone);
          setter.set(tree.targets[target], setter.value);
          hasEffect = layoutOf(tree) != untouched;
        }
      }
    }
    if (!hasEffect) {
      idle.push_back(setter.name);
    }
  }

  EXPECT_EQ(idle, std::vector<std::string>{});
  EXPECT_EQ(blind, std::vector<std::string>{});
}

INSTANTIATE_TEST_SUITE_P(
    Containers,
    YGClearedStyleTest,
    testing::Combine(
        testing::Values(
            Container::Column,
            Container::Row,
            Container::Grid,
            Container::Lanes),
        testing::Values(Room::Short, Room::Plenty),
        testing::Values(
            YGErrataNone,
            static_cast<YGErrata>(YGErrataStretchFlexBasis),
            YGErrataClassic)));

} // namespace
