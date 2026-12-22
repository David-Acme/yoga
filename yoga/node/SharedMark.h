/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <atomic>

namespace facebook::yoga {

// Set on a node when another tree may hold the node or one of its children.
// Copying a node holds its children in the copy, so it marks the source; the
// copy starts unmarked. The mark is never cleared.
class SharedMark {
 public:
  SharedMark() = default;
  SharedMark(const SharedMark& source) noexcept {
    source.set();
  }
  SharedMark(SharedMark&& source) noexcept : marked_{source.isSet()} {}
  SharedMark& operator=(const SharedMark&) = delete;
  // A node that is reset is still the node another tree may hold
  SharedMark& operator=(SharedMark&&) noexcept {
    return *this;
  }
  ~SharedMark() = default;

  bool isSet() const {
    return marked_.load(std::memory_order_relaxed);
  }

  // Clones of one source may be made on several threads at once
  void set() const {
    if (!isSet()) {
      marked_.store(true, std::memory_order_relaxed);
    }
  }

 private:
  mutable std::atomic<bool> marked_{false};
};

} // namespace facebook::yoga
