/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nacar::oracle {

inline constexpr std::size_t MAX_NODES = 96;
inline constexpr std::size_t DEFAULT_STEPS = 30;
inline constexpr std::size_t SCALE_COUNT = 5;
inline constexpr std::array<float, SCALE_COUNT> SCALES =
    {1.0F, 1.5F, 2.0F, 2.625F, 3.0F};

/**
 * One step: a mutation chosen by `op`, then a layout. All numbers are raw and
 * are resolved modulo the live state when planned, so deleting a step from a
 * scenario still leaves a valid scenario.
 */
struct Step {
  std::uint8_t op = 0;
  std::uint32_t target = 0;
  std::uint32_t destination = 0;
  std::uint64_t entropy = 0;
  std::uint16_t width = 0;
  std::uint16_t height = 0;
  std::uint8_t direction = 0;

  bool operator==(const Step& other) const = default;
};

struct Scenario {
  std::uint8_t scale = 0;
  bool grid = false;
  std::uint64_t rootEntropy = 0;
  std::vector<Step> steps;
  /** Ordinals of droppable style settings the planner leaves out. */
  std::vector<std::size_t> dropped;
  /** Extended pass: configs, node types, display and clone sessions. */
  bool extended = false;
  /** Extended pass: the configs may draw the errata that keep results that
   * depend on the history (HISTORY_ERRATA). */
  bool historyErrata = false;
  /** Grid pass: grid lanes trees (see Model::lanes). */
  bool lanes = false;

  bool operator==(const Scenario& other) const = default;
};

/** Seeded generator. `op` buckets follow nacar's generator: restyle 0-2, add
 * 3-4, remeasure 5, move 6-7, remove 8, none 9. */
Scenario generate(std::uint64_t seed, bool grid, std::size_t steps);

/** The grid scenario of a seed, planned as a grid lanes tree. */
Scenario generateLanes(std::uint64_t seed, std::size_t steps);

/** Seeded generator of the extended pass. Flex only. Its configs come from
 * rootEntropy, so `scale` is left at zero and unused. With `historyErrata`,
 * the same trees draw every erratum. */
Scenario generateExtended(
    std::uint64_t seed,
    std::size_t steps,
    bool historyErrata = false);

/** Decodes fuzzer bytes into a scenario. Any byte string is valid input. */
Scenario decode(const std::uint8_t* data, std::size_t size);

/** Text form of a scenario, so that another build can run it. */
std::string serialize(const Scenario& scenario);

/** Parses `serialize` output. Throws std::invalid_argument when a
 * field is missing, out of range or the scale is unknown. */
Scenario deserialize(const std::string& text);

} // namespace nacar::oracle
