/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// How often the nodes of a nested tree are laid out or measured.
// against_upstream.py builds it with each engine.
//
//   visits <errata, -1 for the default> <shape 0..7> <depth>
//
// Each level holds the next one, a leaf and a text leaf. Three layouts: of the
// new tree at width 600, again after the deepest text changes, and at width
// 500. Prints the visits of each, then a hash of the boxes after each.

#include <yoga/Yoga.h>
#include <yoga/event/event.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using facebook::yoga::Event;
using facebook::yoga::LayoutType;

namespace {

long visits = 0;

YGSize measureText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  const float full = 37.0f +
      static_cast<float>(reinterpret_cast<uintptr_t>(YGNodeGetContext(node)));
  if (widthMode != YGMeasureModeUndefined && width < full) {
    const int lines = static_cast<int>(full / (width > 1 ? width : 1)) + 1;
    return {width, 11.0f * static_cast<float>(lines)};
  }
  return {full, 11.0f};
}

struct Tree {
  YGConfigRef config;
  int shape;
  YGNodeRef deepest = nullptr;

  YGNodeRef leaf(float height) const {
    const auto node = YGNodeNewWithConfig(config);
    YGNodeStyleSetHeight(node, height);
    YGNodeStyleSetWidth(node, 5);
    return node;
  }

  YGNodeRef text(size_t characters) const {
    const auto node = YGNodeNewWithConfig(config);
    YGNodeSetContext(node, reinterpret_cast<void*>(characters));
    YGNodeSetMeasureFunc(node, measureText);
    return node;
  }

  void baselineRow(YGNodeRef node) const {
    YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(node, YGAlignBaseline);
  }

  YGNodeRef build(int depth, int level) {
    const auto node = YGNodeNewWithConfig(config);
    const int kind = shape == 5 ? level % 3 : shape;
    const auto kid =
        depth == 0 ? (deepest = text(level)) : build(depth - 1, level + 1);
    const auto sibling = leaf(static_cast<float>(13 + 3 * (level % 4)));
    const auto words = text(level % 7);
    YGNodeStyleSetPadding(node, YGEdgeTop, static_cast<float>(1 + level % 3));
    switch (kind) {
      case 0:
        baselineRow(node);
        break;
      case 1:
        baselineRow(node);
        YGNodeStyleSetFlexWrap(node, YGWrapWrap);
        break;
      case 2:
        if (level % 2 != 0) {
          baselineRow(node);
        }
        break;
      case 3:
        YGNodeStyleSetDisplay(node, YGDisplayGrid);
        YGNodeStyleSetAlignItems(node, YGAlignBaseline);
        YGNodeStyleSetGridTemplateColumnsCount(node, 2);
        YGNodeStyleSetGridTemplateColumn(node, 0, YGGridTrackTypeAuto, 0);
        YGNodeStyleSetGridTemplateColumn(node, 1, YGGridTrackTypeAuto, 0);
        break;
      case 4:
      case 6:
        YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
        if (kind == 6) {
          YGNodeStyleSetFlexWrap(node, YGWrapWrap);
        }
        YGNodeStyleSetAlignItems(
            node, level == 0 ? YGAlignBaseline : YGAlignStretch);
        break;
      case 7:
        baselineRow(node);
        YGNodeStyleSetMinHeightPercent(node, 50);
        YGNodeStyleSetFlexShrink(node, 1);
        break;
    }
    if (kind != 3) {
      YGNodeStyleSetFlexShrink(kid, 1);
    }
    YGNodeInsertChild(node, kid, 0);
    YGNodeInsertChild(node, sibling, 1);
    YGNodeInsertChild(node, words, 2);
    return node;
  }
};

// FNV-1a over the bits of every box, in tree order
void hashBoxes(YGNodeConstRef node, uint64_t& hash) {
  const float box[] = {
      YGNodeLayoutGetLeft(node),
      YGNodeLayoutGetTop(node),
      YGNodeLayoutGetWidth(node),
      YGNodeLayoutGetHeight(node)};
  unsigned char bytes[sizeof(box)];
  std::memcpy(bytes, box, sizeof(box));
  for (const unsigned char byte : bytes) {
    hash = (hash ^ byte) * 1099511628211u;
  }
  const size_t count = YGNodeGetChildCount(node);
  for (size_t i = 0; i < count; i++) {
    hashBoxes(YGNodeGetChild(const_cast<YGNodeRef>(node), i), hash);
  }
}

} // namespace

int main(int argc, char** argv) {
  if (argc != 4) {
    std::fprintf(stderr, "usage: visits <errata> <shape> <depth>\n");
    return 2;
  }
  const long errata = std::strtol(argv[1], nullptr, 0);
  Event::subscribe([](YGNodeConstRef, Event::Type type, Event::Data data) {
    if (type == Event::NodeLayout) {
      const auto kind = data.get<Event::NodeLayout>().layoutType;
      if (kind == LayoutType::kLayout || kind == LayoutType::kMeasure) {
        visits++;
      }
    }
  });
  const auto config = YGConfigNew();
  if (errata >= 0) {
    YGConfigSetErrata(config, static_cast<YGErrata>(errata));
  }
  Tree tree{config, std::atoi(argv[2])};
  const auto root = tree.build(std::atoi(argv[3]), 0);

  long counts[3];
  uint64_t hashes[3];
  for (int step = 0; step < 3; step++) {
    if (step == 1) {
      YGNodeSetContext(tree.deepest, reinterpret_cast<void*>(size_t{90}));
      YGNodeMarkDirty(tree.deepest);
    }
    visits = 0;
    YGNodeCalculateLayout(
        root, step == 2 ? 500.0f : 600.0f, YGUndefined, YGDirectionLTR);
    counts[step] = visits;
    hashes[step] = 14695981039346656037u;
    hashBoxes(root, hashes[step]);
  }
  std::printf(
      "%ld %ld %ld %016llx %016llx %016llx\n",
      counts[0],
      counts[1],
      counts[2],
      static_cast<unsigned long long>(hashes[0]),
      static_cast<unsigned long long>(hashes[1]),
      static_cast<unsigned long long>(hashes[2]));
  YGNodeFreeRecursive(root);
  YGConfigFree(config);
  return 0;
}
