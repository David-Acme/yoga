/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Runs one scenario of Scenarios.cpp several times and prints the hardware
// counters of the counted region, user mode only. Linux only.
//
//   <build>/nacar/bench/nacar-bench-counters <shape> <nodes> <operation>
//
// One run of the program prints the counts of the repetition at the lower
// quartile of cycles. A counter that the CPU does not have prints as
// "missing". `run_scenarios.py cycles` compares two builds with it.

#define NACAR_BENCH_NO_MAIN
#include "Scenarios.cpp"

#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <array>
#include <cerrno>

namespace {

struct Event {
  const char* name;
  std::uint32_t type;
  std::uint64_t config;
};

constexpr std::array<Event, 4> kEvents = {{
    {"cycles", PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES},
    {"instructions", PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS},
    {"branch-misses", PERF_TYPE_HARDWARE, PERF_COUNT_HW_BRANCH_MISSES},
    {"l1d-misses",
     PERF_TYPE_HW_CACHE,
     PERF_COUNT_HW_CACHE_L1D | (PERF_COUNT_HW_CACHE_OP_READ << 8) |
         (PERF_COUNT_HW_CACHE_RESULT_MISS << 16)},
}};

// One count for each event, in the order of kEvents.
using Counts = std::array<std::uint64_t, kEvents.size()>;

// The events the CPU has, in one group, so they count the same instructions.
class Counters {
 public:
  Counters() {
    for (std::size_t i = 0; i < kEvents.size(); ++i) {
      perf_event_attr attributes{};
      attributes.size = sizeof(attributes);
      attributes.type = kEvents[i].type;
      attributes.config = kEvents[i].config;
      attributes.disabled = leader_ < 0;
      attributes.exclude_kernel = 1;
      attributes.exclude_hv = 1;
      attributes.read_format = PERF_FORMAT_GROUP |
          PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
      const int fd = static_cast<int>(
          syscall(SYS_perf_event_open, &attributes, 0, -1, leader_, 0));
      if (fd < 0) {
        if (errno == ENOENT || errno == EOPNOTSUPP || errno == ENODEV) {
          continue;
        }
        std::fprintf(
            stderr,
            "perf_event_open %s: %s. User-mode counters need "
            "kernel.perf_event_paranoid of 2 or less.\n",
            kEvents[i].name,
            std::strerror(errno));
        std::exit(3);
      }
      if (leader_ < 0) {
        leader_ = fd;
      }
      open_[i] = true;
    }
    if (leader_ < 0) {
      std::fprintf(stderr, "this CPU has none of the hardware counters\n");
      std::exit(3);
    }
  }

  bool has(std::size_t event) const {
    return open_[event];
  }

  void start() {
    ioctl(leader_, PERF_EVENT_IOC_RESET, PERF_IOC_FLAG_GROUP);
    ioctl(leader_, PERF_EVENT_IOC_ENABLE, PERF_IOC_FLAG_GROUP);
  }

  // False if the group shared the CPU's counters and so counted only a part.
  bool stop(Counts& counts) {
    ioctl(leader_, PERF_EVENT_IOC_DISABLE, PERF_IOC_FLAG_GROUP);
    // Number of events, time enabled, time running, then one value each.
    std::array<std::uint64_t, 3 + kEvents.size()> data{};
    if (read(leader_, data.data(), sizeof(data)) < 0) {
      std::perror("reading the counters");
      std::exit(3);
    }
    std::size_t next = 3;
    for (std::size_t i = 0; i < kEvents.size(); ++i) {
      counts[i] = open_[i] ? data[next++] : 0;
    }
    // RESET clears the counts but not the times, so compare what was added.
    const std::uint64_t enabled = data[1] - enabled_;
    const std::uint64_t running = data[2] - running_;
    enabled_ = data[1];
    running_ = data[2];
    return running != 0 && running == enabled;
  }

 private:
  std::array<bool, kEvents.size()> open_{};
  int leader_ = -1;
  std::uint64_t enabled_ = 0;
  std::uint64_t running_ = 0;
};

} // namespace

int main(int argc, char** argv) {
  Options options;
  if (argc != 4 || !parseOptions(argc, argv, options)) {
    printUsage();
    return 2;
  }

  const int repetitions = options.nodes >= 10000 ? 10 : 40;
  Counters counters;
  std::vector<Counts> runs;
  std::uint64_t hash = 14695981039346656037ull;
  for (int repetition = 0; repetition < repetitions; ++repetition) {
    Tree tree;
    tree.leaves.reserve(options.nodes);
    build(tree, options);
    if (options.operation != Operation::Full) {
      layout(tree, kRootWidth);
    }
    Counts counts{};
    counters.start();
    runOperation(tree, options);
    if (counters.stop(counts)) {
      runs.push_back(counts);
    }
    if (repetition == 0) {
      std::size_t counted = 0;
      hashLayout(tree.root, hash, counted);
    }
    YGNodeFreeRecursive(tree.root);
  }

  if (runs.empty()) {
    std::fprintf(
        stderr,
        "the counters were never on the CPU for a whole repetition. Is "
        "another profiler running?\n");
    return 3;
  }
  std::sort(runs.begin(), runs.end(), [](const Counts& a, const Counts& b) {
    return a[0] < b[0];
  });
  const Counts& chosen = runs[runs.size() / 4];
  for (std::size_t i = 0; i < kEvents.size(); ++i) {
    if (counters.has(i)) {
      std::printf(
          "%s=%llu ",
          kEvents[i].name,
          static_cast<unsigned long long>(chosen[i]));
    } else {
      std::printf("%s=missing ", kEvents[i].name);
    }
  }
  std::printf("layout_hash=%016llx\n", static_cast<unsigned long long>(hash));
  return 0;
}
