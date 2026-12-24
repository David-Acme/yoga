/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// One operation on one tree, counted: cycles and instructions in user mode,
// allocations and the bytes they asked for. src/speed.rs does the same for
// Taffy. Include from one file only: it replaces operator new.

#pragma once

#include "Trees.h"

#include <linux/perf_event.h>
#include <malloc.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <new>

namespace nacar {

inline std::size_t gAllocations = 0;
inline std::size_t gBytes = 0;

inline void* counted(std::size_t size, std::size_t alignment) {
  gAllocations++;
  gBytes += size;
  void* memory = alignment > alignof(std::max_align_t)
      ? std::aligned_alloc(
            alignment, (size + alignment - 1) / alignment * alignment)
      : std::malloc(size != 0 ? size : 1);
  if (memory == nullptr) {
    std::abort();
  }
  return memory;
}

} // namespace nacar

void* operator new(std::size_t size) {
  return nacar::counted(size, 0);
}
void* operator new(std::size_t size, std::align_val_t alignment) {
  return nacar::counted(size, static_cast<std::size_t>(alignment));
}
void operator delete(void* memory) noexcept {
  std::free(memory);
}
void operator delete(void* memory, std::size_t) noexcept {
  std::free(memory);
}
void operator delete(void* memory, std::align_val_t) noexcept {
  std::free(memory);
}
void operator delete(void* memory, std::size_t, std::align_val_t) noexcept {
  std::free(memory);
}

namespace nacar {

// Cycles and instructions of this thread, user mode, in one group
class Counters {
 public:
  Counters() {
    leader_ = open(PERF_COUNT_HW_CPU_CYCLES, -1);
    open(PERF_COUNT_HW_INSTRUCTIONS, leader_);
  }

  void start() {
    ioctl(leader_, PERF_EVENT_IOC_RESET, PERF_IOC_FLAG_GROUP);
    ioctl(leader_, PERF_EVENT_IOC_ENABLE, PERF_IOC_FLAG_GROUP);
  }

  // False if the group was off the CPU for a part of the region
  bool stop(std::uint64_t& cycles, std::uint64_t& instructions) {
    ioctl(leader_, PERF_EVENT_IOC_DISABLE, PERF_IOC_FLAG_GROUP);
    // Number of events, time enabled, time running, then the values
    std::array<std::uint64_t, 5> data{};
    if (::read(leader_, data.data(), sizeof(data)) < 0) {
      std::perror("reading the counters");
      std::exit(3);
    }
    // RESET clears the counts but not the times
    const std::uint64_t enabled = data[1] - enabled_;
    const std::uint64_t running = data[2] - running_;
    enabled_ = data[1];
    running_ = data[2];
    cycles = data[3];
    instructions = data[4];
    return running != 0 && running == enabled;
  }

 private:
  static int open(std::uint64_t config, int leader) {
    perf_event_attr attributes{};
    attributes.size = sizeof(attributes);
    attributes.type = PERF_TYPE_HARDWARE;
    attributes.config = config;
    attributes.disabled = leader < 0;
    attributes.exclude_kernel = 1;
    attributes.exclude_hv = 1;
    attributes.read_format = PERF_FORMAT_GROUP |
        PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
    const long fd = syscall(SYS_perf_event_open, &attributes, 0, -1, leader, 0);
    if (fd < 0) {
      std::perror("perf_event_open");
      std::exit(3);
    }
    return static_cast<int>(fd);
  }

  int leader_ = -1;
  std::uint64_t enabled_ = 0;
  std::uint64_t running_ = 0;
};

// The last value the element's CSS gives the property, if it is in px
inline float points(const Element& e, const char* property, float otherwise) {
  float value = otherwise;
  for (const auto& [k, v] : e.css) {
    if (k == property) {
      const bool px = v.size() > 2 && v.compare(v.size() - 2, 2, "px") == 0;
      value = px ? std::strtof(v.c_str(), nullptr) : otherwise;
    }
  }
  return value;
}

// The operations, the same values as src/speed.rs: what each one changes
// before the layout that is counted
class Change {
 public:
  Change(const std::string& operation, Case& tree, const Built& built)
      : operation_(operation) {
    for (std::size_t i = 0; i < tree.elements.size(); i++) {
      if (tree.elements[i].mid) {
        element_ = &tree.elements[i];
        leaf_ = built.nodes[i];
      }
    }
    if (leaf_ == nullptr && operation.rfind("leaf-", 0) == 0) {
      std::fputs("the tree marks no leaf with data-mid\n", stderr);
      std::exit(1);
    }
    root_ = built.nodes[0];
    if (element_ != nullptr) {
      height_ = points(*element_, "height", 20) + 6;
    }
    const float width = points(tree.elements[0], "width", 0);
    width_ = width > 0 ? width * 0.8f : 864;
  }

  void apply() {
    if (operation_ == "leaf-size") {
      if (element_->measure) {
        element_->measure->words += 40;
        YGNodeMarkDirty(leaf_);
      } else {
        YGNodeStyleSetHeight(leaf_, height_);
      }
    } else if (operation_ == "leaf-style") {
      YGNodeStyleSetPosition(leaf_, YGEdgeLeft, 3);
    } else if (operation_ == "root-resize") {
      YGNodeStyleSetWidth(root_, width_);
    }
  }

 private:
  const std::string operation_;
  Element* element_ = nullptr;
  YGNodeRef leaf_ = nullptr;
  YGNodeRef root_ = nullptr;
  float height_ = 0;
  float width_ = 0;
};

// With repetitions, prints the counts of the repetition at the lower quartile
// of cycles, with rounding on as a new configuration has it. With none, prints
// the boxes after the operation, without rounding
inline std::size_t heapInUse() {
  const auto info = mallinfo2();
  return info.uordblks + info.hblkhd;
}

inline int speed(
    long errata,
    const std::string& operation,
    int repetitions,
    const char* path) {
  std::ifstream file(path);
  std::string line;
  Case tree;
  if (!std::getline(file, line) || !parseLine(line, tree)) {
    std::fprintf(stderr, "no tree in %s\n", path);
    return 1;
  }
  const Config config(errata, repetitions > 0 ? 1.0f : 0.0f);

  struct Run {
    std::uint64_t cycles, instructions;
    std::size_t allocations, bytes;
  };
  std::vector<Run> runs;
  Counters counters;
  try {
    // The heap the tree holds, as Memory.cpp of the benchmark counts it
    if (operation == "memory") {
      const std::size_t empty = heapInUse();
      const Built built = buildCase(tree, config);
      const std::size_t made = heapInUse();
      calculate(tree, built);
      std::printf(
          "nodes=%zu after_build=%zu after_layout=%zu\n",
          built.nodes.size(),
          made - empty,
          heapInUse() - empty);
      return 0;
    }
    for (int i = 0; i < std::max(repetitions, 1); i++) {
      // Its own copy: leaf-size changes the text of a measured leaf
      Case copy = tree;
      const Built built = buildCase(copy, config);
      Change change(operation, copy, built);
      if (operation != "full") {
        calculate(copy, built);
      }
      const std::size_t allocations = gAllocations;
      const std::size_t bytes = gBytes;
      Run run{};
      counters.start();
      change.apply();
      calculate(copy, built);
      const bool whole = counters.stop(run.cycles, run.instructions);
      run.allocations = gAllocations - allocations;
      run.bytes = gBytes - bytes;
      if (repetitions == 0) {
        std::printf("%s", copy.id.c_str());
        for (const auto& box : readBoxes(copy, built, false)) {
          for (const float value : box) {
            std::printf(" %.4f", value);
          }
        }
        std::puts("");
        return 0;
      }
      if (whole) {
        runs.push_back(run);
      }
    }
  } catch (const Unsupported& missing) {
    std::printf("%s !%s\n", tree.id.c_str(), missing.name.c_str());
    return 0;
  }
  if (runs.empty()) {
    std::fputs("the counters were never on the CPU for a whole run\n", stderr);
    return 3;
  }
  std::sort(runs.begin(), runs.end(), [](const Run& a, const Run& b) {
    return a.cycles < b.cycles;
  });
  const Run& run = runs[runs.size() / 4];
  std::printf(
      "cycles=%llu instructions=%llu allocations=%zu bytes=%zu\n",
      static_cast<unsigned long long>(run.cycles),
      static_cast<unsigned long long>(run.instructions),
      run.allocations,
      run.bytes);
  return 0;
}

} // namespace nacar
