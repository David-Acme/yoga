/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Trees with no node in common may be laid out and configured on different
// threads. The count of config changes is one for the process, and a layout
// marks each config it reads, so ThreadSanitizer checks both here.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <thread>
#include <vector>

namespace {

constexpr int kThreads = 4;
constexpr int kRounds = 200;

// root > box > item > leaf, the box of 30 points under a config of its own. Its
// item is 30 wide with the default errata and 50, its content, without them
YGNodeRef build(YGConfigRef above, YGConfigRef below) {
  const YGNodeRef root = YGNodeNewWithConfig(above);
  const YGNodeRef box = YGNodeNewWithConfig(below);
  YGNodeStyleSetWidth(box, 30);
  YGNodeStyleSetHeight(box, 20);
  YGNodeStyleSetFlexDirection(box, YGFlexDirectionRow);
  const YGNodeRef item = YGNodeNewWithConfig(below);
  YGNodeStyleSetFlexShrink(item, 1);
  const YGNodeRef leaf = YGNodeNewWithConfig(below);
  YGNodeStyleSetWidth(leaf, 50);
  YGNodeInsertChild(item, leaf, 0);
  YGNodeInsertChild(box, item, 0);
  YGNodeInsertChild(root, box, 0);
  return root;
}

float itemWidth(YGNodeRef root) {
  return YGNodeLayoutGetWidth(YGNodeGetChild(YGNodeGetChild(root, 0), 0));
}

void layOut(YGNodeRef root) {
  YGNodeCalculateLayout(root, 100, 100, YGDirectionLTR);
}

void setErrata(YGConfigRef config, int round, YGErrata defaults) {
  YGConfigSetErrata(config, round % 2 == 0 ? YGErrataNone : defaults);
}

float expected(int round) {
  return round % 2 == 0 ? 50.0f : 30.0f;
}

TEST(YGConfigThreadsTest, each_thread_changes_the_configs_of_its_own_tree) {
  std::vector<std::thread> threads;
  for (int i = 0; i < kThreads; i++) {
    threads.emplace_back([] {
      const YGConfigRef above = YGConfigNew();
      const YGConfigRef below = YGConfigNew();
      const YGErrata defaults = YGConfigGetErrata(below);
      const YGNodeRef root = build(above, below);
      for (int round = 0; round < kRounds; round++) {
        setErrata(below, round, defaults);
        layOut(root);
        EXPECT_EQ(itemWidth(root), expected(round));
      }
      YGNodeFreeRecursive(root);
      YGConfigFree(above);
      YGConfigFree(below);
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }
}

TEST(YGConfigThreadsTest, trees_that_share_a_config_are_laid_out_at_once) {
  const YGConfigRef above = YGConfigNew();
  const YGConfigRef below = YGConfigNew();
  const YGErrata defaults = YGConfigGetErrata(below);
  std::vector<YGNodeRef> roots;
  for (int i = 0; i < kThreads; i++) {
    roots.push_back(build(above, below));
  }
  for (int round = 0; round < kRounds / 4; round++) {
    // No thread lays out while the config changes
    setErrata(below, round, defaults);
    std::vector<std::thread> threads;
    for (const YGNodeRef root : roots) {
      threads.emplace_back([root] { layOut(root); });
    }
    for (std::thread& thread : threads) {
      thread.join();
    }
    for (const YGNodeRef root : roots) {
      EXPECT_EQ(itemWidth(root), expected(round));
    }
  }
  for (const YGNodeRef root : roots) {
    YGNodeFreeRecursive(root);
  }
  YGConfigFree(above);
  YGConfigFree(below);
}

// A change to another tree's config makes each clone check the nodes it shares
// with the source, which it may only read
TEST(YGConfigThreadsTest, clones_that_share_nodes_check_them_at_once) {
  const YGConfigRef above = YGConfigNew();
  const YGConfigRef below = YGConfigNew();
  const YGConfigRef other = YGConfigNew();
  const YGErrata defaults = YGConfigGetErrata(other);
  const YGNodeRef source = build(above, below);
  const YGNodeRef unrelated = build(other, other);
  layOut(source);
  for (int round = 0; round < kRounds / 4; round++) {
    layOut(unrelated);
    setErrata(other, round, defaults);
    std::vector<YGNodeRef> clones;
    for (int i = 0; i < kThreads; i++) {
      clones.push_back(YGNodeClone(source));
    }
    std::vector<std::thread> threads;
    for (const YGNodeRef clone : clones) {
      threads.emplace_back([clone] { layOut(clone); });
    }
    for (std::thread& thread : threads) {
      thread.join();
    }
    for (const YGNodeRef clone : clones) {
      EXPECT_EQ(itemWidth(clone), 30.0f);
      YGNodeFree(clone);
    }
  }
  YGNodeFreeRecursive(source);
  YGNodeFreeRecursive(unrelated);
  YGConfigFree(above);
  YGConfigFree(below);
  YGConfigFree(other);
}

} // namespace
