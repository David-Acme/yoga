/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstdint>

namespace nacar::oracle {

/**
 * SplitMix64. The standard distributions are not portable across standard
 * libraries, so every draw is computed here to keep seeds reproducible.
 */
class Random {
 public:
  explicit Random(std::uint64_t seed) noexcept : state_{seed} {}

  std::uint64_t next() noexcept {
    state_ += 0x9E3779B97F4A7C15ULL;
    std::uint64_t value = state_;
    value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
  }

  /** Uniform in [0, bound); bound must be positive. */
  std::uint32_t below(std::uint32_t bound) noexcept {
    return static_cast<std::uint32_t>(next() >> 32U) % bound;
  }

  /** Uniform in [low, high]. */
  std::uint32_t between(std::uint32_t low, std::uint32_t high) noexcept {
    return low + below(high - low + 1U);
  }

 private:
  std::uint64_t state_;
};

} // namespace nacar::oracle
