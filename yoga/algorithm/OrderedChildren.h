/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <yoga/node/Node.h>

namespace facebook::yoga {

/**
 * A node's layout children in order-modified document order: by ascending
 * `order`, then in document order (css-display-4 §3). This is the order flex,
 * grid and grid lanes containers place their items in.
 *
 * It is a view of the node's own child vector, and so costs one pass over it,
 * unless `display: contents` children have to be flattened into the list or
 * children are out of `order`. Flattening copies the children. Children out of
 * order are sorted in an inline array when there are at most kInlineCapacity of
 * them, and in a copy otherwise.
 */
class OrderedChildren {
 public:
  using Iterator = std::span<yoga::Node* const>::iterator;

  // Without applyOrder the children stay in document order
  explicit OrderedChildren(const yoga::Node* node, bool applyOrder = true)
      : children_(node->getChildren()) {
    if (node->hasContentsChildren()) [[unlikely]] {
      flatten(node);
    }
    if (applyOrder && !std::ranges::is_sorted(children_, {}, orderOf))
        [[unlikely]] {
      sortByOrder();
    }
  }

  // children_ may point into copy_
  OrderedChildren(const OrderedChildren&) = delete;
  OrderedChildren& operator=(const OrderedChildren&) = delete;

  Iterator begin() const {
    return children_.begin();
  }

  Iterator end() const {
    return children_.end();
  }

 private:
  static constexpr std::size_t kInlineCapacity = 16;

  static int32_t orderOf(const yoga::Node* child) {
    return child->style().order();
  }

  // Out of line: inlined, the registers they use are saved by every container,
  // including those that need neither. In a source file, so that each file that
  // orders children does not get its own copy
  void flatten(const yoga::Node* node);
  void sortByOrder();

  std::span<yoga::Node* const> children_;
  // Engaged only when the children are copied, so a sorted container
  // constructs no vector at all.
  std::optional<std::vector<yoga::Node*>> copy_;
  std::array<yoga::Node*, kInlineCapacity> inline_;
};

} // namespace facebook::yoga
