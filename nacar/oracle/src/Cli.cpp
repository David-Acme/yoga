/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Repro.h"
#include "nacar/oracle/src/Scenario.h"
#include "nacar/oracle/src/Shrink.h"

namespace {

using nacar::oracle::Baseline;
using nacar::oracle::FailureKind;
using nacar::oracle::Report;
using nacar::oracle::Scenario;

constexpr std::size_t KEY_SIZE = 192;

struct Options {
  std::uint64_t seeds = 1000;
  std::uint64_t first = 1;
  std::size_t steps = nacar::oracle::DEFAULT_STEPS;
  bool grid = false;
  bool lanes = false;
  bool historyErrata = false;
  bool isolate = true;
  bool checkModel = false;
  bool finalLayoutOnly = false;
  bool twice = false;
  bool magnitudes = false;
  bool perSeed = false;
  bool extended = false;
  bool depth = false;
  bool depthBlind = false;
  float scale = 0.0F;
  std::size_t clusters = 0;
  std::uint64_t reproSeed = 0;
  bool hasReproSeed = false;
  std::uint64_t detailSeed = 0;
  bool hasDetailSeed = false;
  std::uint64_t traceSeed = 0;
  bool hasTraceSeed = false;
  std::string scenarioText;
  bool hasScenario = false;
  std::string against;
};

/** Fixed-size record a forked child writes back to the parent. */
struct SeedSummary {
  std::uint64_t seed = 0;
  std::uint64_t fingerprint = 0;
  std::uint64_t secondFingerprint = 0;
  std::uint32_t stepsRun = 0;
  std::uint32_t mismatchSteps = 0;
  std::uint32_t nonFiniteSteps = 0;
  std::uint32_t asserted = 0;
  std::uint32_t assertStep = 0;
  std::uint32_t modelMismatch = 0;
  std::uint32_t nondeterministic = 0;
  double maxDelta = 0.0;
  std::uint32_t mismatchVisibleSteps = 0;
  std::uint32_t nonFiniteVisibleSteps = 0;
  std::uint32_t dirtySteps = 0;
  std::uint32_t depthSteps = 0;
  std::array<char, KEY_SIZE> depthMessage{};
  std::uint32_t roundingSteps = 0;
  std::array<char, KEY_SIZE> roundingMessage{};
  std::uint32_t overflowSteps = 0;
  std::array<char, KEY_SIZE> overflowMessage{};
  std::uint32_t silentSteps = 0;
  std::array<char, KEY_SIZE> silentMessage{};
  std::array<char, KEY_SIZE> mismatchKey{};
  std::array<char, KEY_SIZE> nonFiniteKey{};
  std::array<char, KEY_SIZE> assertMessage{};
  std::array<char, KEY_SIZE> modelMessage{};
  std::array<std::uint32_t, nacar::oracle::FAILURE_KIND_COUNT> kindSteps{};
  std::array<std::array<char, KEY_SIZE>, nacar::oracle::FAILURE_KIND_COUNT>
      kindKeys{};
};

void copyText(std::array<char, KEY_SIZE>& target, const std::string& text) {
  std::snprintf(target.data(), target.size(), "%s", text.c_str());
}

std::string formatPoints(double points) {
  std::array<char, 32> buffer{};
  std::snprintf(buffer.data(), buffer.size(), "%.9g points", points);
  return buffer.data();
}

nacar::oracle::RunOptions runOptions(const Options& options) {
  return {
      .checkModel = options.checkModel,
      .layoutEveryStep = !options.finalLayoutOnly,
      .magnitudes = options.magnitudes,
      .depth = options.depth,
      .depthBlind = options.depthBlind,
      .scale = options.scale};
}

nacar::oracle::Scenario scenarioOf(std::uint64_t seed, const Options& options) {
  if (options.extended) {
    return nacar::oracle::generateExtended(
        seed, options.steps, options.historyErrata);
  }
  if (options.lanes) {
    return nacar::oracle::generateLanes(seed, options.steps);
  }
  return nacar::oracle::generate(seed, options.grid, options.steps);
}

SeedSummary summarize(
    std::uint64_t seed,
    const Scenario& scenario,
    const Options& options) {
  SeedSummary summary;
  summary.seed = seed;
  const auto report = nacar::oracle::runScenario(scenario, runOptions(options));
  summary.fingerprint = report.fingerprint;
  summary.stepsRun = static_cast<std::uint32_t>(report.stepsRun);
  summary.mismatchSteps = static_cast<std::uint32_t>(report.mismatchSteps());
  summary.nonFiniteSteps = static_cast<std::uint32_t>(report.nonFiniteSteps());
  summary.dirtySteps = static_cast<std::uint32_t>(report.dirtySteps);
  summary.depthSteps = static_cast<std::uint32_t>(report.depthSteps);
  copyText(summary.depthMessage, report.depthDetail);
  summary.roundingSteps = static_cast<std::uint32_t>(report.roundingSteps);
  copyText(summary.roundingMessage, report.roundingDetail);
  summary.overflowSteps = static_cast<std::uint32_t>(report.overflowSteps);
  copyText(summary.overflowMessage, report.overflowDetail);
  summary.silentSteps = static_cast<std::uint32_t>(report.silentSteps);
  copyText(summary.silentMessage, report.silentDetail);
  for (const auto& failure : report.failures) {
    summary.maxDelta = std::max(summary.maxDelta, failure.maxDelta);
    if (failure.mismatch && failure.visible) {
      summary.mismatchVisibleSteps += 1;
    }
    if (failure.nonFinite && failure.visible) {
      summary.nonFiniteVisibleSteps += 1;
    }
  }
  summary.asserted = report.asserted ? 1U : 0U;
  summary.assertStep = static_cast<std::uint32_t>(report.assertStep);
  copyText(summary.assertMessage, report.assertMessage);
  summary.modelMismatch = report.modelMismatch.empty() ? 0U : 1U;
  copyText(summary.modelMessage, report.modelMismatch);
  copyText(
      summary.mismatchKey,
      nacar::oracle::firstKey(report, FailureKind::Mismatch));
  copyText(
      summary.nonFiniteKey,
      nacar::oracle::firstKey(report, FailureKind::NonFinite));
  for (std::size_t index = 0; index < nacar::oracle::FAILURE_KIND_COUNT;
       ++index) {
    const auto kind = static_cast<FailureKind>(index);
    summary.kindSteps[index] =
        static_cast<std::uint32_t>(report.findingSteps(kind));
    copyText(summary.kindKeys[index], nacar::oracle::firstKey(report, kind));
  }
  if (options.twice) {
    const auto again =
        nacar::oracle::runScenario(scenario, runOptions(options));
    summary.secondFingerprint = again.fingerprint;
    summary.nondeterministic =
        again.fingerprint != report.fingerprint ? 1U : 0U;
  }
  return summary;
}

/** Runs one seed in a child so that a sanitizer abort is recorded, not fatal.
 */
bool runIsolated(
    std::uint64_t seed,
    const Options& options,
    SeedSummary& summary,
    int& signal) {
  std::array<int, 2> descriptors{};
  if (pipe(descriptors.data()) != 0) {
    std::perror("pipe");
    std::exit(2);
  }
  const auto pid = fork();
  if (pid == 0) {
    close(descriptors[0]);
    const auto result = summarize(seed, scenarioOf(seed, options), options);
    const auto* bytes = reinterpret_cast<const char*>(&result);
    std::size_t written = 0;
    while (written < sizeof(result)) {
      const auto count =
          write(descriptors[1], bytes + written, sizeof(result) - written);
      if (count <= 0) {
        break;
      }
      written += static_cast<std::size_t>(count);
    }
    _exit(0);
  }
  close(descriptors[1]);
  std::size_t read = 0;
  auto* out = reinterpret_cast<char*>(&summary);
  while (read < sizeof(summary)) {
    const auto count =
        ::read(descriptors[0], out + read, sizeof(summary) - read);
    if (count <= 0) {
      break;
    }
    read += static_cast<std::size_t>(count);
  }
  close(descriptors[0]);
  int status = 0;
  waitpid(pid, &status, 0);
  if (WIFSIGNALED(status)) {
    signal = WTERMSIG(status);
    return false;
  }
  return read == sizeof(summary);
}

struct Cluster {
  std::uint64_t seeds = 0;
  std::uint64_t firstSeed = 0;
  std::uint64_t visibleSeeds = 0;
  double maxDelta = 0.0;
};

void addCluster(
    std::map<std::string, Cluster>& clusters,
    const std::string& key,
    std::uint64_t seed,
    bool visible,
    double maxDelta) {
  auto& cluster = clusters[key];
  if (cluster.seeds == 0) {
    cluster.firstSeed = seed;
  }
  cluster.seeds += 1;
  cluster.visibleSeeds += visible ? 1U : 0U;
  cluster.maxDelta = std::max(cluster.maxDelta, maxDelta);
}

Options parse(int argc, char** argv) {
  Options options;
  for (int index = 1; index < argc; ++index) {
    const std::string arg = argv[index];
    const auto value = [&]() -> std::string {
      if (index + 1 >= argc) {
        std::cerr << arg << " needs a value\n";
        std::exit(2);
      }
      return argv[++index];
    };
    if (arg == "--seeds") {
      options.seeds = std::stoull(value());
    } else if (arg == "--first") {
      options.first = std::stoull(value());
    } else if (arg == "--steps") {
      options.steps = std::stoull(value());
    } else if (arg == "--scale") {
      options.scale = std::stof(value());
    } else if (arg == "--grid") {
      options.grid = true;
    } else if (arg == "--grid-lanes") {
      options.grid = true;
      options.lanes = true;
    } else if (arg == "--history-errata") {
      options.historyErrata = true;
    } else if (arg == "--depth") {
      options.depth = true;
    } else if (arg == "--depth-blind") {
      options.depth = true;
      options.depthBlind = true;
    } else if (arg == "--no-isolate") {
      options.isolate = false;
    } else if (arg == "--check-model") {
      options.checkModel = true;
    } else if (arg == "--final-layout-only") {
      options.finalLayoutOnly = true;
    } else if (arg == "--twice") {
      options.twice = true;
    } else if (arg == "--magnitudes") {
      options.magnitudes = true;
    } else if (arg == "--per-seed") {
      options.perSeed = true;
    } else if (arg == "--clusters") {
      options.clusters = std::stoull(value());
    } else if (arg == "--detail-seed") {
      options.detailSeed = std::stoull(value());
      options.hasDetailSeed = true;
    } else if (arg == "--trace-seed") {
      options.traceSeed = std::stoull(value());
      options.hasTraceSeed = true;
    } else if (arg == "--scenario") {
      options.scenarioText = value();
      options.hasScenario = true;
    } else if (arg == "--against") {
      options.against = value();
    } else if (arg == "--pass") {
      if (value() != "extended") {
        std::cerr << "only --pass extended exists\n";
        std::exit(2);
      }
      options.extended = true;
    } else if (arg == "--repro-seed") {
      options.reproSeed = std::stoull(value());
      options.hasReproSeed = true;
    } else {
      std::cerr << "unknown option " << arg << "\n";
      std::exit(2);
    }
  }
  return options;
}

int printDetail(const Options& options, std::uint64_t seed) {
  const auto scenario = scenarioOf(seed, options);
  const auto report = nacar::oracle::runScenario(scenario, runOptions(options));
  std::cout << "seed " << seed << " steps " << report.stepsRun << "\n";
  if (report.depthSteps != 0) {
    std::cout << "depth_steps " << report.depthSteps << " first "
              << report.depthDetail << "\n";
  }
  if (report.roundingSteps != 0) {
    std::cout << "rounding_steps " << report.roundingSteps << " first "
              << report.roundingDetail << "\n";
  }
  if (report.overflowSteps != 0) {
    std::cout << "overflow_steps " << report.overflowSteps << " first "
              << report.overflowDetail << "\n";
  }
  if (report.silentSteps != 0) {
    std::cout << "silent_steps " << report.silentSteps << " first "
              << report.silentDetail << "\n";
  }
  for (const auto& failure : report.failures) {
    std::cout << "step " << failure.step << " " << failure.label;
    if (failure.mismatch) {
      std::cout << "  MISMATCH " << failure.mismatchDetail;
    }
    if (failure.nonFinite) {
      std::cout << "  NONFINITE " << failure.nonFiniteDetail;
    }
    if (options.magnitudes) {
      std::cout << (failure.visible ? "  VISIBLE" : "  invisible")
                << " max_delta " << formatPoints(failure.maxDelta);
    }
    std::cout << "\n";
  }
  return 0;
}

int printTrace(const Options& options, std::uint64_t seed) {
  const auto scenario = scenarioOf(seed, options);
  auto run = runOptions(options);
  run.trace = true;
  const auto report = nacar::oracle::runScenario(scenario, run);
  for (const auto& line : report.trace) {
    std::cout << line << "\n";
  }
  return 0;
}

std::string verdictOf(const Report& report) {
  if (report.asserted) {
    return "asserted";
  }
  for (std::size_t index = 0; index < nacar::oracle::FAILURE_KIND_COUNT;
       ++index) {
    const auto kind = static_cast<FailureKind>(index);
    const auto key = nacar::oracle::firstKey(report, kind);
    if (!key.empty()) {
      return std::string{nacar::oracle::failureKindName(kind)} + " " + key;
    }
  }
  return "clean";
}

int printScenario(const std::string& text) {
  try {
    std::cout << verdictOf(
                     nacar::oracle::runScenario(
                         nacar::oracle::deserialize(text)))
              << "\n";
  } catch (const std::invalid_argument& error) {
    std::cerr << error.what() << "\n";
    return 2;
  }
  return 0;
}

std::string verdictOnBinary(
    const std::string& binary,
    const Scenario& scenario) {
  const auto command = "'" + binary + "' --scenario '" +
      nacar::oracle::serialize(scenario) + "'";
  std::FILE* pipe = popen(command.c_str(), "r");
  if (pipe == nullptr) {
    throw std::runtime_error{"cannot run " + binary};
  }
  std::array<char, KEY_SIZE> chunk{};
  std::string output;
  while (std::fgets(chunk.data(), chunk.size(), pipe) != nullptr) {
    output += chunk.data();
  }
  if (pclose(pipe) != 0) {
    throw std::runtime_error{"baseline run failed: " + command};
  }
  while (!output.empty() && output.back() == '\n') {
    output.pop_back();
  }
  return output;
}

int printRepro(const Options& options, std::uint64_t seed) {
  const auto scenario = scenarioOf(seed, options);
  const auto report = nacar::oracle::runScenario(scenario);
  auto kind = FailureKind::Mismatch;
  auto key = nacar::oracle::firstKey(report, kind);
  if (key.empty()) {
    kind = FailureKind::NonFinite;
    key = nacar::oracle::firstKey(report, kind);
  }
  if (key.empty()) {
    std::cout << "seed " << seed << " does not fail\n";
    return 0;
  }
  const auto* failure = kind == FailureKind::Mismatch ? report.firstMismatch()
                                                      : report.firstNonFinite();
  Baseline baseline;
  if (!options.against.empty()) {
    baseline = [&options](const Scenario& candidate) {
      return verdictOnBinary(options.against, candidate) == "clean";
    };
    if (!baseline(scenario)) {
      std::cout << "seed " << seed << " also fails on the baseline\n";
      return 0;
    }
  }
  const auto minimal = nacar::oracle::shrink(scenario, kind, key, baseline);
  std::cout << "// seed " << seed << ", key: " << key << ", steps "
            << minimal.steps.size() << "\n// first failing step "
            << failure->step << ": "
            << (kind == FailureKind::Mismatch ? failure->mismatchDetail
                                              : failure->nonFiniteDetail)
            << "\n"
            << nacar::oracle::reproduce(minimal, "Seed" + std::to_string(seed));
  return 0;
}

std::string identifierOf(const char* name) {
  std::string text = name;
  std::replace(text.begin(), text.end(), '-', '_');
  return text;
}

int printExtendedRepro(const Options& options, std::uint64_t seed) {
  const auto scenario = scenarioOf(seed, options);
  const auto report = nacar::oracle::runScenario(scenario);
  bool any = false;
  for (std::size_t index = 0; index < nacar::oracle::FAILURE_KIND_COUNT;
       ++index) {
    const auto kind = static_cast<FailureKind>(index);
    const auto* finding = report.firstFinding(kind);
    if (finding == nullptr) {
      continue;
    }
    any = true;
    const auto minimal = nacar::oracle::shrink(scenario, kind, finding->key);
    std::cout << "// seed " << seed << ", class "
              << nacar::oracle::failureKindName(kind)
              << ", key: " << finding->key << ", steps " << minimal.steps.size()
              << "\n// first failing step " << finding->step << ": "
              << finding->detail << "\n"
              << nacar::oracle::reproduce(
                     minimal,
                     "Seed" + std::to_string(seed) + "_" +
                         identifierOf(nacar::oracle::failureKindName(kind)));
  }
  if (!any) {
    std::cout << "seed " << seed << " does not fail\n";
  }
  return 0;
}

int runExtendedPass(const Options& options) {
  if (!nacar::oracle::HAS_EXTENDED) {
    std::cerr << "--pass extended needs YGNodeClone, YGNodeSetNodeType and "
                 "YGConfigSetErrata\n";
    return 2;
  }
  constexpr std::size_t CLASS_COUNT = nacar::oracle::FAILURE_KIND_COUNT;
  const auto started = std::chrono::steady_clock::now();
  std::uint64_t seedsRun = 0;
  std::uint64_t stepsRun = 0;
  std::uint64_t depthSteps = 0;
  std::uint64_t depthSeeds = 0;
  std::uint64_t roundingSteps = 0;
  std::uint64_t roundingSeeds = 0;
  std::uint64_t overflowSteps = 0;
  std::uint64_t overflowSeeds = 0;
  std::uint64_t silentSteps = 0;
  std::uint64_t silentSeeds = 0;
  std::uint64_t assertSeeds = 0;
  std::uint64_t crashSeeds = 0;
  std::uint64_t modelSeeds = 0;
  std::uint64_t nondeterministicSeeds = 0;
  std::uint64_t fingerprint = 1469598103934665603ULL;
  std::array<std::uint64_t, CLASS_COUNT> classSteps{};
  std::array<std::uint64_t, CLASS_COUNT> classSeeds{};
  std::array<std::map<std::string, Cluster>, CLASS_COUNT> clusters;
  std::vector<std::string> notes;

  for (std::uint64_t seed = options.first; seed < options.first + options.seeds;
       ++seed) {
    SeedSummary summary;
    int signal = 0;
    bool ok = true;
    if (options.isolate) {
      ok = runIsolated(seed, options, summary, signal);
    } else {
      summary = summarize(seed, scenarioOf(seed, options), options);
    }
    seedsRun += 1;
    if (!ok) {
      crashSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " died with signal " +
          std::to_string(signal) + " (" + strsignal(signal) + ")");
      continue;
    }
    stepsRun += summary.stepsRun;
    for (std::size_t index = 0; index < CLASS_COUNT; ++index) {
      if (summary.kindSteps[index] == 0) {
        continue;
      }
      classSteps[index] += summary.kindSteps[index];
      classSeeds[index] += 1;
      addCluster(
          clusters[index], summary.kindKeys[index].data(), seed, false, 0.0);
    }
    if (summary.depthSteps != 0) {
      depthSteps += summary.depthSteps;
      depthSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " depth " +
          summary.depthMessage.data());
    }
    if (summary.roundingSteps != 0) {
      roundingSteps += summary.roundingSteps;
      roundingSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " rounding " +
          summary.roundingMessage.data());
    }
    if (summary.overflowSteps != 0) {
      overflowSteps += summary.overflowSteps;
      overflowSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " overflow " +
          summary.overflowMessage.data());
    }
    if (summary.silentSteps != 0) {
      silentSteps += summary.silentSteps;
      silentSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " silent container " +
          summary.silentMessage.data());
    }
    if (summary.asserted != 0) {
      assertSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " step " +
          std::to_string(summary.assertStep) +
          " threw: " + summary.assertMessage.data());
    }
    if (summary.modelMismatch != 0) {
      modelSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) +
          " model: " + summary.modelMessage.data());
    }
    if (summary.nondeterministic != 0) {
      nondeterministicSeeds += 1;
      notes.push_back("seed " + std::to_string(seed) + " is not deterministic");
    }
    fingerprint = (fingerprint ^ summary.fingerprint) * 1099511628211ULL;
  }

  const auto elapsed =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - started)
          .count();
  std::cout << "mode extended" << (options.historyErrata ? " history" : "")
            << " first " << options.first << " seeds " << seedsRun
            << " steps/seed " << options.steps << "\n"
            << "steps_run " << stepsRun << "\n";
  for (std::size_t index = 0; index < CLASS_COUNT; ++index) {
    std::cout << nacar::oracle::failureKindName(static_cast<FailureKind>(index))
              << "_steps " << classSteps[index] << " seeds "
              << classSeeds[index] << "\n";
  }
  if (options.depth) {
    std::cout << "depth_steps " << depthSteps << " seeds " << depthSeeds
              << "\n";
  }
  std::cout << "rounding_steps " << roundingSteps << " seeds " << roundingSeeds
            << "\n";
  std::cout << "overflow_steps " << overflowSteps << " seeds " << overflowSeeds
            << "\n"
            << "silent_steps " << silentSteps << " seeds " << silentSeeds
            << "\n";
  std::cout << "assert_seeds " << assertSeeds << "\n"
            << "crash_seeds " << crashSeeds << "\n"
            << "model_mismatch_seeds " << modelSeeds << "\n"
            << "nondeterministic_seeds " << nondeterministicSeeds << "\n"
            << "fingerprint " << std::hex << std::setw(16) << std::setfill('0')
            << fingerprint << std::dec << "\n";
  std::cerr << "elapsed_seconds " << elapsed << "\n";

  for (std::size_t index = 0; index < CLASS_COUNT; ++index) {
    const auto kind = static_cast<FailureKind>(index);
    const auto name = nacar::oracle::failureKindName(kind);
    std::vector<std::pair<std::string, Cluster>> ordered(
        clusters[index].begin(), clusters[index].end());
    if (ordered.empty()) {
      continue;
    }
    std::stable_sort(
        ordered.begin(),
        ordered.end(),
        [](const auto& left, const auto& right) {
          return left.second.seeds > right.second.seeds;
        });
    std::cout << "\n" << name << " clusters " << ordered.size() << "\n";
    for (const auto& [key, cluster] : ordered) {
      std::cout << "  " << cluster.seeds << " seeds  first_seed "
                << cluster.firstSeed << "  " << key << "\n";
    }
    for (std::size_t rank = 0; rank < ordered.size() && rank < options.clusters;
         ++rank) {
      const auto& [key, cluster] = ordered[rank];
      const auto scenario = scenarioOf(cluster.firstSeed, options);
      const auto minimal = nacar::oracle::shrink(scenario, kind, key);
      std::cout << "\n// cluster " << key << " (" << cluster.seeds
                << " seeds), minimal steps " << minimal.steps.size() << "\n"
                << nacar::oracle::reproduce(
                       minimal,
                       "Extended" + identifierOf(name) + "Cluster" +
                           std::to_string(rank));
    }
  }

  if (!notes.empty()) {
    std::cout << "\nnotes\n";
    for (std::size_t index = 0; index < notes.size() && index < 50; ++index) {
      std::cout << "  " << notes[index] << "\n";
    }
  }
  return crashSeeds + assertSeeds + nondeterministicSeeds + modelSeeds +
              depthSeeds ==
          0
      ? 0
      : 1;
}

} // namespace

int main(int argc, char** argv) {
  const auto options = parse(argc, argv);
  if (options.extended &&
      (options.grid || options.hasDetailSeed || options.hasTraceSeed ||
       !options.against.empty())) {
    std::cerr << "--pass extended takes neither --grid, --detail-seed, "
                 "--trace-seed nor --against\n";
    return 2;
  }
  if (options.historyErrata && !options.extended) {
    std::cerr << "--history-errata needs --pass extended\n";
    return 2;
  }
  if (options.hasScenario) {
    return printScenario(options.scenarioText);
  }
  if (options.hasReproSeed) {
    return options.extended ? printExtendedRepro(options, options.reproSeed)
                            : printRepro(options, options.reproSeed);
  }
  if (options.hasDetailSeed) {
    return printDetail(options, options.detailSeed);
  }
  if (options.hasTraceSeed) {
    return printTrace(options, options.traceSeed);
  }
  if (options.depth && !NACAR_ORACLE_HAS_DEPTH) {
    std::cerr << "--depth needs a Yoga with the depth API\n";
    return 2;
  }
  if (options.grid && !nacar::oracle::HAS_GRID) {
    std::cerr << "--grid needs a Yoga with the grid API\n";
    return 2;
  }
  if (options.lanes && !nacar::oracle::HAS_GRID_LANES) {
    std::cerr << "--grid-lanes needs a Yoga with grid lanes\n";
    return 2;
  }
  if (options.extended) {
    return runExtendedPass(options);
  }

  const auto started = std::chrono::steady_clock::now();
  std::uint64_t seedsRun = 0;
  std::uint64_t stepsRun = 0;
  std::uint64_t mismatchSteps = 0;
  std::uint64_t mismatchSeeds = 0;
  std::uint64_t nonFiniteSteps = 0;
  std::uint64_t dirtySteps = 0;
  std::uint64_t nonFiniteSeeds = 0;
  std::uint64_t depthSteps = 0;
  std::uint64_t depthSeeds = 0;
  std::uint64_t roundingSteps = 0;
  std::uint64_t roundingSeeds = 0;
  std::uint64_t overflowSteps = 0;
  std::uint64_t overflowSeeds = 0;
  std::uint64_t silentSteps = 0;
  std::uint64_t silentSeeds = 0;
  std::uint64_t assertSeeds = 0;
  std::uint64_t crashSeeds = 0;
  std::uint64_t modelSeeds = 0;
  std::uint64_t nondeterministicSeeds = 0;
  std::uint64_t mismatchVisibleSeeds = 0;
  std::uint64_t mismatchVisibleSteps = 0;
  std::uint64_t nonFiniteVisibleSeeds = 0;
  std::uint64_t nonFiniteVisibleSteps = 0;
  std::uint64_t fingerprint = 1469598103934665603ULL;
  std::map<std::string, Cluster> mismatchClusters;
  std::map<std::string, Cluster> nonFiniteClusters;
  std::vector<std::string> notes;

  for (std::uint64_t seed = options.first; seed < options.first + options.seeds;
       ++seed) {
    SeedSummary summary;
    int signal = 0;
    bool ok = true;
    if (options.isolate) {
      ok = runIsolated(seed, options, summary, signal);
    } else {
      summary = summarize(seed, scenarioOf(seed, options), options);
    }
    seedsRun += 1;
    if (options.perSeed && ok) {
      std::cout << "seed " << seed << " mismatch_steps "
                << summary.mismatchSteps << " nonfinite_steps "
                << summary.nonFiniteSteps << " visible_mismatch_steps "
                << summary.mismatchVisibleSteps << " visible_nonfinite_steps "
                << summary.nonFiniteVisibleSteps << " first_key "
                << summary.mismatchKey.data() << " dirty_steps "
                << summary.dirtySteps << "\n";
    }
    if (!ok) {
      crashSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " died with signal " +
          std::to_string(signal) + " (" + strsignal(signal) + ")");
      continue;
    }
    stepsRun += summary.stepsRun;
    mismatchSteps += summary.mismatchSteps;
    nonFiniteSteps += summary.nonFiniteSteps;
    dirtySteps += summary.dirtySteps;
    if (summary.mismatchSteps != 0) {
      mismatchSeeds += 1;
      const bool visible = summary.mismatchVisibleSteps != 0;
      mismatchVisibleSeeds += visible ? 1U : 0U;
      mismatchVisibleSteps += summary.mismatchVisibleSteps;
      addCluster(
          mismatchClusters,
          summary.mismatchKey.data(),
          seed,
          visible,
          summary.maxDelta);
    }
    if (summary.nonFiniteSteps != 0) {
      nonFiniteSeeds += 1;
      const bool visible = summary.nonFiniteVisibleSteps != 0;
      nonFiniteVisibleSeeds += visible ? 1U : 0U;
      nonFiniteVisibleSteps += summary.nonFiniteVisibleSteps;
      addCluster(
          nonFiniteClusters,
          summary.nonFiniteKey.data(),
          seed,
          visible,
          summary.maxDelta);
    }
    if (summary.depthSteps != 0) {
      depthSteps += summary.depthSteps;
      depthSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " depth " +
          summary.depthMessage.data());
    }
    if (summary.roundingSteps != 0) {
      roundingSteps += summary.roundingSteps;
      roundingSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " rounding " +
          summary.roundingMessage.data());
    }
    if (summary.overflowSteps != 0) {
      overflowSteps += summary.overflowSteps;
      overflowSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " overflow " +
          summary.overflowMessage.data());
    }
    if (summary.silentSteps != 0) {
      silentSteps += summary.silentSteps;
      silentSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " silent container " +
          summary.silentMessage.data());
    }
    if (summary.asserted != 0) {
      assertSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) + " step " +
          std::to_string(summary.assertStep) +
          " threw: " + summary.assertMessage.data());
    }
    if (summary.modelMismatch != 0) {
      modelSeeds += 1;
      notes.push_back(
          "seed " + std::to_string(seed) +
          " model: " + summary.modelMessage.data());
    }
    if (summary.nondeterministic != 0) {
      nondeterministicSeeds += 1;
      notes.push_back("seed " + std::to_string(seed) + " is not deterministic");
    }
    fingerprint = (fingerprint ^ summary.fingerprint) * 1099511628211ULL;
  }

  const auto elapsed =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - started)
          .count();
  std::cout << "mode "
            << (options.lanes ? "grid-lanes" : (options.grid ? "grid" : "flex"))
            << " first " << options.first << " seeds " << seedsRun
            << " steps/seed " << options.steps << "\n"
            << "steps_run " << stepsRun << "\n"
            << "mismatch_steps " << mismatchSteps << " seeds " << mismatchSeeds
            << "\n"
            << "nonfinite_steps " << nonFiniteSteps << " seeds "
            << nonFiniteSeeds << "\n"
            << "dirty_steps " << dirtySteps << "\n";
  if (options.depth) {
    std::cout << "depth_steps " << depthSteps << " seeds " << depthSeeds
              << "\n";
  }
  std::cout << "rounding_steps " << roundingSteps << " seeds " << roundingSeeds
            << "\n";
  std::cout << "overflow_steps " << overflowSteps << " seeds " << overflowSeeds
            << "\n"
            << "silent_steps " << silentSteps << " seeds " << silentSeeds
            << "\n";
  std::cout << "assert_seeds " << assertSeeds << "\n"
            << "crash_seeds " << crashSeeds << "\n"
            << "model_mismatch_seeds " << modelSeeds << "\n"
            << "nondeterministic_seeds " << nondeterministicSeeds << "\n"
            << "fingerprint " << std::hex << std::setw(16) << std::setfill('0')
            << fingerprint << std::dec << "\n";
  if (options.magnitudes) {
    std::cout << "mismatch_visible_seeds " << mismatchVisibleSeeds
              << " invisible " << mismatchSeeds - mismatchVisibleSeeds << "\n"
              << "mismatch_visible_steps " << mismatchVisibleSteps
              << " invisible " << mismatchSteps - mismatchVisibleSteps << "\n"
              << "nonfinite_visible_seeds " << nonFiniteVisibleSeeds
              << " invisible " << nonFiniteSeeds - nonFiniteVisibleSeeds << "\n"
              << "nonfinite_visible_steps " << nonFiniteVisibleSteps
              << " invisible " << nonFiniteSteps - nonFiniteVisibleSteps
              << "\n";
  }
  std::cerr << "elapsed_seconds " << elapsed << "\n";

  const auto printClusters = [&](const char* title,
                                 const std::map<std::string, Cluster>& clusters,
                                 FailureKind kind) {
    std::vector<std::pair<std::string, Cluster>> ordered(
        clusters.begin(), clusters.end());
    std::stable_sort(
        ordered.begin(),
        ordered.end(),
        [](const auto& left, const auto& right) {
          return left.second.seeds > right.second.seeds;
        });
    std::cout << "\n" << title << " clusters " << ordered.size() << "\n";
    for (const auto& [key, cluster] : ordered) {
      std::cout << "  " << cluster.seeds << " seeds  first_seed "
                << cluster.firstSeed << "  " << key;
      if (options.magnitudes) {
        std::cout << "  visible " << cluster.visibleSeeds << " invisible "
                  << cluster.seeds - cluster.visibleSeeds << "  max_delta "
                  << formatPoints(cluster.maxDelta);
      }
      std::cout << "\n";
    }
    for (std::size_t index = 0;
         index < ordered.size() && index < options.clusters;
         ++index) {
      const auto& [key, cluster] = ordered[index];
      const auto scenario = scenarioOf(cluster.firstSeed, options);
      const auto minimal = nacar::oracle::shrink(scenario, kind, key);
      std::cout << "\n// cluster " << key << " (" << cluster.seeds
                << " seeds), minimal steps " << minimal.steps.size() << "\n"
                << nacar::oracle::reproduce(
                       minimal,
                       std::string{title} + "Cluster" + std::to_string(index));
    }
  };
  printClusters("mismatch", mismatchClusters, FailureKind::Mismatch);
  printClusters("nonfinite", nonFiniteClusters, FailureKind::NonFinite);

  if (!notes.empty()) {
    std::cout << "\nnotes\n";
    for (std::size_t index = 0; index < notes.size() && index < 50; ++index) {
      std::cout << "  " << notes[index] << "\n";
    }
  }
  return crashSeeds + assertSeeds + nondeterministicSeeds + modelSeeds +
              depthSeeds ==
          0
      ? 0
      : 1;
}
