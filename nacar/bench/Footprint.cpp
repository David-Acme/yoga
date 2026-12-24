/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Memory footprint of the layout core. Prints the size and alignment of the
// types a node owns, and the heap bytes of the scenario trees (flat, nested,
// text at 200 and 10 000 nodes) and of the text tree whose leaves also set the
// min-content, baseline and dirtied callbacks, measured with a counting
// operator new. Each
// allocation carries its requested size in a header, so the live bytes are
// exact after every free, not estimated.
//
//   nacar-footprint
//
// The trees are built as in Scenarios.cpp. The tree is not laid out before the
// first table, and the layout table lays out each tree once.

#include <yoga/Yoga.h>
#include <yoga/config/Config.h>
#include <yoga/node/CachedMeasurement.h>
#include <yoga/node/LayoutResults.h>
#include <yoga/node/Node.h>
#include <yoga/node/NodeRareData.h>
#include <yoga/style/GridStyle.h>
#include <yoga/style/GridTrackSize.h>
#include <yoga/style/Style.h>
#include <yoga/style/StyleValueHandle.h>
#include <yoga/style/StyleValuePool.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables,
// cppcoreguidelines-no-malloc)
namespace {

constexpr std::size_t kHeader = 16;

std::size_t gLiveBytes = 0;
std::size_t gPeakBytes = 0;
std::size_t gTotalAllocations = 0;
std::size_t gTotalBytes = 0;

void* allocateCounted(std::size_t size) {
  void* block = std::malloc(size + kHeader);
  if (block == nullptr) {
    throw std::bad_alloc{};
  }
  *static_cast<std::size_t*>(block) = size;
  gLiveBytes += size;
  gTotalAllocations += 1;
  gTotalBytes += size;
  gPeakBytes = std::max(gPeakBytes, gLiveBytes);
  return static_cast<char*>(block) + kHeader;
}

void deallocateCounted(void* memory) noexcept {
  if (memory == nullptr) {
    return;
  }
  void* block = static_cast<char*>(memory) - kHeader;
  gLiveBytes -= *static_cast<std::size_t*>(block);
  std::free(block);
}

} // namespace
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables,
// cppcoreguidelines-no-malloc)

void* operator new(std::size_t size) {
  return allocateCounted(size);
}

void* operator new[](std::size_t size) {
  return allocateCounted(size);
}

void operator delete(void* memory) noexcept {
  deallocateCounted(memory);
}

void operator delete[](void* memory) noexcept {
  deallocateCounted(memory);
}

void operator delete(void* memory, std::size_t /*size*/) noexcept {
  deallocateCounted(memory);
}

void operator delete[](void* memory, std::size_t /*size*/) noexcept {
  deallocateCounted(memory);
}

namespace {

using namespace facebook::yoga;

enum class Shape { Flat, Nested, Text, TextCallbacks };

constexpr std::size_t kFanout = 8;
constexpr float kCharWidth = 7.0f;
constexpr float kLineHeight = 18.0f;
constexpr float kRootWidth = 1080.0f;

YGSize measureText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  const float natural = static_cast<float>(reinterpret_cast<std::uintptr_t>(
                            YGNodeGetContext(node))) *
      kCharWidth;
  if (widthMode == YGMeasureModeUndefined) {
    return YGSize{.width = natural, .height = kLineHeight};
  }
  const float available =
      widthMode == YGMeasureModeExactly ? width : std::min(width, natural);
  const float lines =
      std::max(1.0f, std::ceil(natural / std::max(width, kCharWidth)));
  return YGSize{.width = available, .height = lines * kLineHeight};
}

float baselineAtBottom(YGNodeConstRef /*node*/, float /*width*/, float height) {
  return height;
}

void ignoreDirtied(YGNodeConstRef /*node*/) {}

void styleLeaf(YGNodeRef leaf, std::size_t index, Shape shape) {
  if (shape == Shape::Text || shape == Shape::TextCallbacks) {
    if (shape == Shape::TextCallbacks) {
      YGNodeSetMinContentMeasureFunc(leaf, measureText);
      YGNodeSetBaselineFunc(leaf, baselineAtBottom);
      YGNodeSetDirtiedFunc(leaf, ignoreDirtied);
    }
    YGNodeSetMeasureFunc(leaf, measureText);
    YGNodeSetContext(
        leaf,
        reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(8 + (index * 37) % 60)));
    YGNodeStyleSetMargin(leaf, YGEdgeAll, 2.0f);
    return;
  }
  YGNodeStyleSetWidth(leaf, 40.0f + static_cast<float>(index % 4) * 10.0f);
  YGNodeStyleSetHeight(leaf, 16.0f + static_cast<float>(index % 3) * 4.0f);
  if (index % 6 == 0) {
    YGNodeStyleSetFlexGrow(leaf, 1.0f);
  }
}

void buildFlat(YGNodeRef& root, std::vector<YGNodeRef>& leaves, std::size_t n) {
  root = YGNodeNew();
  YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
  for (std::size_t i = 1; i < n; ++i) {
    YGNodeRef leaf = YGNodeNew();
    YGNodeStyleSetHeight(leaf, 20.0f + static_cast<float>(i % 5) * 4.0f);
    YGNodeStyleSetMargin(leaf, YGEdgeBottom, 2.0f);
    if (i % 9 == 0) {
      YGNodeStyleSetFlexGrow(leaf, 1.0f);
    }
    YGNodeInsertChild(root, leaf, i - 1);
    leaves.push_back(leaf);
  }
}

void buildNested(
    YGNodeRef& root,
    std::vector<YGNodeRef>& leaves,
    std::size_t n,
    Shape shape) {
  struct Pending {
    YGNodeRef node;
    std::size_t depth;
  };
  root = YGNodeNew();
  std::vector<Pending> queue;
  queue.reserve(n);
  queue.push_back(Pending{.node = root, .depth = 0});
  std::size_t created = 1;
  std::size_t next = 0;
  while (created < n) {
    const Pending parent = queue[next++];
    const bool isColumn = parent.depth % 2 == 0;
    YGNodeStyleSetFlexDirection(
        parent.node, isColumn ? YGFlexDirectionColumn : YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(parent.node, isColumn ? YGWrapNoWrap : YGWrapWrap);
    YGNodeStyleSetPadding(parent.node, YGEdgeAll, 4.0f);
    YGNodeStyleSetGap(parent.node, YGGutterAll, 2.0f);
    for (std::size_t k = 0; k < kFanout && created < n; ++k, ++created) {
      YGNodeRef child = YGNodeNew();
      YGNodeInsertChild(parent.node, child, k);
      queue.push_back(Pending{.node = child, .depth = parent.depth + 1});
    }
  }
  for (std::size_t i = next; i < queue.size(); ++i) {
    styleLeaf(queue[i].node, i - next, shape);
    leaves.push_back(queue[i].node);
  }
}

struct Tree {
  YGNodeRef root = nullptr;
  std::vector<YGNodeRef> leaves;
};

const char* shapeName(Shape shape) {
  switch (shape) {
    case Shape::Flat:
      return "flat";
    case Shape::Nested:
      return "nested";
    case Shape::Text:
      return "text";
    case Shape::TextCallbacks:
      return "text+callbacks";
  }
  return "";
}

// Bytes of child lists (their capacity) and of nodes, summed over the tree.
void tally(YGNodeRef node, std::size_t& nodes, std::size_t& childListBytes) {
  ++nodes;
  const auto& children = resolveRef(node)->getChildren();
  childListBytes += children.capacity() * sizeof(Node*);
  for (Node* child : children) {
    tally(child, nodes, childListBytes);
  }
}

void printSizes() {
  std::printf("## Type sizes (x86-64, LP64)\n\n");
  std::printf("| Type | Size | Alignment |\n| --- | ---: | ---: |\n");
#define NACAR_ROW(Type) \
  std::printf("| %s | %zu | %zu |\n", #Type, sizeof(Type), alignof(Type))
  NACAR_ROW(Node);
  NACAR_ROW(NodeRareData);
  NACAR_ROW(Style);
  NACAR_ROW(LayoutResults);
  NACAR_ROW(CachedMeasurement);
  NACAR_ROW(StyleValuePool);
  NACAR_ROW(StyleValueHandle);
  NACAR_ROW(Config);
  NACAR_ROW(GridStyleStorage);
  NACAR_ROW(GridStyle);
  NACAR_ROW(GridTrackSize);
#undef NACAR_ROW
  std::printf(
      "\nmeasurement caches inside LayoutResults: %zu entries of %zu bytes, "
      "plus cachedLayout: %zu bytes\n",
      static_cast<std::size_t>(LayoutResults::MaxCachedMeasurements),
      sizeof(CachedMeasurement),
      sizeof(CachedMeasurement) * LayoutResults::MaxCachedMeasurements +
          sizeof(CachedMeasurement));
}

void printHeap() {
  std::printf("\n## Heap bytes of a built tree\n\n");
  std::printf(
      "| Shape | Nodes | Live heap bytes | Node objects | Child lists "
      "(capacity) | Other | Heap per node | Child-list bytes per node |\n");
  std::printf("| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n");
  for (Shape shape :
       {Shape::Flat, Shape::Nested, Shape::Text, Shape::TextCallbacks}) {
    for (std::size_t nodes : {std::size_t{200}, std::size_t{10000}}) {
      Tree tree;
      tree.leaves.reserve(nodes);
      const std::size_t before = gLiveBytes;
      if (shape == Shape::Flat) {
        buildFlat(tree.root, tree.leaves, nodes);
      } else {
        buildNested(tree.root, tree.leaves, nodes, shape);
      }
      const std::size_t live = gLiveBytes - before;
      std::size_t counted = 0;
      std::size_t childBytes = 0;
      tally(tree.root, counted, childBytes);
      const std::size_t nodeBytes = counted * sizeof(Node);
      std::printf(
          "| %s | %zu | %zu | %zu | %zu | %zu | %.1f | %.1f |\n",
          shapeName(shape),
          counted,
          live,
          nodeBytes,
          childBytes,
          live - nodeBytes - childBytes,
          static_cast<double>(live) / static_cast<double>(counted),
          static_cast<double>(childBytes) / static_cast<double>(counted));
      YGNodeFreeRecursive(tree.root);
    }
  }
}

void printLayoutTransients() {
  std::printf(
      "\n## Layout allocations and transient peak (one full layout)\n\n");
  std::printf(
      "| Shape | Nodes | Allocations in the layout | Bytes requested | Peak "
      "above the built tree |\n");
  std::printf("| --- | ---: | ---: | ---: | ---: |\n");
  for (Shape shape : {Shape::Flat, Shape::Nested, Shape::Text}) {
    for (std::size_t nodes : {std::size_t{200}, std::size_t{10000}}) {
      Tree tree;
      tree.leaves.reserve(nodes);
      if (shape == Shape::Flat) {
        buildFlat(tree.root, tree.leaves, nodes);
      } else {
        buildNested(tree.root, tree.leaves, nodes, shape);
      }
      const std::size_t liveBefore = gLiveBytes;
      const std::size_t allocationsBefore = gTotalAllocations;
      const std::size_t bytesBefore = gTotalBytes;
      gPeakBytes = gLiveBytes;
      YGNodeCalculateLayout(tree.root, kRootWidth, YGUndefined, YGDirectionLTR);
      std::printf(
          "| %s | %zu | %zu | %zu | %zu |\n",
          shapeName(shape),
          nodes,
          gTotalAllocations - allocationsBefore,
          gTotalBytes - bytesBefore,
          gPeakBytes - liveBefore);
      YGNodeFreeRecursive(tree.root);
    }
  }
}

} // namespace

int main() {
  printSizes();
  printHeap();
  printLayoutTransients();
  return 0;
}

void* operator new(std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
  try {
    return allocateCounted(size);
  } catch (...) {
    return nullptr;
  }
}

void* operator new[](std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
  try {
    return allocateCounted(size);
  } catch (...) {
    return nullptr;
  }
}

void operator delete(void* memory, const std::nothrow_t& /*tag*/) noexcept {
  deallocateCounted(memory);
}

void operator delete[](void* memory, const std::nothrow_t& /*tag*/) noexcept {
  deallocateCounted(memory);
}
