/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {

inline constexpr std::size_t NO_NODE = std::numeric_limits<std::size_t>::max();

/** By name, so that a Yoga without one of these flags still builds. */
template <typename Errata>
constexpr std::uint32_t historyErrataOf() {
  std::uint32_t mask = 0;
  if constexpr (requires { Errata::YGErrataPixelGridRoundingFeedsLayout; }) {
    mask |= Errata::YGErrataPixelGridRoundingFeedsLayout;
  }
  if constexpr (requires { Errata::YGErrataCacheReusesNearbySizes; }) {
    mask |= Errata::YGErrataCacheReusesNearbySizes;
  }
  if constexpr (requires { Errata::YGErrataFlexBasisKeptBetweenPasses; }) {
    mask |= Errata::YGErrataFlexBasisKeptBetweenPasses;
  }
  return mask;
}

/** The errata that keep, on purpose, a layout that depends on earlier ones: a
 * live tree may differ from a fresh one under them. */
inline constexpr std::uint32_t HISTORY_ERRATA = historyErrataOf<YGErrata>();

/** The errata that the configs of an extended run draw from: every flag that
 * YGErrata names, less HISTORY_ERRATA unless `history`. */
std::uint32_t errataMask(bool history);

/** Extended pass: configs every tree draws from, their point scales, and the
 * op buckets. */
inline constexpr std::size_t CONFIG_POOL = 3;
inline constexpr std::array<float, 6> CONFIG_SCALES =
    {0.0F, 1.0F, 1.25F, 1.5F, 2.0F, 3.0F};
inline constexpr std::size_t EXT_OP_COUNT = 16;
inline constexpr std::size_t CLONE_OP = 13;

/** One concrete mutation. The live tree and the model both interpret it. */
enum class EditKind : std::uint8_t {
  NewNode,
  Set,
  Leaf,
  Insert,
  Remove,
  Free,
  MarkDirty,
  Layout,
  SetConfig,
  ConfigNew,
  ConfigScale,
  ConfigErrata,
  SetNodeType,
  EnsureOwned,
  CloneStart,
  CloneEnd
};

struct Edit {
  EditKind kind = EditKind::Layout;
  std::size_t node = 0;
  std::size_t parent = 0;
  std::size_t index = 0;
  std::size_t sub = 0;
  Prop prop = Prop::Direction;
  Value value{};
  bool measured = false;
  float width = 0.0F;
  float height = 0.0F;
  bool rtl = false;
  /** Extended pass: config index, config value, node type, and whether a
   * layout checks the clone session's tree. */
  std::size_t config = 0;
  float scale = 0.0F;
  std::uint32_t errata = 0;
  std::uint32_t features = 0;
  bool text = false;
  bool inClone = false;
};

struct NodeState {
  bool alive = false;
  bool measured = false;
  std::size_t parent = NO_NODE;
  std::vector<std::size_t> children;
  std::vector<Value> style;
  LeafParams leaf;
  std::size_t config = 0;
  bool text = false;
  /** Clone session: still shared with the original tree, so a write copies it.
   */
  bool shared = false;
};

/** One entry of the extended pass's config pool. */
struct ConfigState {
  float scale = 1.0F;
  std::uint32_t errata = 0;
  std::uint32_t features = 0;
};

/** The authoritative description of the tree after each edit. */
class Model {
 public:
  /** The empty model that planning `scenario` starts from. */
  explicit Model(const Scenario& scenario);

  void apply(const Edit& edit);

  NodeState& node(std::size_t index) {
    return nodes_[index];
  }
  const NodeState& node(std::size_t index) const {
    return nodes_[index];
  }
  /** Nodes ever created, including freed ones. */
  std::size_t size() const {
    return nodes_.size();
  }
  std::vector<std::size_t> alive() const;
  /** Alive nodes that can hold children (no measure function). */
  std::vector<std::size_t> containers() const;
  /** `root` and its descendants in preorder, following child order. */
  std::vector<std::size_t> subtree(std::size_t root) const;

  float scale() const {
    return SCALES[scaleIndex_];
  }
  std::uint8_t scaleIndex() const {
    return scaleIndex_;
  }
  bool grid() const {
    return grid_;
  }
  /** A grid tree whose containers are mostly grid lanes, with the experimental
   * feature on. */
  bool lanes() const {
    return lanes_;
  }
  /** The errata this run's configs draw from. */
  std::uint32_t errataDrawn() const {
    return errataDrawn_;
  }

  /** Copy for a clone session: every node but the root stays shared. */
  Model cloneSession() const;
  bool cloneMode() const {
    return cloneMode_;
  }
  bool extended() const {
    return extended_;
  }
  std::vector<ConfigState>& configs() {
    return configs_;
  }
  const std::vector<ConfigState>& configs() const {
    return configs_;
  }
  /** Continues the setting numbering of a clone session that has ended. */
  void adoptSettings(const Model& other) {
    settings_ = other.settings_;
  }

  /** Counts one droppable style setting and tells whether it is dropped. */
  bool skipsNextSetting();
  /** Droppable style settings the planner has numbered so far. */
  std::size_t settingCount() const {
    return settings_;
  }

 private:
  std::vector<NodeState> nodes_;
  std::uint8_t scaleIndex_;
  bool grid_;
  bool lanes_;
  std::uint32_t errataDrawn_;
  std::vector<std::size_t> dropped_;
  bool extended_ = false;
  std::size_t settings_ = 0;
  std::vector<ConfigState> configs_;
  bool cloneMode_ = false;
};

/**
 * Calls fn(prop, sub, value) for every slot a fresh tree must set. Flex
 * properties are skipped at their Yoga default; grid properties, counts and
 * tracks are always set, so no default has to match Yoga's own.
 */
template <typename Fn>
void forEachSetting(const Model& model, std::size_t node, const Fn& fn) {
  const auto& state = model.node(node);
  for (std::size_t index = 0; index < PROP_COUNT; ++index) {
    const auto prop = static_cast<Prop>(index);
    if (!isEnabled(prop, model.grid())) {
      continue;
    }
    for (std::size_t sub = 0; sub < subCount(prop); ++sub) {
      if (isTrackProp(prop) &&
          static_cast<std::size_t>(
              state.style[slotOf(countOf(prop), 0)].number) <= sub) {
        continue;
      }
      const auto& value = state.style[slotOf(prop, sub)];
      if (needsApplying(prop, sub, value)) {
        fn(prop, sub, value);
      }
    }
  }
}

/** Creates the root with a random style. */
void planRoot(Model& model, std::uint64_t rootEntropy, std::vector<Edit>& out);

/** Plans one step into edits, applying each to the model, and returns the
 * operation label used to cluster failures. */
std::string planStep(Model& model, const Step& step, std::vector<Edit>& out);

/** Plans an extended-pass scenario: the original tree and, between a clone
 * step and its end, one clone session planned on a copy of the original. */
class ExtPlanner {
 public:
  explicit ExtPlanner(const Scenario& scenario);

  void planRoot(std::vector<Edit>& out);
  /** Plans one step, including the layout that ends it. */
  std::string planStep(const Step& step, std::vector<Edit>& out);

  const Model& original() const {
    return original_;
  }
  /** The clone session's model while a session is open, else nullptr. */
  const Model* clone() const {
    return clone_ ? &*clone_ : nullptr;
  }
  std::size_t settingCount() const;

 private:
  Model original_;
  std::optional<Model> clone_;
  std::size_t remaining_ = 0;
  bool endPending_ = false;
  std::uint64_t rootEntropy_;
};

} // namespace nacar::oracle
