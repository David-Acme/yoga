/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Model.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Random.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {
namespace {

const std::vector<Value>& defaultStyle() {
  static const std::vector<Value> style = [] {
    std::vector<Value> values(slotCount());
    for (std::size_t index = 0; index < PROP_COUNT; ++index) {
      const auto prop = static_cast<Prop>(index);
      for (std::size_t sub = 0; sub < subCount(prop); ++sub) {
        values[slotOf(prop, sub)] = defaultValue(prop);
      }
    }
    return values;
  }();
  return style;
}

Edit makeSet(std::size_t node, Prop prop, std::size_t sub, Value value) {
  return Edit{
      .kind = EditKind::Set,
      .node = node,
      .sub = sub,
      .prop = prop,
      .value = value};
}

/** Count and track sets drive the planner's own choices, so they always apply.
 */
bool droppable(Prop prop) {
  return !isCountProp(prop) && !isTrackProp(prop);
}

void emit(Model& model, std::vector<Edit>& out, const Edit& edit) {
  if (edit.kind == EditKind::Set && droppable(edit.prop) &&
      model.skipsNextSetting()) {
    return;
  }
  model.apply(edit);
  out.push_back(edit);
}

LeafParams randomLeaf(Random& random) {
  return LeafParams{
      .width = static_cast<float>(random.between(0, 96)),
      .height = static_cast<float>(random.between(1, 24))};
}

std::size_t trackCount(const Model& model, std::size_t node, Prop countProp) {
  return static_cast<std::size_t>(
      model.node(node).style[slotOf(countProp, 0)].number);
}

/** Sets a track list to `count`, filling every newly visible track so no
 * track keeps a value from before a shrink. */
void resizeTracks(
    Model& model,
    std::vector<Edit>& out,
    std::size_t node,
    Prop countProp,
    std::size_t count,
    bool grid,
    Random& random) {
  const auto previous = trackCount(model, node, countProp);
  emit(
      model,
      out,
      makeSet(node, countProp, 0, Value::ofNumber(static_cast<float>(count))));
  for (std::size_t index = previous; index < count; ++index) {
    emit(
        model,
        out,
        makeSet(
            node,
            tracksOf(countProp),
            index,
            randomValue(tracksOf(countProp), grid, random)));
  }
}

/** Gives a new node its style: flex properties sparsely, grid properties and
 * track lists explicitly, so a live node never depends on a Yoga default that
 * the model does not know. */
void initialStyle(
    Model& model,
    std::size_t node,
    Random& random,
    std::vector<Edit>& out) {
  const bool grid = model.grid();
  for (std::size_t index = 0; index < PROP_COUNT; ++index) {
    const auto prop = static_cast<Prop>(index);
    if (!isEnabled(prop, grid) || isTrackProp(prop) || isCountProp(prop)) {
      continue;
    }
    for (std::size_t sub = 0; sub < subCount(prop); ++sub) {
      if (isAlwaysApplied(prop) || random.below(3) == 0) {
        emit(
            model,
            out,
            makeSet(node, prop, sub, randomValue(prop, grid, random)));
      }
    }
  }
  for (std::size_t index = 0; index < PROP_COUNT; ++index) {
    const auto prop = static_cast<Prop>(index);
    if (isCountProp(prop) && isEnabled(prop, grid)) {
      resizeTracks(
          model,
          out,
          node,
          prop,
          static_cast<std::size_t>(random.below(3)),
          grid,
          random);
    }
  }
}

std::vector<std::size_t> nonRootAlive(const Model& model) {
  auto nodes = model.alive();
  nodes.erase(nodes.begin());
  return nodes;
}

std::string restyle(
    Model& model,
    const Step& step,
    Random& random,
    std::vector<Edit>& out) {
  const auto live = model.alive();
  const auto node = live[step.target % live.size()];
  const bool grid = model.grid();
  std::vector<Prop> candidates;
  for (std::size_t index = 0; index < PROP_COUNT; ++index) {
    const auto prop = static_cast<Prop>(index);
    if (isEnabled(prop, grid) && !isTrackProp(prop)) {
      candidates.push_back(prop);
    }
  }
  const auto prop =
      candidates[random.below(static_cast<std::uint32_t>(candidates.size()))];
  const std::string label = std::string{"restyle:"} + propName(prop);
  if (isCountProp(prop)) {
    resizeTracks(model, out, node, prop, random.below(4), grid, random);
    return label;
  }
  std::size_t sub = 0;
  if (subCount(prop) > 1) {
    sub = random.below(static_cast<std::uint32_t>(subCount(prop)));
  }
  emit(model, out, makeSet(node, prop, sub, randomValue(prop, grid, random)));
  return label;
}

std::string
add(Model& model, const Step& step, Random& random, std::vector<Edit>& out) {
  if (model.size() >= MAX_NODES) {
    return "add";
  }
  const auto parents = model.containers();
  const auto parent = parents[step.target % parents.size()];
  const auto siblings = model.node(parent).children.size();
  const auto index = step.destination % (siblings + 1);
  const auto child = model.size();
  const bool measured = random.below(2) == 0;
  emit(
      model,
      out,
      Edit{.kind = EditKind::NewNode, .node = child, .measured = measured});
  if (measured) {
    const auto leaf = randomLeaf(random);
    emit(
        model,
        out,
        Edit{
            .kind = EditKind::Leaf,
            .node = child,
            .width = leaf.width,
            .height = leaf.height});
  }
  initialStyle(model, child, random, out);
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::Insert,
          .node = child,
          .parent = parent,
          .index = index});
  return "add";
}

std::string remeasure(
    Model& model,
    const Step& step,
    Random& random,
    std::vector<Edit>& out) {
  std::vector<std::size_t> leaves;
  for (const auto node : model.alive()) {
    if (model.node(node).measured) {
      leaves.push_back(node);
    }
  }
  if (leaves.empty()) {
    return "remeasure";
  }
  const auto node = leaves[step.target % leaves.size()];
  const auto leaf = randomLeaf(random);
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::Leaf,
          .node = node,
          .width = leaf.width,
          .height = leaf.height});
  emit(model, out, Edit{.kind = EditKind::MarkDirty, .node = node});
  return "remeasure";
}

std::string
move(Model& model, const Step& step, Random& random, std::vector<Edit>& out) {
  const auto candidates = nonRootAlive(model);
  if (candidates.empty()) {
    return "move";
  }
  const auto moved = candidates[step.target % candidates.size()];
  const auto oldParent = model.node(moved).parent;
  const auto inside = model.subtree(moved);
  std::vector<std::size_t> targets;
  for (const auto container : model.containers()) {
    if (std::find(inside.begin(), inside.end(), container) == inside.end()) {
      targets.push_back(container);
    }
  }
  const auto target = targets[step.destination % targets.size()];
  auto siblings = model.node(target).children.size();
  if (target == oldParent) {
    siblings -= 1;
  }
  const auto index = random.below(static_cast<std::uint32_t>(siblings + 1));
  emit(
      model,
      out,
      Edit{.kind = EditKind::Remove, .node = moved, .parent = oldParent});
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::Insert,
          .node = moved,
          .parent = target,
          .index = index});
  return "move";
}

std::string remove(Model& model, const Step& step, std::vector<Edit>& out) {
  const auto candidates = nonRootAlive(model);
  if (candidates.empty()) {
    return "remove";
  }
  const auto node = candidates[step.target % candidates.size()];
  const auto parent = model.node(node).parent;
  emit(
      model,
      out,
      Edit{.kind = EditKind::Remove, .node = node, .parent = parent});
  emit(model, out, Edit{.kind = EditKind::Free, .node = node});
  return "remove";
}

} // namespace

Model::Model(
    std::uint8_t scaleIndex,
    bool grid,
    std::vector<std::size_t> dropped)
    : scaleIndex_{scaleIndex}, grid_{grid}, dropped_{std::move(dropped)} {
  nodes_.reserve(MAX_NODES);
}

bool Model::skipsNextSetting() {
  const auto ordinal = settings_++;
  return std::find(dropped_.begin(), dropped_.end(), ordinal) != dropped_.end();
}

void Model::apply(const Edit& edit) {
  switch (edit.kind) {
    case EditKind::NewNode: {
      if (edit.node != nodes_.size()) {
        std::abort();
      }
      NodeState state;
      state.alive = true;
      state.measured = edit.measured;
      state.style = defaultStyle();
      nodes_.push_back(std::move(state));
      return;
    }
    case EditKind::Set:
      nodes_[edit.node].style[slotOf(edit.prop, edit.sub)] = edit.value;
      return;
    case EditKind::Leaf:
      nodes_[edit.node].leaf =
          LeafParams{.width = edit.width, .height = edit.height};
      return;
    case EditKind::Insert: {
      auto& children = nodes_[edit.parent].children;
      children.insert(
          children.begin() + static_cast<std::ptrdiff_t>(edit.index),
          edit.node);
      nodes_[edit.node].parent = edit.parent;
      return;
    }
    case EditKind::Remove: {
      auto& children = nodes_[edit.parent].children;
      children.erase(std::find(children.begin(), children.end(), edit.node));
      nodes_[edit.node].parent = NO_NODE;
      return;
    }
    case EditKind::Free:
      for (const auto node : subtree(edit.node)) {
        nodes_[node].alive = false;
      }
      return;
    case EditKind::MarkDirty:
    case EditKind::Layout:
      return;
  }
}

std::vector<std::size_t> Model::alive() const {
  std::vector<std::size_t> nodes;
  for (std::size_t index = 0; index < nodes_.size(); ++index) {
    if (nodes_[index].alive) {
      nodes.push_back(index);
    }
  }
  return nodes;
}

std::vector<std::size_t> Model::containers() const {
  std::vector<std::size_t> nodes;
  for (std::size_t index = 0; index < nodes_.size(); ++index) {
    if (nodes_[index].alive && !nodes_[index].measured) {
      nodes.push_back(index);
    }
  }
  return nodes;
}

std::vector<std::size_t> Model::subtree(std::size_t root) const {
  std::vector<std::size_t> order;
  std::vector<std::size_t> stack{root};
  while (!stack.empty()) {
    const auto current = stack.back();
    stack.pop_back();
    order.push_back(current);
    const auto& children = nodes_[current].children;
    stack.insert(stack.end(), children.rbegin(), children.rend());
  }
  return order;
}

void planRoot(Model& model, std::uint64_t rootEntropy, std::vector<Edit>& out) {
  Random random{rootEntropy};
  emit(model, out, Edit{.kind = EditKind::NewNode, .node = 0});
  initialStyle(model, 0, random, out);
}

std::string planStep(Model& model, const Step& step, std::vector<Edit>& out) {
  Random random{step.entropy};
  std::string label = "none";
  switch (step.op % 10) {
    case 0:
    case 1:
    case 2:
      label = restyle(model, step, random, out);
      break;
    case 3:
    case 4:
      label = add(model, step, random, out);
      break;
    case 5:
      label = remeasure(model, step, random, out);
      break;
    case 6:
    case 7:
      label = move(model, step, random, out);
      break;
    case 8:
      label = remove(model, step, out);
      break;
    default:
      break;
  }
  out.push_back(
      Edit{
          .kind = EditKind::Layout,
          .width = step.width % 5 == 0 ? YGUndefined
                                       : static_cast<float>(step.width % 481),
          .height = step.height % 5 == 0
              ? YGUndefined
              : static_cast<float>(step.height % 481),
          .rtl = step.direction % 2 == 1});
  return label;
}

} // namespace nacar::oracle
