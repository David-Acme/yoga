/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/config/Config.h>
#include <yoga/debug/Log.h>
#include <yoga/node/Node.h>
#include <yoga/node/RoundingEpoch.h>

namespace facebook::yoga {

constinit std::atomic<uint32_t> gConfigEpoch{1};

uint32_t configEpoch() {
  return gConfigEpoch.load(std::memory_order_relaxed);
}

static uint32_t nextConfigEpoch() {
  uint32_t current = gConfigEpoch.load(std::memory_order_relaxed);
  uint32_t next = 0;
  do {
    next = current + 1 == 0 ? 1 : current + 1;
  } while (!gConfigEpoch.compare_exchange_weak(
      current, next, std::memory_order_relaxed));
  return next;
}

bool configUpdateInvalidatesLayout(
    const Config& oldConfig,
    const Config& newConfig) {
  return oldConfig.getErrata() != newConfig.getErrata() ||
      oldConfig.getEnabledExperiments() != newConfig.getEnabledExperiments() ||
      oldConfig.getPointScaleFactor() != newConfig.getPointScaleFactor() ||
      oldConfig.useWebDefaults() != newConfig.useWebDefaults();
}

bool Config::recordChange() {
  version_++;
  const bool wasRead = readByLayout_.take();
  if (wasRead) {
    changedAt_ = nextConfigEpoch();
  }
  return wasRead;
}

void Config::setUseWebDefaults(bool useWebDefaults) {
  if (useWebDefaults_ != useWebDefaults) {
    useWebDefaults_ = useWebDefaults;
    recordChange();
  }
}

void Config::setExperimentalFeatureEnabled(
    ExperimentalFeature feature,
    bool enabled) {
  if (isExperimentalFeatureEnabled(feature) != enabled) {
    experimentalFeatures_.set(static_cast<size_t>(feature), enabled);
    recordChange();
  }
}

ExperimentalFeatureSet Config::getEnabledExperiments() const {
  return experimentalFeatures_;
}

void Config::setErrata(Errata errata) {
  if (errata_ != errata) {
    errata_ = errata;
    cachedMeasurementTest_ = cachedMeasurementTestFor(errata_);
    cacheTolerance_ = cacheToleranceFor(errata_);
    recordChange();
  }
}

void Config::addErrata(Errata errata) {
  if (!hasErrata(errata)) {
    errata_ |= errata;
    cachedMeasurementTest_ = cachedMeasurementTestFor(errata_);
    cacheTolerance_ = cacheToleranceFor(errata_);
    recordChange();
  }
}

void Config::removeErrata(Errata errata) {
  if (hasErrata(errata)) {
    errata_ &= (~errata);
    cachedMeasurementTest_ = cachedMeasurementTestFor(errata_);
    cacheTolerance_ = cacheToleranceFor(errata_);
    recordChange();
  }
}

void Config::setPointScaleFactor(float pointScaleFactor) {
  if (pointScaleFactor_ != pointScaleFactor) {
    pointScaleFactor_ = pointScaleFactor;
    if (recordChange()) {
      invalidateRounding();
    }
  }
}

void Config::setContext(void* context) {
  context_ = context;
}

void* Config::getContext() const {
  return context_;
}

void Config::setLogger(YGLogger logger) {
  logger_ = logger;
}

void Config::log(
    const yoga::Node* node,
    LogLevel logLevel,
    const char* format,
    va_list args) const {
  const auto logger = logger_ != nullptr ? logger_ : getDefaultLogger();
  logger(this, node, unscopedEnum(logLevel), format, args);
}

void Config::setCloneNodeCallback(YGCloneNodeFunc cloneNode) {
  cloneNodeCallback_ = cloneNode;
}

YGNodeRef Config::cloneNode(
    YGNodeConstRef node,
    YGNodeConstRef owner,
    size_t childIndex) const {
  YGNodeRef clone = nullptr;
  if (cloneNodeCallback_ != nullptr) {
    clone = cloneNodeCallback_(node, owner, childIndex);
  }
  if (clone == nullptr) {
    clone = YGNodeClone(node);
  }
  return clone;
}

#if defined(_WIN32)
/*static*/ const Config& Config::getDefault() {
  static constexpr Config config{nullptr};
  return config;
}
#endif

} // namespace facebook::yoga
