/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <functional>
#include <string>
#include <vector>

namespace facebook::yoga::test {

namespace {

struct Tree {
  YGConfigRef config = nullptr;
  YGNodeRef root = nullptr;
  std::vector<YGNodeRef> nodes;
  std::vector<YGNodeRef> detached;

  ~Tree() {
    YGNodeFreeRecursive(root);
    for (YGNodeRef node : detached) {
      YGNodeFree(node);
    }
  }
};

Tree makeTree(YGConfigRef config) {
  Tree tree;
  tree.config = config;
  tree.root = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(tree.root, 300);
  YGNodeStyleSetHeight(tree.root, 200);
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionRow);
  tree.nodes.push_back(tree.root);

  YGNodeRef c1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(c1, 60);
  YGNodeRef c2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(c2, 80);
  YGNodeRef c3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMinWidth(c3, 50);
  YGNodeStyleSetMaxWidth(c3, 90);
  YGNodeRef c4 = YGNodeNewWithConfig(config);
  YGNodeStyleSetPositionType(c4, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(c4, YGEdgeLeft, 5);
  YGNodeStyleSetPosition(c4, YGEdgeTop, 5);
  YGNodeStyleSetWidth(c4, 20);
  YGNodeStyleSetHeight(c4, 20);

  for (YGNodeRef child : {c1, c2, c3, c4}) {
    YGNodeInsertChild(tree.root, child, YGNodeGetChildCount(tree.root));
    tree.nodes.push_back(child);
  }
  return tree;
}

std::vector<float> layoutAt(Tree& tree, float width, float height) {
  YGNodeCalculateLayout(tree.root, width, height, YGDirectionLTR);
  std::vector<float> values;
  for (YGNodeRef node : tree.nodes) {
    values.push_back(YGNodeLayoutGetLeft(node));
    values.push_back(YGNodeLayoutGetTop(node));
    values.push_back(YGNodeLayoutGetWidth(node));
    values.push_back(YGNodeLayoutGetHeight(node));
  }
  return values;
}

using Mutation = std::function<void(YGConfigRef, Tree&)>;

void expectSameAsFreshTree(const std::string& name, const Mutation& mutate) {
  SCOPED_TRACE(name);
  constexpr float kFirstWidth = 300;
  constexpr float kFirstHeight = 200;
  constexpr float kSecondWidth = 420;
  constexpr float kSecondHeight = 160;

  YGConfigRef liveConfig = YGConfigNew();
  std::vector<float> live;
  {
    Tree tree = makeTree(liveConfig);
    layoutAt(tree, kFirstWidth, kFirstHeight);
    mutate(liveConfig, tree);
    live = layoutAt(tree, kSecondWidth, kSecondHeight);
  }
  YGConfigFree(liveConfig);

  YGConfigRef freshConfig = YGConfigNew();
  std::vector<float> fresh;
  {
    Tree tree = makeTree(freshConfig);
    mutate(freshConfig, tree);
    fresh = layoutAt(tree, kSecondWidth, kSecondHeight);
  }
  YGConfigFree(freshConfig);

  EXPECT_EQ(live, fresh);
}

} // namespace

TEST(StyleMemoTest, layout_after_input_change_matches_fresh_tree) {
  const std::vector<std::pair<std::string, Mutation>> mutations = {
      {"no change", [](YGConfigRef, Tree&) {}},
      {"flexGrow on a flexible child",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetFlexGrow(t.nodes[2], 1); }},
      {"flex on a fixed-width child",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetFlex(t.nodes[2], 2); }},
      {"flexShrink to zero",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetFlexShrink(t.nodes[1], 0); }},
      {"flexBasis points",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetFlexBasis(t.nodes[1], 50); }},
      {"flexBasis percent",
       [](YGConfigRef, Tree& t) {
         YGNodeStyleSetFlexBasisPercent(t.nodes[1], 30);
       }},
      {"flexBasis auto",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetFlexBasisAuto(t.nodes[1]); }},
      {"width of a fixed child",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetWidth(t.nodes[2], 120); }},
      {"min and max width",
       [](YGConfigRef, Tree& t) {
         YGNodeStyleSetMinWidth(t.nodes[3], 40);
         YGNodeStyleSetMaxWidth(t.nodes[3], 95);
       }},
      {"position type absolute",
       [](YGConfigRef, Tree& t) {
         YGNodeStyleSetPositionType(t.nodes[1], YGPositionTypeAbsolute);
       }},
      {"root flexGrow is ignored",
       [](YGConfigRef, Tree& t) { YGNodeStyleSetFlexGrow(t.root, 3); }},
      {"direction",
       [](YGConfigRef, Tree& t) {
         YGNodeStyleSetDirection(t.root, YGDirectionRTL);
       }},
      {"errata",
       [](YGConfigRef config, Tree&) {
         YGConfigSetErrata(config, YGErrataNone);
       }},
      {"point scale factor",
       [](YGConfigRef config, Tree&) {
         YGConfigSetPointScaleFactor(config, 0.5f);
       }},
      {"child removed",
       [](YGConfigRef, Tree& t) {
         YGNodeRef removed = t.nodes[2];
         YGNodeRemoveChild(t.root, removed);
         t.nodes.erase(t.nodes.begin() + 2);
         t.detached.push_back(removed);
       }},
      {"child inserted",
       [](YGConfigRef config, Tree& t) {
         YGNodeRef added = YGNodeNewWithConfig(config);
         YGNodeStyleSetFlexGrow(added, 1);
         YGNodeInsertChild(t.root, added, 1);
         t.nodes.insert(t.nodes.begin() + 2, added);
       }},
  };

  for (const auto& [name, mutate] : mutations) {
    expectSameAsFreshTree(name, mutate);
  }
}

} // namespace facebook::yoga::test
