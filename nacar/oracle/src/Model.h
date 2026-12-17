/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/Yoga.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {

inline constexpr std::size_t NO_NODE = std::numeric_limits<std::size_t>::max();

/** One concrete mutation. The live tree and the model both interpret it. */
enum class EditKind : std::uint8_t {
  NewNode,
  Set,
  Leaf,
  Insert,
  Remove,
  Free,
  MarkDirty,
  Layout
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
};

struct NodeState {
  bool alive = false;
  bool measured = false;
  std::size_t parent = NO_NODE;
  std::vector<std::size_t> children;
  std::vector<Value> style;
  LeafParams leaf;
};

/** The authoritative description of the tree after each edit. */
class Model {
 public:
  Model(
      std::uint8_t scaleIndex,
      bool grid,
      std::vector<std::size_t> dropped = {});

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
  std::vector<std::size_t> dropped_;
  std::size_t settings_ = 0;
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

} // namespace nacar::oracle
