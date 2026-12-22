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
 * `order`, then in document order (css-display-4 §3). This is the order a flex
 * container places its items in.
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

  explicit OrderedChildren(const yoga::Node* node)
      : children_(node->getChildren()) {
    if (node->hasContentsChildren()) [[unlikely]] {
      flatten(node);
    }
    if (!std::ranges::is_sorted(children_, {}, orderOf)) [[unlikely]] {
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

  // flatten and sortByOrder stay out of line: inlined, the registers they use
  // are saved by every container, including those that need neither.
#if __has_cpp_attribute(gnu::noinline)
  [[gnu::noinline]]
#endif
  void flatten(const yoga::Node* node) {
    const auto layoutChildren = node->getLayoutChildren();
    copy_.emplace(layoutChildren.begin(), layoutChildren.end());
    children_ = *copy_;
  }

#if __has_cpp_attribute(gnu::noinline)
  [[gnu::noinline]]
#endif
  void sortByOrder() {
    if (children_.size() <= kInlineCapacity) {
      // Stable insertion sort: equal `order` keeps document order.
      std::size_t size = 0;
      for (yoga::Node* child : children_) {
        std::size_t slot = size++;
        while (slot > 0 && orderOf(child) < orderOf(inline_[slot - 1])) {
          inline_[slot] = inline_[slot - 1];
          --slot;
        }
        inline_[slot] = child;
      }
      children_ = std::span<yoga::Node* const>{inline_.data(), size};
    } else {
      if (!copy_) {
        copy_.emplace(children_.begin(), children_.end());
      }
      std::ranges::stable_sort(*copy_, {}, orderOf);
      children_ = *copy_;
    }
  }

  std::span<yoga::Node* const> children_;
  // Engaged only when the children are copied, so a sorted container
  // constructs no vector at all.
  std::optional<std::vector<yoga::Node*>> copy_;
  std::array<yoga::Node*, kInlineCapacity> inline_;
};

} // namespace facebook::yoga
