/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// A change to a configuration shows in the next layout wherever the nodes that
// use it are, so a live tree equals a new one.

#include <gtest/gtest.h>
#include <yoga/YGNodeDepth.h>
#include <yoga/Yoga.h>
#include <yoga/config/Config.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <limits>
#include <string>
#include <tuple>

namespace {

YGNodeRef node(
    YGConfigRef config,
    float width = YGUndefined,
    float height = YGUndefined) {
  const YGNodeRef result = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(result, width);
  YGNodeStyleSetHeight(result, height);
  return result;
}

YGNodeRef append(YGNodeRef owner, YGNodeRef child) {
  YGNodeInsertChild(owner, child, YGNodeGetChildCount(owner));
  return child;
}

void layOut(YGNodeRef root) {
  YGNodeCalculateLayout(root, YGUndefined, YGUndefined, YGDirectionLTR);
}

void expectSameLayout(YGNodeRef actual, YGNodeRef expected) {
  EXPECT_EQ(YGNodeLayoutGetLeft(actual), YGNodeLayoutGetLeft(expected));
  EXPECT_EQ(YGNodeLayoutGetTop(actual), YGNodeLayoutGetTop(expected));
  EXPECT_EQ(YGNodeLayoutGetWidth(actual), YGNodeLayoutGetWidth(expected));
  EXPECT_EQ(YGNodeLayoutGetHeight(actual), YGNodeLayoutGetHeight(expected));
  EXPECT_EQ(YGNodeLayoutGetDepth(actual), YGNodeLayoutGetDepth(expected));
  EXPECT_EQ(YGNodeLayoutGetZ(actual), YGNodeLayoutGetZ(expected));
  ASSERT_EQ(YGNodeGetChildCount(actual), YGNodeGetChildCount(expected));
  for (size_t i = 0; i < YGNodeGetChildCount(actual); i++) {
    SCOPED_TRACE(testing::Message() << "child " << i);
    expectSameLayout(YGNodeGetChild(actual, i), YGNodeGetChild(expected, i));
  }
}

bool sameLayout(YGNodeRef a, YGNodeRef b) {
  if (YGNodeLayoutGetLeft(a) != YGNodeLayoutGetLeft(b) ||
      YGNodeLayoutGetTop(a) != YGNodeLayoutGetTop(b) ||
      YGNodeLayoutGetWidth(a) != YGNodeLayoutGetWidth(b) ||
      YGNodeLayoutGetHeight(a) != YGNodeLayoutGetHeight(b)) {
    return false;
  }
  for (size_t i = 0; i < YGNodeGetChildCount(a); i++) {
    if (!sameLayout(YGNodeGetChild(a, i), YGNodeGetChild(b, i))) {
      return false;
    }
  }
  return true;
}

// One setting of a configuration, and a box of a fixed size whose content it
// changes. The box's own size stays, so a node above it is asked what it was
// asked before.
enum class Setting {
  Errata,
  PointScale,
  WebDefaults,
  WebFlexBasis,
  GridLanes,
  AbsoluteChildErratum,
  GridOrderErratum,
};

void change(YGConfigRef config, Setting setting) {
  switch (setting) {
    case Setting::Errata:
      YGConfigSetErrata(
          config,
          static_cast<YGErrata>(
              YGConfigGetErrata(config) &
              ~YGErrataMinSizeUndefinedInsteadOfAuto));
      return;
    case Setting::PointScale:
      YGConfigSetPointScaleFactor(config, 2);
      return;
    case Setting::WebDefaults:
      YGConfigSetUseWebDefaults(config, true);
      return;
    case Setting::WebFlexBasis:
      YGConfigSetExperimentalFeatureEnabled(
          config, YGExperimentalFeatureWebFlexBasis, true);
      return;
    case Setting::GridLanes:
      YGConfigSetExperimentalFeatureEnabled(
          config, YGExperimentalFeatureGridLanes, true);
      return;
    case Setting::AbsoluteChildErratum:
      YGConfigSetErrata(
          config,
          static_cast<YGErrata>(
              YGConfigGetErrata(config) |
              YGErrataAbsolutePositionWithoutInsetsExcludesPadding));
      return;
    case Setting::GridOrderErratum:
      YGConfigSetErrata(
          config,
          static_cast<YGErrata>(
              YGConfigGetErrata(config) | YGErrataGridIgnoresOrder));
      return;
  }
}

YGNodeRef box(YGConfigRef config, Setting setting) {
  switch (setting) {
    case Setting::Errata: {
      const YGNodeRef result = node(config, 30, 20);
      YGNodeStyleSetFlexDirection(result, YGFlexDirectionRow);
      const YGNodeRef item = append(result, node(config));
      YGNodeStyleSetFlexShrink(item, 1);
      append(item, node(config, 50, 5));
      return result;
    }
    case Setting::PointScale: {
      const YGNodeRef result = node(config, 30, 20);
      append(result, node(config, 10.3f, 5));
      return result;
    }
    case Setting::WebDefaults: {
      const YGNodeRef result = node(config, 100, 20);
      YGNodeStyleSetFlexDirection(result, YGFlexDirectionRow);
      append(result, node(config, 80, 5));
      append(result, node(config, 80, 5));
      return result;
    }
    case Setting::WebFlexBasis: {
      const YGNodeRef result = node(config, 100, 100);
      const YGNodeRef column = append(result, node(config));
      const YGNodeRef item = append(column, node(config));
      YGNodeStyleSetFlex(item, 1);
      append(item, node(config, 10, 80));
      return result;
    }
    case Setting::GridLanes: {
      const YGNodeRef result = node(config, 100, 60);
      YGNodeStyleSetDisplay(result, YGDisplayGridLanes);
      YGNodeStyleSetGridTemplateColumnsCount(result, 2);
      YGNodeStyleSetGridTemplateColumn(result, 0, YGGridTrackTypePoints, 50);
      YGNodeStyleSetGridTemplateColumn(result, 1, YGGridTrackTypePoints, 50);
      append(result, node(config, 20, 10));
      append(result, node(config, 20, 10));
      return result;
    }
    case Setting::AbsoluteChildErratum: {
      const YGNodeRef result = node(config, 50, 50);
      YGNodeStyleSetPadding(result, YGEdgeAll, 10);
      YGNodeStyleSetPositionType(
          append(result, node(config, 5, 5)), YGPositionTypeAbsolute);
      return result;
    }
    case Setting::GridOrderErratum: {
      const YGNodeRef result = node(config, 100, 20);
      YGNodeStyleSetDisplay(result, YGDisplayGrid);
      YGNodeStyleSetGridTemplateColumnsCount(result, 2);
      YGNodeStyleSetGridTemplateColumn(result, 0, YGGridTrackTypePoints, 30);
      YGNodeStyleSetGridTemplateColumn(result, 1, YGGridTrackTypePoints, 70);
      YGNodeStyleSetOrder(append(result, node(config)), 1);
      append(result, node(config));
      return result;
    }
  }
  return nullptr;
}

// Where the box is, below nodes of another configuration
enum class Place {
  Child,
  Deep,
  Sibling,
  Contents,
  GridItem,
  Absolute,
  WithDepth,
};

YGNodeRef
build(Place place, Setting setting, YGConfigRef above, YGConfigRef changed) {
  const YGNodeRef root = node(above, 200, 200);
  switch (place) {
    case Place::Child:
      append(root, box(changed, setting));
      break;
    case Place::Deep: {
      YGNodeRef owner = root;
      for (int i = 0; i < 3; i++) {
        owner = append(owner, node(above));
      }
      append(owner, box(changed, setting));
      break;
    }
    case Place::Sibling:
      append(append(root, node(above)), box(above, setting));
      append(append(root, node(above)), box(changed, setting));
      break;
    case Place::Contents: {
      const YGNodeRef contents = append(root, node(above));
      YGNodeStyleSetDisplay(contents, YGDisplayContents);
      append(contents, box(changed, setting));
      break;
    }
    case Place::GridItem:
      YGNodeStyleSetDisplay(root, YGDisplayGrid);
      append(root, box(changed, setting));
      break;
    case Place::Absolute: {
      const YGNodeRef owner = append(root, node(above, 150, 150));
      const YGNodeRef result = append(owner, box(changed, setting));
      YGNodeStyleSetPositionType(result, YGPositionTypeAbsolute);
      break;
    }
    case Place::WithDepth: {
      YGNodeStyleSetDepth(root, 20);
      const YGNodeRef owner = append(root, node(above));
      YGNodeStyleSetDepth(owner, 10);
      YGNodeStyleSetDepth(append(owner, box(changed, setting)), 5);
      break;
    }
  }
  return root;
}

struct ConfigChange
    : public testing::TestWithParam<std::tuple<Setting, Place>> {};

TEST_P(ConfigChange, shows_in_the_next_layout_of_a_tree_above_it) {
  const auto [setting, place] = GetParam();
  const YGConfigRef above = YGConfigNew();
  const YGConfigRef changed = YGConfigNew();
  const YGConfigRef unchanged = YGConfigNew();
  const YGConfigRef freshChanged = YGConfigNew();
  change(freshChanged, setting);

  const YGNodeRef live = build(place, setting, above, changed);
  layOut(live);
  change(changed, setting);
  layOut(live);
  const YGNodeRef fresh = build(place, setting, above, freshChanged);
  layOut(fresh);
  expectSameLayout(live, fresh);

  // The setting does change this tree, so the comparison above means something
  const YGNodeRef before = build(place, setting, above, unchanged);
  layOut(before);
  EXPECT_FALSE(sameLayout(before, fresh));

  for (const YGNodeRef root : {live, fresh, before}) {
    YGNodeFreeRecursive(root);
  }
  for (const YGConfigRef config : {above, changed, unchanged, freshChanged}) {
    YGConfigFree(config);
  }
}

std::string nameOfCase(
    const testing::TestParamInfo<std::tuple<Setting, Place>>& info) {
  static constexpr std::array settings{
      "errata",
      "point_scale",
      "web_defaults",
      "web_flex_basis",
      "grid_lanes",
      "absolute_child_erratum",
      "grid_order_erratum"};
  static constexpr std::array places{
      "child",
      "deep",
      "sibling",
      "contents",
      "grid_item",
      "absolute",
      "with_depth"};
  const auto [setting, place] = info.param;
  return std::string(settings[static_cast<size_t>(setting)]) + "_" +
      places[static_cast<size_t>(place)];
}

INSTANTIATE_TEST_SUITE_P(
    Settings,
    ConfigChange,
    testing::Combine(
        testing::Values(
            Setting::Errata,
            Setting::PointScale,
            Setting::WebDefaults,
            Setting::WebFlexBasis,
            Setting::GridLanes,
            Setting::AbsoluteChildErratum,
            Setting::GridOrderErratum),
        testing::Values(
            Place::Child,
            Place::Deep,
            Place::Sibling,
            Place::Contents,
            Place::GridItem,
            Place::Absolute,
            Place::WithDepth)),
    nameOfCase);

struct ConfigChangeTrees : public testing::Test {
  const YGConfigRef above = YGConfigNew();
  const YGConfigRef changed = YGConfigNew();
  const YGConfigRef freshChanged = YGConfigNew();

  ConfigChangeTrees() {
    change(freshChanged, Setting::Errata);
  }

  ~ConfigChangeTrees() override {
    for (const YGConfigRef config : {above, changed, freshChanged}) {
      YGConfigFree(config);
    }
  }

  YGNodeRef laidOut(YGNodeRef root) const {
    layOut(root);
    return root;
  }

  YGNodeRef build(Place place, YGConfigRef config) const {
    return ::build(place, Setting::Errata, above, config);
  }

  YGNodeRef build(YGConfigRef config) const {
    return build(Place::Deep, config);
  }
};

TEST_F(ConfigChangeTrees, a_clone_and_the_tree_it_shares_nodes_with) {
  const YGNodeRef original = laidOut(build(changed));
  const YGNodeRef before = laidOut(build(above));
  const YGNodeRef clone = YGNodeClone(original);
  const YGNodeRef shared = YGNodeGetChild(original, 0);
  change(changed, Setting::Errata);
  const YGNodeRef fresh = laidOut(build(freshChanged));

  layOut(clone);
  expectSameLayout(clone, fresh);
  // The original keeps its nodes and, until its own layout, what it had
  EXPECT_EQ(YGNodeGetChild(original, 0), shared);
  EXPECT_EQ(YGNodeGetOwner(shared), original);
  EXPECT_FALSE(YGNodeIsDirty(original));
  expectSameLayout(original, before);

  layOut(original);
  expectSameLayout(original, fresh);

  // The clone owns the copies its layout made, and no node of the original
  YGNodeFreeRecursive(clone);
  YGNodeFreeRecursive(original);
  YGNodeFreeRecursive(before);
  YGNodeFreeRecursive(fresh);
}

TEST_F(ConfigChangeTrees, a_subtree_moved_to_a_tree_laid_out_after_the_change) {
  const YGNodeRef from = node(above, 200, 200);
  // Removing `moved` resets its own layout, so the box is one level further
  const YGNodeRef moved = append(from, node(above));
  append(append(moved, node(above)), box(changed, Setting::Errata));
  layOut(from);
  const YGNodeRef live = laidOut(node(above, 200, 200));
  change(changed, Setting::Errata);
  layOut(live);
  YGNodeRemoveChild(from, moved);
  append(live, moved);
  layOut(live);

  const YGNodeRef fresh = node(above, 200, 200);
  append(
      append(append(fresh, node(above)), node(above)),
      box(freshChanged, Setting::Errata));
  layOut(fresh);
  expectSameLayout(live, fresh);

  YGNodeFreeRecursive(from);
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

void replaceConfig(YGNodeRef root, YGConfigRef from, YGConfigRef to) {
  if (YGNodeGetConfig(root) == from) {
    YGNodeSetConfig(root, to);
  }
  for (size_t i = 0; i < YGNodeGetChildCount(root); i++) {
    replaceConfig(YGNodeGetChild(root, i), from, to);
  }
}

TEST_F(ConfigChangeTrees, a_new_configuration_equal_to_the_changed_one) {
  const YGNodeRef live = laidOut(build(changed));
  change(changed, Setting::Errata);
  // Equal to what `changed` holds now, not to what the layout used
  replaceConfig(live, changed, freshChanged);
  layOut(live);
  const YGNodeRef fresh = laidOut(build(freshChanged));
  expectSameLayout(live, fresh);

  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

// An equal configuration that no layout has read keeps the cache, and a later
// change of it has to show
TEST_F(ConfigChangeTrees, a_later_change_of_a_new_configuration) {
  const YGConfigRef equal = YGConfigNew();
  const YGNodeRef live = laidOut(build(changed));
  replaceConfig(live, changed, equal);
  change(equal, Setting::Errata);
  layOut(live);
  const YGNodeRef fresh = laidOut(build(freshChanged));
  expectSameLayout(live, fresh);

  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
  YGConfigFree(equal);
}

// The automatic minimum of the item reads the min-content size that an earlier
// layout memoized in the box, before the layout visits the box
TEST_F(ConfigChangeTrees, a_memoized_min_content_size_above_a_changed_one) {
  YGConfigSetErrata(above, YGErrataNone);
  YGConfigSetErrata(changed, YGErrataMaxDimensionOverridesMinDimension);
  const YGNodeRef root = node(above, 100, 100);
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionRow);
  const YGNodeRef item = append(root, node(above));
  YGNodeStyleSetFlexBasis(item, 80);
  YGNodeStyleSetFlexShrink(item, 1);
  const YGNodeRef leaf = append(append(item, node(above)), node(changed));
  // With the erratum a width above the maximum stops at it, else at the minimum
  YGNodeStyleSetWidth(leaf, 70);
  YGNodeStyleSetMinWidth(leaf, 60);
  YGNodeStyleSetMaxWidth(leaf, 40);
  append(root, node(above, 100, 10));
  layOut(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(item), 40);
  YGConfigSetErrata(changed, YGErrataNone);
  layOut(root);
  EXPECT_EQ(YGNodeLayoutGetWidth(item), 60);
  YGNodeFreeRecursive(root);
}

TEST_F(ConfigChangeTrees, a_change_to_a_configuration_no_node_uses) {
  const YGNodeRef root = laidOut(build(above));
  YGNodeSetHasNewLayout(root, false);
  YGNodeSetHasNewLayout(YGNodeGetChild(root, 0), false);
  change(changed, Setting::Errata);
  layOut(root);
  // The root answers from its cache, so nothing below it is laid out again
  EXPECT_FALSE(YGNodeGetHasNewLayout(YGNodeGetChild(root, 0)));
  YGNodeFreeRecursive(root);
}

// The root answers from its cache, also with children that have no layout
TEST_F(ConfigChangeTrees, a_change_of_another_tree_computes_nothing_again) {
  const YGNodeRef root = node(above, 200, 200);
  const YGNodeRef contents = append(root, node(above));
  YGNodeStyleSetDisplay(contents, YGDisplayContents);
  append(contents, node(above, 10, 10));
  const YGNodeRef hidden = append(root, node(above, 10, 10));
  YGNodeStyleSetDisplay(hidden, YGDisplayNone);
  append(append(root, node(above)), node(above, 10, 10));
  const YGNodeRef other = laidOut(build(changed));
  layOut(root);
  change(changed, Setting::Errata);

  YGNodeSetHasNewLayout(YGNodeGetChild(root, 2), false);
  layOut(root);
  EXPECT_FALSE(YGNodeGetHasNewLayout(YGNodeGetChild(root, 2)));
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(other);
}

// Rounding writes nothing at scale 0, so the layout has to write the values
TEST_F(ConfigChangeTrees, a_point_scale_set_to_0_reports_unrounded_values) {
  YGConfigSetPointScaleFactor(above, 0);
  YGConfigSetPointScaleFactor(changed, 1.25f);
  const YGNodeRef root = node(above, 100, 100);
  YGNodeStyleSetBorder(root, YGEdgeLeft, 1);
  const YGNodeRef box = append(root, node(changed, 10.3f, 10.3f));
  const YGNodeRef leaf = append(box, node(changed, 5.3f, 5.3f));
  layOut(root);
  YGConfigSetPointScaleFactor(changed, 0);
  layOut(root);
  EXPECT_EQ(YGNodeLayoutGetLeft(box), 1.0f);
  EXPECT_EQ(YGNodeLayoutGetWidth(box), 10.3f);
  EXPECT_EQ(YGNodeLayoutGetWidth(leaf), 5.3f);
  EXPECT_EQ(YGNodeLayoutGetHeight(leaf), 5.3f);
  YGNodeFreeRecursive(root);
}

// A layout that starts below the root reads a change and keeps the new values
// there, while the nodes above still cache results of the old configuration. A
// 3D layout starts one too
TEST_F(ConfigChangeTrees, a_change_read_by_a_layout_below_the_root_shows) {
  for (const bool with3D : {false, true}) {
    SCOPED_TRACE(testing::Message() << "3D " << with3D);
    const YGConfigRef leafConfig = YGConfigNew();
    auto tree = [this, leafConfig] {
      const YGNodeRef root = node(above, 200);
      const YGNodeRef parent = append(append(root, node(above)), node(above));
      const YGNodeRef middle = append(parent, node(above));
      const YGNodeRef leaf = append(middle, node(leafConfig, 70));
      YGNodeStyleSetMinHeight(leaf, 60);
      YGNodeStyleSetMaxHeight(leaf, 40);
      return root;
    };
    const YGNodeRef live = tree();
    layOut(live);
    YGConfigSetErrata(
        leafConfig,
        static_cast<YGErrata>(
            YGConfigGetErrata(leafConfig) |
            YGErrataMaxDimensionOverridesMinDimension));
    const YGNodeRef middle =
        YGNodeGetChild(YGNodeGetChild(YGNodeGetChild(live, 0), 0), 0);
    if (with3D) {
      YGNodeCalculateLayout3D(
          middle, YGUndefined, YGUndefined, YGUndefined, YGDirectionLTR);
    } else {
      layOut(middle);
    }
    layOut(live);

    const YGNodeRef fresh = tree();
    layOut(fresh);
    expectSameLayout(live, fresh);
    YGNodeFreeRecursive(live);
    YGNodeFreeRecursive(fresh);
    YGConfigFree(leafConfig);
  }
}

// A layout below the root that finds no change under it leaves what the nodes
// above cached
TEST_F(ConfigChangeTrees, a_layout_below_the_root_keeps_the_caches_above) {
  const YGNodeRef root = node(above, 200, 200);
  const YGNodeRef wrapper = append(root, node(above));
  const YGNodeRef item = append(wrapper, node(above, 70, 40));
  const YGNodeRef other = laidOut(node(changed, 10, 10));
  layOut(root);
  // The same request as the one the wrapper makes, so it is answered
  layOut(item);
  layOut(root);
  change(changed, Setting::Errata);
  layOut(item);

  YGNodeSetHasNewLayout(wrapper, false);
  layOut(root);
  EXPECT_FALSE(YGNodeGetHasNewLayout(wrapper));
  YGNodeFreeRecursive(root);
  YGNodeFreeRecursive(other);
}

// A display: contents node has no layout of its own only below another node. As
// the root of a layout, it is laid out, and reads its configuration
TEST_F(ConfigChangeTrees, a_display_contents_root_shows_its_configuration) {
  auto tree = [this] {
    const YGNodeRef root = node(changed, 100, 40);
    YGNodeStyleSetDisplay(root, YGDisplayContents);
    YGNodeStyleSetPadding(root, YGEdgeAll, 10);
    const YGNodeRef item = append(root, node(above));
    YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
    YGNodeStyleSetWidthPercent(item, 50);
    YGNodeStyleSetHeightPercent(item, 50);
    return root;
  };
  const YGNodeRef live = tree();
  layOut(live);
  YGConfigSetErrata(
      changed,
      static_cast<YGErrata>(
          YGConfigGetErrata(changed) |
          YGErrataAbsolutePercentAgainstInnerSize));
  layOut(live);

  const YGNodeRef fresh = tree();
  layOut(fresh);
  expectSameLayout(live, fresh);
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
}

// How many nodes pixel rounding visits in the next layout of `root`
int roundedNodes(YGNodeRef root) {
  using facebook::yoga::Event;
  int count = -1;
  Event::subscribe(
      [&count](YGNodeConstRef, Event::Type type, Event::Data data) {
        if (type == Event::LayoutPassEnd) {
          count = data.get<Event::LayoutPassEnd>().layoutData->roundedNodes;
        }
      });
  layOut(root);
  Event::reset();
  return count;
}

// As React Native does for each new node, a configuration set up before any
// layout read it changes nothing elsewhere
TEST_F(ConfigChangeTrees, setting_up_a_new_configuration_rounds_nothing_again) {
  const YGNodeRef root = laidOut(build(above));
  const int unchanged = roundedNodes(root);
  YGConfigSetPointScaleFactor(changed, 3);
  EXPECT_EQ(roundedNodes(root), unchanged);
  YGNodeFreeRecursive(root);
}

TEST_F(ConfigChangeTrees, setting_up_a_new_configuration_counts_nothing) {
  const uint32_t before = facebook::yoga::configEpoch();
  for (const Setting setting :
       {Setting::Errata,
        Setting::PointScale,
        Setting::WebDefaults,
        Setting::WebFlexBasis}) {
    change(changed, setting);
  }
  EXPECT_EQ(facebook::yoga::configEpoch(), before);

  const YGNodeRef root = laidOut(build(changed));
  YGConfigSetPointScaleFactor(changed, 3);
  // Only the first one: no layout has read the second
  YGConfigSetPointScaleFactor(changed, 1.5f);
  EXPECT_EQ(facebook::yoga::configEpoch(), before + 1);
  YGNodeFreeRecursive(root);
}

// The count goes from its largest value to 1, since 0 marks a stale layout
TEST_F(ConfigChangeTrees, a_change_shows_when_the_count_starts_again) {
  std::atomic<uint32_t>& count = facebook::yoga::gConfigEpoch;
  const uint32_t before = count.load();
  count.store(std::numeric_limits<uint32_t>::max());
  const YGNodeRef live = laidOut(build(changed));
  change(changed, Setting::Errata);
  EXPECT_EQ(count.load(), 1u);
  layOut(live);
  const YGNodeRef fresh = laidOut(build(freshChanged));
  expectSameLayout(live, fresh);
  YGNodeFreeRecursive(live);
  YGNodeFreeRecursive(fresh);
  count.store(before);
}

} // namespace

// The check a clone makes after a config change reads the nodes it shares with
// its source, which another thread may be cloning, and writes none of them
TEST(YogaTest, config_check_of_a_clone_writes_no_shared_node) {
  const YGConfigRef other = YGConfigNew();
  const YGNodeRef unrelated = node(other, 10, 10);
  const YGNodeRef original = YGNodeNew();
  YGNodeStyleSetWidth(original, 100);
  const YGNodeRef child = append(original, YGNodeNew());
  layOut(original);
  layOut(unrelated);
  YGConfigSetErrata(other, YGErrataAll);
  const YGNodeRef clone = YGNodeClone(original);
  const uint32_t stamp =
      facebook::yoga::resolveRef(child)->getLayout().configVersion;

  layOut(clone);

  // The clone was checked, so the walk reached the child it shares
  ASSERT_NE(
      facebook::yoga::resolveRef(clone)->getLayout().configVersion, stamp);
  EXPECT_EQ(
      facebook::yoga::resolveRef(child)->getLayout().configVersion, stamp);
  YGNodeFree(clone);
  YGNodeFreeRecursive(original);
  YGNodeFree(unrelated);
  YGConfigFree(other);
}
