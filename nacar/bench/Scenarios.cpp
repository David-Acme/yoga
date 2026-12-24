/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Deterministic layout scenarios for cachegrind. One process runs one scenario:
//
//   valgrind --tool=cachegrind --cache-sim=no --instr-at-start=no
//     <build>/nacar/bench/nacar-bench <shape> <nodes> <operation> [--stats]
//
// shape: flat | nested | text | list | grid-flat | grid-dense | grid-nested |
// grid-text | lanes-flat | lanes-text, and static- before flat, nested or list.
// operation: full | leaf-size | leaf-style | no-change | root-resize |
// clone-leaf | grow-whole | grow-fraction
//
// clone-leaf is leaf-size on a new root and a new path down to the leaf, with
// the rest shared with the tree before. grow-whole and grow-fraction make a
// leaf taller by 20 and by 20.5 points, so what follows it moves by a whole
// number of pixels or by a fraction of one.
//
// A static- tree is the same one with `position: static` below the root, which
// is then the containing block of every node.
//
// The tree is built and laid out once before the counted region, so `full`
// counts the first layout and every other operation counts only the change and
// the relayout that follows it.

#include <valgrind/cachegrind.h>

#include <yoga/Yoga.h>
#include <yoga/event/event.h>
#include <yoga/node/CachedMeasurement.h>
#include <yoga/node/LayoutResults.h>
#include <yoga/node/Node.h>
#include <yoga/style/Style.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

std::size_t gAllocations = 0;
std::size_t gAllocatedBytes = 0;

} // namespace

void* operator new(std::size_t size) {
  ++gAllocations;
  gAllocatedBytes += size;
  if (void* memory = std::malloc(size == 0 ? 1 : size)) {
    return memory;
  }
  throw std::bad_alloc{};
}

void operator delete(void* memory) noexcept {
  std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
  std::free(memory);
}

namespace {

enum class Shape {
  Flat,
  Nested,
  Text,
  List,
  Percent,
  GridFlat,
  GridDense,
  GridNested,
  GridText,
  LanesFlat,
  LanesText
};

enum class Operation {
  Full,
  LeafSize,
  LeafStyle,
  NoChange,
  RootResize,
  CloneLeaf,
  GrowWhole,
  GrowFraction,
  OwnerNoise
};

struct Options {
  Shape shape = Shape::Flat;
  std::size_t nodes = 0;
  Operation operation = Operation::Full;
  bool isStatic = false;
  bool stats = false;
};

struct Tree {
  YGNodeRef root = nullptr;
  std::vector<YGNodeRef> leaves;
  // The new path of clone-leaf, root first
  std::vector<YGNodeRef> copies;
};

constexpr float kRootWidth = 1080.0f;
constexpr float kResizedRootWidth = 864.0f;
constexpr float kPercentRootWidth = 300.0f;
constexpr float kPercentDivisor = 7.0f;
constexpr float kOwnerNoise = 1.0f / 32768.0f;
constexpr std::size_t kFanout = 8;
constexpr int kGridColumns = 4;
constexpr float kCharWidth = 7.0f;
constexpr float kLineHeight = 18.0f;
constexpr std::uintptr_t kTextLengthEdit = 40;

std::size_t gMeasureCalls = 0;

struct Stats {
  std::size_t passes = 0;
  std::size_t layouts = 0;
  std::size_t measures = 0;
  std::size_t cachedLayouts = 0;
  std::size_t cachedMeasures = 0;
  std::size_t measureCallbacks = 0;
  std::size_t nodeEvents[4] = {};
};

Stats gStats;

std::uintptr_t textLength(std::size_t index) {
  return 8 + (index * 37) % 60;
}

// A text-like leaf: one line per 7 units of width, 18 units per line. The
// context holds the length in characters, so the call allocates nothing.
YGSize measureText(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  ++gMeasureCalls;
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

bool isText(Shape shape) {
  return shape == Shape::Text || shape == Shape::GridText ||
      shape == Shape::LanesText;
}

bool isGrid(Shape shape) {
  return shape == Shape::GridFlat || shape == Shape::GridDense ||
      shape == Shape::GridNested || shape == Shape::GridText;
}

void makeGrid(YGNodeRef node, int columns) {
  YGNodeStyleSetDisplay(node, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(node, columns);
  for (int i = 0; i < columns; i++) {
    YGNodeStyleSetGridTemplateColumn(
        node, static_cast<std::size_t>(i), YGGridTrackTypeFr, 1.0f);
  }
}

void buildFlat(Tree& tree, std::size_t nodes, Shape shape) {
  tree.root = YGNodeNew();
  YGNodeStyleSetFlexDirection(tree.root, YGFlexDirectionColumn);
  if (isGrid(shape)) {
    makeGrid(tree.root, kGridColumns);
  }
  if (shape == Shape::GridDense) {
    YGNodeStyleSetGridAutoFlow(tree.root, YGGridAutoFlowRowDense);
  }
  for (std::size_t i = 1; i < nodes; ++i) {
    YGNodeRef leaf = YGNodeNew();
    YGNodeStyleSetHeight(leaf, 20.0f + static_cast<float>(i % 5) * 4.0f);
    YGNodeStyleSetMargin(leaf, YGEdgeBottom, 2.0f);
    if (i % 9 == 0) {
      YGNodeStyleSetFlexGrow(leaf, 1.0f);
    }
    if (shape == Shape::GridDense && i % 5 == 0) {
      YGNodeStyleSetGridColumnEndSpan(leaf, 2);
      YGNodeStyleSetGridRowEndSpan(leaf, 2);
    }
    YGNodeInsertChild(tree.root, leaf, i - 1);
    tree.leaves.push_back(leaf);
  }
}

void styleLeaf(YGNodeRef leaf, std::size_t index, Shape shape) {
  if (isText(shape)) {
    YGNodeSetMeasureFunc(leaf, measureText);
    YGNodeSetContext(
        leaf,
        reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(textLength(index))));
    YGNodeStyleSetMargin(leaf, YGEdgeAll, 2.0f);
    return;
  }
  YGNodeStyleSetWidth(leaf, 40.0f + static_cast<float>(index % 4) * 10.0f);
  YGNodeStyleSetHeight(leaf, 16.0f + static_cast<float>(index % 3) * 4.0f);
  if (index % 6 == 0) {
    YGNodeStyleSetFlexGrow(leaf, 1.0f);
  }
  if (shape == Shape::Percent) {
    YGNodeStyleSetMarginPercent(leaf, YGEdgeAll, 7.0f);
    YGNodeStyleSetPaddingPercent(leaf, YGEdgeHorizontal, 3.0f);
  }
}

// Breadth-first, so the tree is balanced: every container takes up to
// kFanout children, and the containers alternate between columns and rows. A
// grid container has one column or kGridColumns.
void buildNested(Tree& tree, std::size_t nodes, Shape shape) {
  struct Pending {
    YGNodeRef node;
    std::size_t depth;
  };
  tree.root = YGNodeNew();
  std::vector<Pending> queue;
  queue.reserve(nodes);
  queue.push_back(Pending{.node = tree.root, .depth = 0});
  std::size_t created = 1;
  std::size_t next = 0;
  while (created < nodes) {
    const Pending parent = queue[next++];
    const bool isColumn = parent.depth % 2 == 0;
    YGNodeStyleSetFlexDirection(
        parent.node, isColumn ? YGFlexDirectionColumn : YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(parent.node, isColumn ? YGWrapNoWrap : YGWrapWrap);
    YGNodeStyleSetPadding(parent.node, YGEdgeAll, 4.0f);
    YGNodeStyleSetGap(parent.node, YGGutterAll, 2.0f);
    if (isGrid(shape)) {
      makeGrid(parent.node, isColumn ? 1 : kGridColumns);
    }
    if (shape == Shape::Percent && parent.depth > 0) {
      YGNodeStyleSetWidth(parent.node, kPercentRootWidth / kPercentDivisor);
    }
    for (std::size_t k = 0; k < kFanout && created < nodes; ++k, ++created) {
      YGNodeRef child = YGNodeNew();
      YGNodeInsertChild(parent.node, child, k);
      queue.push_back(Pending{.node = child, .depth = parent.depth + 1});
    }
  }
  for (std::size_t i = next; i < queue.size(); ++i) {
    styleLeaf(queue[i].node, i - next, shape);
    tree.leaves.push_back(queue[i].node);
  }
}

// A gallery in grid lanes, whose items have no position. In lanes-text each is
// a text, and one in four spans two tracks
void buildLanes(Tree& tree, std::size_t nodes, Shape shape) {
  const YGConfigRef config = YGConfigNew();
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  tree.root = YGNodeNewWithConfig(config);
  makeGrid(tree.root, kGridColumns);
  YGNodeStyleSetDisplay(tree.root, YGDisplayGridLanes);
  for (std::size_t i = 1; i < nodes; ++i) {
    YGNodeRef leaf = YGNodeNew();
    if (isText(shape)) {
      styleLeaf(leaf, i - 1, shape);
      if (i % 4 == 2) {
        YGNodeStyleSetGridColumnEndSpan(leaf, 2);
      }
    } else {
      YGNodeStyleSetHeight(leaf, 20.0f + static_cast<float>(i % 5) * 4.0f);
    }
    YGNodeInsertChild(tree.root, leaf, i - 1);
    tree.leaves.push_back(leaf);
  }
}

// A list of rows, each with up to kFanout - 1 leaves
void buildList(Tree& tree, std::size_t nodes) {
  tree.root = YGNodeNew();
  std::size_t created = 1;
  for (std::size_t rows = 0; created < nodes; ++rows) {
    YGNodeRef row = YGNodeNew();
    YGNodeStyleSetFlexDirection(row, YGFlexDirectionRow);
    YGNodeStyleSetPadding(row, YGEdgeAll, 4.0f);
    YGNodeStyleSetGap(row, YGGutterAll, 2.0f);
    YGNodeInsertChild(tree.root, row, rows);
    ++created;
    for (std::size_t k = 0; k + 1 < kFanout && created < nodes;
         ++k, ++created) {
      YGNodeRef leaf = YGNodeNew();
      YGNodeStyleSetWidth(leaf, 40.0f + static_cast<float>(k % 4) * 10.0f);
      YGNodeStyleSetHeight(leaf, 16.0f);
      YGNodeInsertChild(row, leaf, k);
      tree.leaves.push_back(leaf);
    }
  }
}

void makeStaticBelow(YGNodeRef node) {
  for (std::size_t i = 0; i < YGNodeGetChildCount(node); ++i) {
    YGNodeRef child = YGNodeGetChild(node, i);
    YGNodeStyleSetPositionType(child, YGPositionTypeStatic);
    makeStaticBelow(child);
  }
}

void build(Tree& tree, const Options& options) {
  if (options.shape == Shape::Flat || options.shape == Shape::GridFlat ||
      options.shape == Shape::GridDense) {
    buildFlat(tree, options.nodes, options.shape);
  } else if (options.shape == Shape::List) {
    buildList(tree, options.nodes);
  } else if (
      options.shape == Shape::LanesFlat || options.shape == Shape::LanesText) {
    buildLanes(tree, options.nodes, options.shape);
  } else {
    buildNested(tree, options.nodes, options.shape);
  }
  if (options.isStatic) {
    makeStaticBelow(tree.root);
  }
}

void changeLeaf(YGNodeRef leaf, Shape shape, Operation operation) {
  if (operation == Operation::LeafStyle) {
    YGNodeStyleSetPosition(leaf, YGEdgeLeft, 3.0f);
  } else if (isText(shape)) {
    const auto length =
        reinterpret_cast<std::uintptr_t>(YGNodeGetContext(leaf));
    YGNodeSetContext(
        leaf,
        reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(length + kTextLengthEdit)));
    YGNodeMarkDirty(leaf);
  } else {
    const float growth = operation == Operation::GrowWhole ? 20.0f
        : operation == Operation::GrowFraction             ? 20.5f
                                                           : 6.0f;
    YGNodeStyleSetHeight(leaf, YGNodeStyleGetHeight(leaf).value + growth);
  }
}

float rootWidthFor(Shape shape) {
  return shape == Shape::Percent ? kPercentRootWidth : kRootWidth;
}

// What a framework that keeps the old tree does to change a leaf: clones it and
// every node above it, and leaves the rest shared
YGNodeRef clonePath(Tree& tree, YGNodeRef leaf) {
  std::array<std::size_t, 64> indices{};
  std::size_t depth = 0;
  for (YGNodeRef node = leaf; YGNodeGetParent(node) != nullptr;
       node = YGNodeGetParent(node), ++depth) {
    YGNodeRef parent = YGNodeGetParent(node);
    while (YGNodeGetChild(parent, indices[depth]) != node) {
      ++indices[depth];
    }
  }
  YGNodeRef node = YGNodeClone(tree.root);
  tree.copies.push_back(node);
  while (depth > 0) {
    const std::size_t index = indices[--depth];
    YGNodeRef child = YGNodeClone(YGNodeGetChild(node, index));
    YGNodeSwapChild(node, child, index);
    tree.copies.push_back(child);
    node = child;
  }
  return node;
}

// The tree an operation leaves: the new one of clone-leaf
YGNodeRef currentRoot(const Tree& tree) {
  return tree.copies.empty() ? tree.root : tree.copies.front();
}

void layout(Tree& tree, float width) {
  YGNodeCalculateLayout(currentRoot(tree), width, YGUndefined, YGDirectionLTR);
}

// The counted region.
[[gnu::always_inline]] inline void runOperation(
    Tree& tree,
    const Options& options) {
  switch (options.operation) {
    case Operation::Full:
    case Operation::NoChange:
      layout(tree, rootWidthFor(options.shape));
      break;
    case Operation::LeafSize:
    case Operation::LeafStyle:
    case Operation::GrowWhole:
    case Operation::GrowFraction:
      changeLeaf(
          tree.leaves[tree.leaves.size() / 2],
          options.shape,
          options.operation);
      layout(tree, rootWidthFor(options.shape));
      break;
    case Operation::RootResize:
      layout(tree, kResizedRootWidth);
      break;
    case Operation::CloneLeaf:
      changeLeaf(
          clonePath(tree, tree.leaves[tree.leaves.size() / 2]),
          options.shape,
          options.operation);
      layout(tree, rootWidthFor(options.shape));
      break;
    case Operation::OwnerNoise:
      layout(tree, rootWidthFor(options.shape) + kOwnerNoise);
      break;
  }
}

void hashLayout(YGNodeRef node, std::uint64_t& hash, std::size_t& count) {
  ++count;
  for (float value :
       {YGNodeLayoutGetLeft(node),
        YGNodeLayoutGetTop(node),
        YGNodeLayoutGetWidth(node),
        YGNodeLayoutGetHeight(node)}) {
    std::uint32_t bits = 0;
    if (std::isnan(value)) {
      bits = 0x7fc00000;
    } else if (value != 0.0f) {
      std::memcpy(&bits, &value, sizeof(bits));
    }
    for (int i = 0; i < 4; i++) {
      hash ^= (bits >> (8 * i)) & 0xff;
      hash *= 1099511628211ull;
    }
  }
  for (std::size_t i = 0; i < YGNodeGetChildCount(node); i++) {
    hashLayout(YGNodeGetChild(node, i), hash, count);
  }
}

bool parseShape(const std::string& text, Shape& shape) {
  if (text == "flat") {
    shape = Shape::Flat;
  } else if (text == "nested") {
    shape = Shape::Nested;
  } else if (text == "text") {
    shape = Shape::Text;
  } else if (text == "list") {
    shape = Shape::List;
  } else if (text == "percent") {
    shape = Shape::Percent;
  } else if (text == "grid-flat") {
    shape = Shape::GridFlat;
  } else if (text == "grid-dense") {
    shape = Shape::GridDense;
  } else if (text == "grid-nested") {
    shape = Shape::GridNested;
  } else if (text == "grid-text") {
    shape = Shape::GridText;
  } else if (text == "lanes-flat") {
    shape = Shape::LanesFlat;
  } else if (text == "lanes-text") {
    shape = Shape::LanesText;
  } else {
    return false;
  }
  return true;
}

bool parseOperation(const std::string& text, Operation& operation) {
  if (text == "full") {
    operation = Operation::Full;
  } else if (text == "leaf-size") {
    operation = Operation::LeafSize;
  } else if (text == "leaf-style") {
    operation = Operation::LeafStyle;
  } else if (text == "no-change") {
    operation = Operation::NoChange;
  } else if (text == "root-resize") {
    operation = Operation::RootResize;
  } else if (text == "clone-leaf") {
    operation = Operation::CloneLeaf;
  } else if (text == "grow-whole") {
    operation = Operation::GrowWhole;
  } else if (text == "grow-fraction") {
    operation = Operation::GrowFraction;
  } else if (text == "owner-noise") {
    operation = Operation::OwnerNoise;
  } else {
    return false;
  }
  return true;
}

[[maybe_unused]] const char* shapeName(Shape shape) {
  switch (shape) {
    case Shape::Flat:
      return "flat";
    case Shape::Nested:
      return "nested";
    case Shape::Text:
      return "text";
    case Shape::List:
      return "list";
    case Shape::Percent:
      return "percent";
    case Shape::GridFlat:
      return "grid-flat";
    case Shape::GridDense:
      return "grid-dense";
    case Shape::GridNested:
      return "grid-nested";
    case Shape::GridText:
      return "grid-text";
    case Shape::LanesFlat:
      return "lanes-flat";
    case Shape::LanesText:
      return "lanes-text";
  }
  return "";
}

[[maybe_unused]] const char* operationName(Operation operation) {
  switch (operation) {
    case Operation::Full:
      return "full";
    case Operation::LeafSize:
      return "leaf-size";
    case Operation::LeafStyle:
      return "leaf-style";
    case Operation::NoChange:
      return "no-change";
    case Operation::RootResize:
      return "root-resize";
    case Operation::CloneLeaf:
      return "clone-leaf";
    case Operation::GrowWhole:
      return "grow-whole";
    case Operation::GrowFraction:
      return "grow-fraction";
    case Operation::OwnerNoise:
      return "owner-noise";
  }
  return "";
}

bool parseOptions(int argc, char** argv, Options& options) {
  if (argc != 4 && argc != 5) {
    return false;
  }
  std::string shape = argv[1];
  if (shape == "static-flat" || shape == "static-nested" ||
      shape == "static-list") {
    options.isStatic = true;
    shape = shape.substr(std::strlen("static-"));
  }
  if (!parseShape(shape, options.shape) ||
      !parseOperation(argv[3], options.operation)) {
    return false;
  }
  options.nodes = std::strtoull(argv[2], nullptr, 10);
  if (options.nodes == 0) {
    return false;
  }
  if (argc == 5) {
    if (std::string(argv[4]) != "--stats") {
      return false;
    }
    options.stats = true;
  }
  return true;
}

void printUsage() {
  std::fprintf(
      stderr,
      "usage: nacar-bench "
      "<flat|nested|text|list|percent|grid-flat|grid-dense|grid-nested|grid-text|"
      "lanes-flat|lanes-text|static-flat|static-nested|static-list> "
      "<nodes> <full|leaf-size|leaf-style|no-change|root-resize|clone-leaf|"
      "grow-whole|grow-fraction|owner-noise> [--stats]\n");
}

} // namespace

// Counters.cpp reuses the scenarios and brings its own main.
#ifndef NACAR_BENCH_NO_MAIN
int main(int argc, char** argv) {
  using namespace facebook::yoga;

  Options options;
  if (!parseOptions(argc, argv, options)) {
    printUsage();
    return 2;
  }

  std::printf(
      "sizes: node=%zu style=%zu layout_results=%zu cached_measurement=%zu\n",
      sizeof(Node),
      sizeof(Style),
      sizeof(LayoutResults),
      sizeof(CachedMeasurement));

  Tree tree;
  tree.leaves.reserve(options.nodes);
  const std::size_t buildBefore = gAllocations;
  build(tree, options);
  const std::size_t buildAllocations = gAllocations - buildBefore;

  if (options.operation != Operation::Full) {
    layout(tree, rootWidthFor(options.shape));
  }

  if (options.stats) {
    Event::subscribe([](YGNodeConstRef, Event::Type type, Event::Data data) {
      if (type == Event::NodeLayout) {
        ++gStats.nodeEvents[static_cast<std::size_t>(
            data.get<Event::NodeLayout>().layoutType)];
      } else if (type == Event::LayoutPassEnd) {
        const LayoutData& layoutData =
            *data.get<Event::LayoutPassEnd>().layoutData;
        ++gStats.passes;
        gStats.layouts += static_cast<std::size_t>(layoutData.layouts);
        gStats.measures += static_cast<std::size_t>(layoutData.measures);
        gStats.cachedLayouts +=
            static_cast<std::size_t>(layoutData.cachedLayouts);
        gStats.cachedMeasures +=
            static_cast<std::size_t>(layoutData.cachedMeasures);
        gStats.measureCallbacks +=
            static_cast<std::size_t>(layoutData.measureCallbacks);
      }
    });
  }
  gStats = {};
  gMeasureCalls = 0;

  const std::size_t allocationsBefore = gAllocations;
  const std::size_t bytesBefore = gAllocatedBytes;
  CACHEGRIND_START_INSTRUMENTATION;
  runOperation(tree, options);
  CACHEGRIND_STOP_INSTRUMENTATION;
  const std::size_t regionAllocations = gAllocations - allocationsBefore;
  const std::size_t regionBytes = gAllocatedBytes - bytesBefore;
  const std::size_t regionMeasureCalls = gMeasureCalls;

  std::uint64_t hash = 14695981039346656037ull;
  std::size_t counted = 0;
  hashLayout(currentRoot(tree), hash, counted);

  std::printf(
      "scenario: shape=%s%s nodes=%zu operation=%s counted_nodes=%zu\n",
      options.isStatic ? "static-" : "",
      shapeName(options.shape),
      options.nodes,
      operationName(options.operation),
      counted);
  std::printf("build_allocations=%zu\n", buildAllocations);
  std::printf(
      "region_allocations=%zu region_bytes=%zu region_measure_calls=%zu\n",
      regionAllocations,
      regionBytes,
      regionMeasureCalls);
  std::printf("layout_hash=%016llx\n", static_cast<unsigned long long>(hash));
  if (options.stats) {
    std::printf(
        "stats: passes=%zu layouts=%zu measures=%zu cached_layouts=%zu "
        "cached_measures=%zu measure_callbacks=%zu\n",
        gStats.passes,
        gStats.layouts,
        gStats.measures,
        gStats.cachedLayouts,
        gStats.cachedMeasures,
        gStats.measureCallbacks);
    std::printf(
        "events: layout=%zu measure=%zu cached_layout=%zu cached_measure=%zu\n",
        gStats.nodeEvents[static_cast<std::size_t>(LayoutType::kLayout)],
        gStats.nodeEvents[static_cast<std::size_t>(LayoutType::kMeasure)],
        gStats.nodeEvents[static_cast<std::size_t>(LayoutType::kCachedLayout)],
        gStats
            .nodeEvents[static_cast<std::size_t>(LayoutType::kCachedMeasure)]);
  }

  // The new path first: it shares the other nodes with the tree it came from
  for (YGNodeRef copy : tree.copies) {
    YGNodeFree(copy);
  }
  YGNodeFreeRecursive(tree.root);
  return 0;
}
#endif
