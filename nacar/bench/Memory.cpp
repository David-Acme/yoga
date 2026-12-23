/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Type sizes and the heap of the trees of Scenarios.cpp, for
// against_upstream.py, which builds it with each engine. Footprint.cpp reads
// types that upstream does not have; this reads only the public ones. The
// bytes are what glibc's allocator has in use, its own headers included.
//
//   memory

#define NACAR_BENCH_NO_MAIN
#include "Scenarios.cpp"

#include <yoga/config/Config.h>

#include <malloc.h>

namespace {

std::size_t heapInUse() {
  const auto info = mallinfo2();
  return info.uordblks + info.hblkhd;
}

} // namespace

int main() {
  using namespace facebook::yoga;
  std::printf(
      "sizes node=%zu style=%zu layout_results=%zu config=%zu\n",
      sizeof(Node),
      sizeof(Style),
      sizeof(LayoutResults),
      sizeof(Config));

  for (const auto shape :
       {Shape::List,
        Shape::Flat,
        Shape::Nested,
        Shape::Text,
        Shape::GridFlat,
        Shape::GridNested,
        Shape::GridText}) {
    for (const std::size_t nodes : {std::size_t{600}, std::size_t{10000}}) {
      Options options;
      options.shape = shape;
      options.nodes = nodes;
      Tree tree;
      tree.leaves.reserve(nodes);
      const std::size_t bytesBefore = heapInUse();
      const std::size_t allocationsBefore = gAllocations;
      build(tree, options);
      const std::size_t built = heapInUse() - bytesBefore;
      const std::size_t builtAllocations = gAllocations - allocationsBefore;
      layout(tree, rootWidthFor(shape));
      const std::size_t laidOut = heapInUse() - bytesBefore;
      const std::size_t laidOutAllocations = gAllocations - allocationsBefore;
      std::printf(
          "tree %s %zu build_bytes=%zu layout_bytes=%zu build_allocations=%zu "
          "layout_allocations=%zu\n",
          shapeName(shape),
          nodes,
          built,
          laidOut,
          builtAllocations,
          laidOutAllocations);
      YGNodeFreeRecursive(tree.root);
    }
  }
  return 0;
}
