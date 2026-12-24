/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Shrink.h"

#include <algorithm>
#include <cstddef>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {
namespace {

bool reproduces(
    const Scenario& scenario,
    FailureKind kind,
    const std::string& key,
    const Baseline& baseline) {
  return firstKey(runScenario(scenario), kind) == key &&
      (!baseline || baseline(scenario));
}

bool removeSteps(
    Scenario& best,
    FailureKind kind,
    const std::string& key,
    const Baseline& baseline) {
  bool changed = false;
  std::size_t granularity = 2;
  while (best.steps.size() >= 2) {
    const auto count = best.steps.size();
    const auto chunk = (count + granularity - 1) / granularity;
    bool reduced = false;
    for (std::size_t start = 0; start < count; start += chunk) {
      Scenario candidate = best;
      const auto end = std::min(start + chunk, count);
      candidate.steps.erase(
          candidate.steps.begin() + static_cast<std::ptrdiff_t>(start),
          candidate.steps.begin() + static_cast<std::ptrdiff_t>(end));
      if (!candidate.steps.empty() &&
          reproduces(candidate, kind, key, baseline)) {
        best = std::move(candidate);
        granularity = std::max<std::size_t>(granularity - 1, 2);
        reduced = true;
        changed = true;
        break;
      }
    }
    if (!reduced) {
      if (granularity >= count) {
        break;
      }
      granularity = std::min(count, granularity * 2);
    }
  }
  return changed;
}

bool dropSettings(
    Scenario& best,
    std::size_t settings,
    FailureKind kind,
    const std::string& key,
    const Baseline& baseline) {
  bool changed = false;
  bool progress = true;
  while (progress) {
    progress = false;
    for (std::size_t chunk = settings; chunk >= 1; chunk /= 2) {
      for (std::size_t start = 0; start < settings; start += chunk) {
        Scenario candidate = best;
        bool added = false;
        for (std::size_t ordinal = start;
             ordinal < std::min(start + chunk, settings);
             ++ordinal) {
          const auto& dropped = candidate.dropped;
          if (std::find(dropped.begin(), dropped.end(), ordinal) ==
              dropped.end()) {
            candidate.dropped.push_back(ordinal);
            added = true;
          }
        }
        if (added && reproduces(candidate, kind, key, baseline)) {
          best = std::move(candidate);
          changed = true;
          progress = true;
        }
      }
    }
  }
  return changed;
}

bool simplifyStep(
    Scenario& best,
    std::size_t index,
    FailureKind kind,
    const std::string& key,
    const Baseline& baseline) {
  bool changed = false;
  const auto attempt = [&](auto&& change) {
    Scenario candidate = best;
    change(candidate.steps[index]);
    if (candidate.steps[index] != best.steps[index] &&
        reproduces(candidate, kind, key, baseline)) {
      best = std::move(candidate);
      changed = true;
    }
  };
  attempt([](Step& step) { step.target = 0; });
  attempt([](Step& step) { step.destination = 0; });
  attempt([](Step& step) { step.entropy = 0; });
  attempt([](Step& step) { step.width = 0; });
  attempt([](Step& step) { step.height = 0; });
  attempt([](Step& step) { step.direction = 0; });
  return changed;
}

bool simplifyHeader(
    Scenario& best,
    FailureKind kind,
    const std::string& key,
    const Baseline& baseline) {
  bool changed = false;
  if (best.scale != 0) {
    Scenario candidate = best;
    candidate.scale = 0;
    if (reproduces(candidate, kind, key, baseline)) {
      best = std::move(candidate);
      changed = true;
    }
  }
  if (best.rootEntropy != 0) {
    Scenario candidate = best;
    candidate.rootEntropy = 0;
    if (reproduces(candidate, kind, key, baseline)) {
      best = std::move(candidate);
      changed = true;
    }
  }
  return changed;
}

} // namespace

std::string firstKey(const Report& report, FailureKind kind) {
  if (const auto* finding = report.firstFinding(kind)) {
    return finding->key;
  }
  if (kind != FailureKind::Mismatch && kind != FailureKind::NonFinite) {
    return {};
  }
  const auto* failure = kind == FailureKind::Mismatch ? report.firstMismatch()
                                                      : report.firstNonFinite();
  if (failure == nullptr) {
    return {};
  }
  return kind == FailureKind::Mismatch ? failure->mismatchKey
                                       : failure->nonFiniteKey;
}

Scenario shrink(
    const Scenario& scenario,
    FailureKind kind,
    const std::string& key,
    const Baseline& baseline) {
  Scenario best = scenario;
  const auto report = runScenario(best);
  const auto* failure = kind == FailureKind::Mismatch ? report.firstMismatch()
                                                      : report.firstNonFinite();
  if (failure != nullptr) {
    best.steps.resize(failure->step + 1);
  } else if (const auto* finding = report.firstFinding(kind)) {
    best.steps.resize(finding->step + 1);
  }
  bool changed = true;
  while (changed) {
    changed = false;
    changed = removeSteps(best, kind, key, baseline) || changed;
    for (std::size_t index = 0; index < best.steps.size(); ++index) {
      changed = simplifyStep(best, index, kind, key, baseline) || changed;
    }
    changed = simplifyHeader(best, kind, key, baseline) || changed;
    changed = dropSettings(
                  best, runScenario(best).settingCount, kind, key, baseline) ||
        changed;
  }
  return best;
}

} // namespace nacar::oracle
