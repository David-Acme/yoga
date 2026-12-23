/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <atomic>

namespace facebook::yoga {

// A value of a node with atomic loads and stores, relaxed unless said
// otherwise. A node shared between trees can have its owner read by a layout
// pass on one thread while a clone of its previous owner, on another thread,
// writes it, can be numbered by two clones at once, and can be taken by one
// thread while another copies it. Copies read the value once, so the classes
// that hold one keep their defaulted copy operations.
template <
    typename T,
    std::memory_order LoadOrder = std::memory_order_relaxed,
    std::memory_order StoreOrder = std::memory_order_relaxed>
class NodeAtomic {
 public:
  NodeAtomic() = default;
  explicit NodeAtomic(T value) noexcept : value_(value) {}
  NodeAtomic(const NodeAtomic& other) noexcept : value_(other.load()) {}
  NodeAtomic& operator=(const NodeAtomic& other) noexcept {
    store(other.load());
    return *this;
  }

  T load() const noexcept {
    return value_.load(LoadOrder);
  }

  void store(T value) noexcept {
    value_.store(value, StoreOrder);
  }

  // Leaves a value other than `expected` as it is
  void replace(T expected, T value) noexcept {
    value_.compare_exchange_strong(
        expected, value, StoreOrder, std::memory_order_relaxed);
  }

 private:
  std::atomic<T> value_{};
};

} // namespace facebook::yoga
