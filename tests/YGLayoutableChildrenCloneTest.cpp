/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>
#include <string>
#include <vector>

namespace {

struct Placed {
  std::string name;
  float left;
};

using Builder = YGNodeRef (*)(YGConfigRef);

YGNodeRef cloneWithCallback(YGNodeConstRef node, YGNodeConstRef, size_t) {
  return YGNodeClone(node);
}

YGNodeRef named(const char* name, YGNodeRef node) {
  YGNodeSetContext(node, const_cast<char*>(name));
  return node;
}

YGNodeRef leaf(const char* name, float width) {
  YGNodeRef node = named(name, YGNodeNew());
  YGNodeStyleSetWidth(node, width);
  YGNodeStyleSetHeight(node, 10);
  return node;
}

YGNodeRef contents(const char* name) {
  YGNodeRef node = named(name, YGNodeNew());
  YGNodeStyleSetDisplay(node, YGDisplayContents);
  return node;
}

YGNodeRef row(YGConfigRef config) {
  YGNodeRef node = config ? YGNodeNewWithConfig(config) : YGNodeNew();
  YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
  YGNodeStyleSetWidth(node, 300);
  YGNodeStyleSetHeight(node, 10);
  return node;
}

// P = [A (display: contents: a1, a2), B]
YGNodeRef buildFlat(YGConfigRef config) {
  YGNodeRef root = row(config);
  YGNodeRef a = contents("A");
  YGNodeInsertChild(a, leaf("a1", 10), 0);
  YGNodeInsertChild(a, leaf("a2", 20), 1);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(root, leaf("B", 40), 1);
  return root;
}

// P = [A (display: contents: [A' (display: contents: a1), a2]), B]
YGNodeRef buildNested(YGConfigRef config) {
  YGNodeRef root = row(config);
  YGNodeRef a = contents("A");
  YGNodeRef inner = contents("A'");
  YGNodeInsertChild(inner, leaf("a1", 10), 0);
  YGNodeInsertChild(a, inner, 0);
  YGNodeInsertChild(a, leaf("a2", 20), 1);
  YGNodeInsertChild(root, a, 0);
  YGNodeInsertChild(root, leaf("B", 40), 1);
  return root;
}

// P = [B, A (display: contents: a1, a2)], the shared contents node is last
YGNodeRef buildSharedLast(YGConfigRef config) {
  YGNodeRef root = row(config);
  YGNodeRef a = contents("A");
  YGNodeInsertChild(a, leaf("a1", 10), 0);
  YGNodeInsertChild(a, leaf("a2", 20), 1);
  YGNodeInsertChild(root, leaf("B", 40), 0);
  YGNodeInsertChild(root, a, 1);
  return root;
}

std::vector<Placed> placedChildren(YGNodeRef node) {
  std::vector<Placed> placed;
  for (auto child : facebook::yoga::resolveRef(node)->getLayoutChildren()) {
    placed.push_back(
        {static_cast<const char*>(child->getContext()),
         YGNodeLayoutGetLeft(child)});
  }
  return placed;
}

void expectPlaced(
    const std::vector<Placed>& actual,
    const std::vector<Placed>& expected) {
  ASSERT_EQ(actual.size(), expected.size());
  for (size_t i = 0; i < expected.size(); ++i) {
    EXPECT_EQ(actual[i].name, expected[i].name) << "layout child " << i;
    EXPECT_FLOAT_EQ(actual[i].left, expected[i].left)
        << "layout child " << i << " (" << expected[i].name << ")";
  }
}

// Lays out the original, clones it, inserts C (width 30) into the clone at
// `index`, and lays out the clone. The clone shares the display: contents
// children with the original, whose owner is still the original.
void runScenario(Builder build, size_t index, const std::vector<Placed>& expected) {
  for (bool withCallback : {false, true}) {
    SCOPED_TRACE(withCallback ? "with clone callback" : "without clone callback");
    YGConfigRef config = nullptr;
    if (withCallback) {
      config = YGConfigNew();
      YGConfigSetCloneNodeFunc(config, cloneWithCallback);
    }

    YGNodeRef original = build(config);
    YGNodeCalculateLayout(original, YGUndefined, YGUndefined, YGDirectionLTR);
    const auto before = placedChildren(original);
    const auto originalChildCount = YGNodeGetChildCount(original);

    YGNodeRef clone = YGNodeClone(original);
    YGNodeInsertChild(clone, leaf("C", 30), index);
    YGNodeCalculateLayout(clone, YGUndefined, YGUndefined, YGDirectionLTR);

    expectPlaced(placedChildren(clone), expected);
    expectPlaced(placedChildren(original), before);
    EXPECT_EQ(YGNodeGetChildCount(original), originalChildCount);

    YGNodeFreeRecursive(original);
    YGNodeFreeRecursive(clone);
    if (config) {
      YGConfigFree(config);
    }
  }
}

} // namespace

TEST(YogaTest, layoutable_children_shared_contents_after_clone_insertion) {
  runScenario(
      buildFlat,
      1,
      {{"a1", 0}, {"a2", 10}, {"C", 30}, {"B", 60}});
}

TEST(YogaTest, layoutable_children_nested_shared_contents_after_clone_insertion) {
  runScenario(
      buildNested,
      1,
      {{"a1", 0}, {"a2", 10}, {"C", 30}, {"B", 60}});
}

TEST(YogaTest, layoutable_children_shared_last_contents_after_clone_insertion) {
  runScenario(
      buildSharedLast,
      1,
      {{"B", 0}, {"C", 40}, {"a1", 70}, {"a2", 80}});
}
