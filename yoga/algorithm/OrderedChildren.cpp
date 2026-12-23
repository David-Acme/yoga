/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/OrderedChildren.h>

namespace facebook::yoga {

// Counts the layout children, and writes them when `out` is not null. Counted
// first, the copy is one allocation however the contents nodes nest.
static std::size_t collectLayoutChildren(
    const yoga::Node* node,
    yoga::Node** out) {
  std::size_t count = 0;
  for (yoga::Node* child : node->getChildren()) {
    if (child->style().display() == Display::Contents) {
      count +=
          collectLayoutChildren(child, out == nullptr ? nullptr : out + count);
    } else {
      if (out != nullptr) {
        out[count] = child;
      }
      count++;
    }
  }
  return count;
}

void OrderedChildren::flatten(const yoga::Node* node) {
  copy_.emplace(collectLayoutChildren(node, nullptr));
  collectLayoutChildren(node, copy_->data());
  children_ = *copy_;
}

void OrderedChildren::sortByOrder() {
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

} // namespace facebook::yoga
