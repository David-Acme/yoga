/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Model.h"

namespace nacar::oracle {

/** The public boxes held by code that embeds Yoga and reads a node only where
 * hasNewLayout leads it, from the root down. Indexed like the model, so that a
 * clone of a tree starts from a copy of it. */
class EmbedderCopy {
 public:
  /** Reads what the flags lead to and clears them, and returns whether every
   * box of the tree is then the node's. `refAt` gives the node of an index. */
  template <typename RefAt>
  bool follows(const Model& model, const RefAt& refAt) {
    read(model, refAt, 0, true);
    for (const auto index : model.subtree(0)) {
      if (boxes_[index] != publicBox(refAt(index))) {
        return false;
      }
    }
    return true;
  }

 private:
  using Box = std::array<std::uint32_t, 4>;

  static Box publicBox(YGNodeConstRef node) {
    return {
        bitsOf(YGNodeLayoutGetLeft(node)),
        bitsOf(YGNodeLayoutGetTop(node)),
        bitsOf(YGNodeLayoutGetWidth(node)),
        bitsOf(YGNodeLayoutGetHeight(node))};
  }

  template <typename RefAt>
  void read(
      const Model& model,
      const RefAt& refAt,
      std::size_t index,
      bool onlyFlagged) {
    const YGNodeRef node = refAt(index);
    if (onlyFlagged && !YGNodeGetHasNewLayout(node)) {
      return;
    }
    boxes_[index] = publicBox(node);
    // Below display: none the flags stay set, as zeroing out relies on them
    const bool below =
        onlyFlagged && YGNodeStyleGetDisplay(node) != YGDisplayNone;
    if (onlyFlagged) {
      YGNodeSetHasNewLayout(node, false);
    }
    for (const auto child : model.node(index).children) {
      read(model, refAt, child, below);
    }
  }

  std::array<Box, MAX_NODES> boxes_{};
};

} // namespace nacar::oracle
