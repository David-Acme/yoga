/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <atomic>
#include <bitset>
#include <cstdint>

#include <yoga/Yoga.h>
#include <yoga/algorithm/SizingMode.h>
#include <yoga/enums/Errata.h>
#include <yoga/enums/ExperimentalFeature.h>
#include <yoga/enums/LogLevel.h>

// Tag struct used to form the opaque YGConfigRef for the public C API
struct YGConfig {};

namespace facebook::yoga {

class Config;
class Node;

using ExperimentalFeatureSet = std::bitset<ordinalCount<ExperimentalFeature>()>;

// Whether a cached measurement answers a new request, comparing available sizes
// exactly or, for CacheReusesNearbySizes, on the pixel grid. Defined in
// Cache.cpp
template <bool ReusesNearbySizes>
bool canUseCachedMeasurementComparing(
    SizingMode widthMode,
    float availableWidth,
    SizingMode heightMode,
    float availableHeight,
    SizingMode lastWidthMode,
    float lastAvailableWidth,
    SizingMode lastHeightMode,
    float lastAvailableHeight,
    float lastComputedWidth,
    float lastComputedHeight,
    float marginRow,
    float marginColumn,
    const Config* config);

using CachedMeasurementTest =
    decltype(&canUseCachedMeasurementComparing<false>);

// A config holds the test its errata select, so that no comparison reads them
constexpr CachedMeasurementTest cachedMeasurementTestFor(const Errata errata) {
  return (errata & Errata::CacheReusesNearbySizes) != Errata::None
      ? canUseCachedMeasurementComparing<true>
      : canUseCachedMeasurementComparing<false>;
}

constexpr float cacheToleranceFor(const Errata errata) {
  return (errata & Errata::CacheReusesNearbySizes) != Errata::None ? 0.0001f
                                                                   : 0.0f;
}

// Counts the changes to a config that a layout had read: the only ones that a
// cached layout can depend on. A config keeps the count of its last one and a
// node the count at which its cached layout was computed or checked, so a node
// at the current count has nothing to check. 0 stands for a cached layout that
// no longer holds, so the count skips it. Only Config.cpp writes it, and no
// inline function of a header reads it: a DLL does not share such a variable.
// Relaxed: a config is not changed while a tree that uses it is laid out, so
// whatever hands the tree to a thread hands it the change, and a count read
// late for another tree's config only leaves an older stamp.
extern std::atomic<uint32_t> gConfigEpoch;

// The count, for code in headers
uint32_t configEpoch();

// Whether the change counted `change` came after `stamp`. The count wraps, so
// this holds while fewer than 2^31 counted changes separate them
constexpr bool isConfigChangeAfter(
    const uint32_t change,
    const uint32_t stamp) {
  return static_cast<int32_t>(change - stamp) > 0;
}

// Whether a layout has read a config since its last counted change. A copy has
// not been read
class LayoutReadMark {
 public:
  constexpr LayoutReadMark() noexcept = default;
  constexpr LayoutReadMark(const LayoutReadMark& /*other*/) noexcept {}
  LayoutReadMark& operator=(const LayoutReadMark&) = delete;

  // Layouts of trees that share a config may run on several threads at once
  void set() const noexcept {
    if (!read_.load(std::memory_order_relaxed)) {
      read_.store(true, std::memory_order_relaxed);
    }
  }

  // Whether it was set, which it is no longer
  bool take() noexcept {
    return read_.exchange(false, std::memory_order_relaxed);
  }

 private:
  mutable std::atomic<bool> read_{false};
};

// Whether moving a node from an old to new config should dirty previously
// calculated layout results.
bool configUpdateInvalidatesLayout(
    const Config& oldConfig,
    const Config& newConfig);

class YG_EXPORT Config : public ::YGConfig {
 public:
  explicit constexpr Config(YGLogger logger) : logger_{logger} {}

  void setUseWebDefaults(bool useWebDefaults);
  bool useWebDefaults() const {
    return useWebDefaults_;
  }

  void setExperimentalFeatureEnabled(ExperimentalFeature feature, bool enabled);
  bool isExperimentalFeatureEnabled(ExperimentalFeature feature) const {
    return experimentalFeatures_.test(static_cast<size_t>(feature));
  }

  bool useWebFlexBasis() const {
    return experimentalFeatures_.test(
        static_cast<size_t>(ExperimentalFeature::WebFlexBasis));
  }

  ExperimentalFeatureSet getEnabledExperiments() const;

  void setErrata(Errata errata);
  void addErrata(Errata errata);
  void removeErrata(Errata errata);
  Errata getErrata() const {
    return errata_;
  }
  bool hasErrata(Errata errata) const {
    return (errata_ & errata) != Errata::None;
  }

  CachedMeasurementTest getCachedMeasurementTest() const {
    return cachedMeasurementTest_;
  }
  // How far apart two sizes of a cache key may be and still match: 0, or
  // 0.0001 under CacheReusesNearbySizes
  float getCacheTolerance() const {
    return cacheTolerance_;
  }

  void setPointScaleFactor(float pointScaleFactor);
  float getPointScaleFactor() const {
    return pointScaleFactor_;
  }

  void setContext(void* context);
  void* getContext() const;

  uint32_t getVersion() const noexcept {
    return version_;
  }

  // gConfigEpoch at the last change that a layout has to see, or 0
  uint32_t changedAt() const noexcept {
    return changedAt_;
  }

  // Said by whatever makes a cached layout depend on this config
  void markReadByLayout() const noexcept {
    readByLayout_.set();
  }

  void setLogger(YGLogger logger);
  void log(
      const yoga::Node* node,
      LogLevel logLevel,
      const char* format,
      va_list args) const;

  void setCloneNodeCallback(YGCloneNodeFunc cloneNode);
  YGNodeRef
  cloneNode(YGNodeConstRef node, YGNodeConstRef owner, size_t childIndex) const;

#if defined(_WIN32)
  static const Config& getDefault();
#else
  static constexpr const Config& getDefault() {
    return defaultConfig_;
  }
#endif

 private:
  // Counts a change of what layout reads. Returns whether a layout had read the
  // config, so that something may depend on what it was
  bool recordChange();

#if !defined(_WIN32)
  // NOLINTNEXTLINE(facebook-hte-NonPodStaticDeclaration)
  static constinit const Config defaultConfig_;
#endif

  YGCloneNodeFunc cloneNodeCallback_{nullptr};
  YGLogger logger_{};

  bool useWebDefaults_ : 1 = false;
  LayoutReadMark readByLayout_;

  uint32_t version_ = 0;
  ExperimentalFeatureSet experimentalFeatures_{};
  Errata errata_ = Errata::MinSizeUndefinedInsteadOfAuto |
      Errata::FlexFirstPassUsesRunningTotals |
      Errata::FitContentRowKeepsMaxContentWidth |
      Errata::FlexFromClampedFlexBasis |
      Errata::PercentHeightAgainstIndefiniteOwner |
      Errata::ContentSizedPercentWidthUnresolved |
      Errata::FlexItemPercentMinMaxAgainstContainerOwner |
      Errata::FlexAspectRatioUsesBorderBox |
      Errata::FlexAspectRatioOverridesCrossSize |
      Errata::FlexFactorSumBelowOneIgnored;
  float pointScaleFactor_ = 1.0f;
  float cacheTolerance_ = cacheToleranceFor(errata_);
  uint32_t changedAt_ = 0;
  CachedMeasurementTest cachedMeasurementTest_ =
      cachedMeasurementTestFor(errata_);
  void* context_ = nullptr;
};

#if !defined(_WIN32)
inline constexpr Config Config::defaultConfig_{nullptr};
#endif

inline Config* resolveRef(const YGConfigRef ref) {
  return static_cast<Config*>(ref);
}

inline const Config* resolveRef(const YGConfigConstRef ref) {
  return static_cast<const Config*>(ref);
}

} // namespace facebook::yoga
