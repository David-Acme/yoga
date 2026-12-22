/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Scenario.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Random.h"

namespace nacar::oracle {
namespace {

constexpr std::size_t FUZZ_HEADER_SIZE = 10;

constexpr std::size_t FUZZ_STEP_SIZE = 22;
constexpr std::size_t FUZZ_MAX_STEPS = 40;

template <typename T>
T readField(std::istream& in, const std::string& text) {
  std::uint64_t value = 0;
  if (!(in >> value) || value > std::numeric_limits<T>::max()) {
    throw std::invalid_argument{"malformed scenario: " + text};
  }
  return static_cast<T>(value);
}

std::uint64_t readLittleEndian(
    const std::uint8_t* data,
    std::size_t size,
    std::size_t offset,
    std::size_t bytes) {
  std::uint64_t value = 0;
  for (std::size_t index = 0; index < bytes; ++index) {
    const auto byte = offset + index < size ? data[offset + index] : 0U;
    value |= static_cast<std::uint64_t>(byte) << (8U * index);
  }
  return value;
}

Step stepFromBytes(
    const std::uint8_t* data,
    std::size_t size,
    std::size_t offset) {
  Step step;
  step.op = static_cast<std::uint8_t>(readLittleEndian(data, size, offset, 1));
  step.target =
      static_cast<std::uint32_t>(readLittleEndian(data, size, offset + 1, 4));
  step.destination =
      static_cast<std::uint32_t>(readLittleEndian(data, size, offset + 5, 4));
  step.entropy = readLittleEndian(data, size, offset + 9, 8);
  step.width =
      static_cast<std::uint16_t>(readLittleEndian(data, size, offset + 17, 2));
  step.height =
      static_cast<std::uint16_t>(readLittleEndian(data, size, offset + 19, 2));
  step.direction =
      static_cast<std::uint8_t>(readLittleEndian(data, size, offset + 21, 1));
  return step;
}

} // namespace

Scenario generate(std::uint64_t seed, bool grid, std::size_t steps) {
  Random random{seed};
  Scenario scenario;
  scenario.scale = static_cast<std::uint8_t>(random.below(SCALE_COUNT));
  scenario.grid = grid && HAS_GRID;
  scenario.rootEntropy = random.next();
  scenario.steps.reserve(steps);
  for (std::size_t index = 0; index < steps; ++index) {
    Step step;
    step.op = static_cast<std::uint8_t>(random.below(10));
    step.target = static_cast<std::uint32_t>(random.next());
    step.destination = static_cast<std::uint32_t>(random.next());
    step.entropy = random.next();
    step.width = static_cast<std::uint16_t>(random.below(65536));
    step.height = static_cast<std::uint16_t>(random.below(65536));
    step.direction = static_cast<std::uint8_t>(random.below(2));
    scenario.steps.push_back(step);
  }
  return scenario;
}

Scenario generateLanes(std::uint64_t seed, std::size_t steps) {
  Scenario scenario = generate(seed, true, steps);
  scenario.lanes = HAS_GRID_LANES;
  return scenario;
}

Scenario
generateExtended(std::uint64_t seed, std::size_t steps, bool historyErrata) {
  Random random{seed};
  Scenario scenario;
  scenario.extended = true;
  scenario.historyErrata = historyErrata;
  scenario.rootEntropy = random.next();
  scenario.steps.reserve(steps);
  for (std::size_t index = 0; index < steps; ++index) {
    Step step;
    step.op = static_cast<std::uint8_t>(random.below(16));
    step.target = static_cast<std::uint32_t>(random.next());
    step.destination = static_cast<std::uint32_t>(random.next());
    step.entropy = random.next();
    step.width = static_cast<std::uint16_t>(random.below(65536));
    step.height = static_cast<std::uint16_t>(random.below(65536));
    step.direction = static_cast<std::uint8_t>(random.below(2));
    scenario.steps.push_back(step);
  }
  return scenario;
}

Scenario decode(const std::uint8_t* data, std::size_t size) {
  Scenario scenario;
  scenario.scale = static_cast<std::uint8_t>(
      readLittleEndian(data, size, 0, 1) % SCALE_COUNT);
  scenario.grid = (readLittleEndian(data, size, 1, 1) & 1U) != 0U && HAS_GRID;
  scenario.rootEntropy = readLittleEndian(data, size, 2, 8);
  const auto available =
      size > FUZZ_HEADER_SIZE ? size - FUZZ_HEADER_SIZE : std::size_t{0};
  const auto count = std::min(available / FUZZ_STEP_SIZE, FUZZ_MAX_STEPS);
  for (std::size_t index = 0; index < count; ++index) {
    scenario.steps.push_back(
        stepFromBytes(data, size, FUZZ_HEADER_SIZE + index * FUZZ_STEP_SIZE));
  }
  return scenario;
}

std::string serialize(const Scenario& scenario) {
  std::ostringstream out;
  out << static_cast<unsigned>(scenario.scale) << ' ' << (scenario.grid ? 1 : 0)
      << ' ' << scenario.rootEntropy << ' ' << scenario.dropped.size();
  for (const auto ordinal : scenario.dropped) {
    out << ' ' << ordinal;
  }
  out << ' ' << scenario.steps.size();
  for (const auto& step : scenario.steps) {
    out << ' ' << static_cast<unsigned>(step.op) << ' ' << step.target << ' '
        << step.destination << ' ' << step.entropy << ' ' << step.width << ' '
        << step.height << ' ' << static_cast<unsigned>(step.direction);
  }
  // At most one of: extended, extended with every erratum, grid lanes
  if (scenario.extended) {
    out << (scenario.historyErrata ? " xh" : " x");
  } else if (scenario.lanes) {
    out << " l";
  }
  return out.str();
}

Scenario deserialize(const std::string& text) {
  std::istringstream in{text};
  Scenario scenario;
  scenario.scale = readField<std::uint8_t>(in, text);
  if (scenario.scale >= SCALE_COUNT) {
    throw std::invalid_argument{"scenario scale out of range: " + text};
  }
  scenario.grid = readField<std::uint8_t>(in, text) != 0;
  scenario.rootEntropy = readField<std::uint64_t>(in, text);
  const auto droppedCount = readField<std::size_t>(in, text);
  for (std::size_t i = 0; i < droppedCount; ++i) {
    scenario.dropped.push_back(readField<std::size_t>(in, text));
  }
  const auto stepCount = readField<std::size_t>(in, text);
  for (std::size_t i = 0; i < stepCount; ++i) {
    Step step;
    step.op = readField<std::uint8_t>(in, text);
    step.target = readField<std::uint32_t>(in, text);
    step.destination = readField<std::uint32_t>(in, text);
    step.entropy = readField<std::uint64_t>(in, text);
    step.width = readField<std::uint16_t>(in, text);
    step.height = readField<std::uint16_t>(in, text);
    step.direction = readField<std::uint8_t>(in, text);
    scenario.steps.push_back(step);
  }
  std::string flag;
  if (in >> flag) {
    if (flag != "x" && flag != "xh" && flag != "l") {
      throw std::invalid_argument{"malformed scenario: " + text};
    }
    scenario.extended = flag != "l";
    scenario.historyErrata = flag == "xh";
    scenario.lanes = flag == "l";
  }
  return scenario;
}

} // namespace nacar::oracle
