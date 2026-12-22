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
#include <string_view>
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

/** Clone sessions only: a write to a node still shared with the original
 * copies that node first, and its ancestors before it, as a persistent tree
 * requires. Top-down, so every copy is attached to an owned parent. */
void ensurePath(Model& model, std::size_t node, std::vector<Edit>& out) {
  std::vector<std::size_t> path;
  for (auto current = node; current != NO_NODE;
       current = model.node(current).parent) {
    path.push_back(current);
  }
  for (auto current = path.rbegin(); current != path.rend(); ++current) {
    const auto& state = model.node(*current);
    if (!state.shared || state.parent == NO_NODE) {
      continue;
    }
    const auto& siblings = model.node(state.parent).children;
    const auto index = static_cast<std::size_t>(
        std::find(siblings.begin(), siblings.end(), *current) -
        siblings.begin());
    const Edit copy{
        .kind = EditKind::EnsureOwned,
        .node = *current,
        .parent = state.parent,
        .index = index,
        .measured = state.measured};
    model.apply(copy);
    out.push_back(copy);
  }
}

void ensureOwnership(Model& model, const Edit& edit, std::vector<Edit>& out) {
  if (!model.cloneMode()) {
    return;
  }
  switch (edit.kind) {
    case EditKind::Set:
    case EditKind::Leaf:
    case EditKind::MarkDirty:
    case EditKind::SetConfig:
    case EditKind::SetNodeType:
    case EditKind::Remove:
      ensurePath(model, edit.node, out);
      return;
    case EditKind::Insert:
      ensurePath(model, edit.parent, out);
      return;
    default:
      return;
  }
}

void emit(Model& model, std::vector<Edit>& out, const Edit& edit) {
  if (edit.kind == EditKind::Set && droppable(edit.prop) &&
      model.skipsNextSetting()) {
    return;
  }
  ensureOwnership(model, edit, out);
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

/** A random value of one slot. A grid lanes tree draws displays that are
 * mostly lanes, and its root always is one, so that the trees reach that
 * layout. */
Value styleValue(
    const Model& model,
    std::size_t node,
    Prop prop,
    Random& random) {
  if (model.lanes() && prop == Prop::Display) {
    return node == 0 ? lanesDisplay() : randomLanesDisplay(random);
  }
  return randomValue(prop, model.grid(), random);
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
      if (isAlwaysApplied(prop) || (model.lanes() && prop == Prop::Display) ||
          random.below(3) == 0) {
        emit(
            model,
            out,
            makeSet(node, prop, sub, styleValue(model, node, prop, random)));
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
  // Restyling keeps the root's display random in a lanes tree too
  const auto value = model.lanes() && prop == Prop::Display
      ? randomLanesDisplay(random)
      : randomValue(prop, grid, random);
  emit(model, out, makeSet(node, prop, sub, value));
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
  std::size_t config = 0;
  if (model.extended()) {
    config = random.below(CONFIG_POOL);
  }
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::NewNode,
          .node = child,
          .measured = measured,
          .config = config});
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

std::string displayOf(
    Model& model,
    const Step& step,
    Random& random,
    std::vector<Edit>& out) {
  constexpr std::array<YGDisplay, 3> CHOICES = {
      YGDisplayFlex, YGDisplayNone, YGDisplayContents};
  const auto live = model.alive();
  const auto node = live[step.target % live.size()];
  emit(
      model,
      out,
      makeSet(
          node,
          Prop::Display,
          0,
          Value::ofNumber(static_cast<float>(CHOICES[random.below(3)]))));
  return "display";
}

std::string setConfigOf(
    Model& model,
    const Step& step,
    Random& random,
    std::vector<Edit>& out) {
  const auto live = model.alive();
  const auto node = live[step.target % live.size()];
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::SetConfig,
          .node = node,
          .config = random.below(CONFIG_POOL)});
  return "setconfig";
}

std::string setNodeTypeOf(
    Model& model,
    const Step& step,
    Random& random,
    std::vector<Edit>& out) {
  const auto live = model.alive();
  const auto node = live[step.target % live.size()];
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::SetNodeType,
          .node = node,
          .text = random.below(2) == 0});
  return "nodetype";
}

/** Changes one pool config in place, so every node that uses it sees the
 * change. Only the original tree does this: a clone session shares its configs.
 */
std::string configMutate(
    Model& model,
    const Step& step,
    Random& random,
    std::vector<Edit>& out) {
  const auto config = static_cast<std::size_t>(step.target % CONFIG_POOL);
  if (random.below(2) == 0) {
    emit(
        model,
        out,
        Edit{
            .kind = EditKind::ConfigScale,
            .config = config,
            .scale = CONFIG_SCALES[random.below(CONFIG_SCALES.size())]});
    return "configscale";
  }
  std::uint64_t draw = 0;
  emit(
      model,
      out,
      Edit{
          .kind = EditKind::ConfigErrata,
          .config = config,
          .errata = static_cast<std::uint32_t>(draw = random.next()) &
              model.errataDrawn(),
          .features = static_cast<std::uint32_t>(draw >> 32U) & 3U});
  return "configerrata";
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

std::string planOp(Model& model, const Step& step, std::vector<Edit>& out) {
  Random random{step.entropy};
  switch (static_cast<std::size_t>(step.op) % EXT_OP_COUNT) {
    case 0:
    case 1:
    case 2:
      return restyle(model, step, random, out);
    case 3:
    case 4:
      return add(model, step, random, out);
    case 5:
      return displayOf(model, step, random, out);
    case 6:
      return remeasure(model, step, random, out);
    case 7:
    case 8:
      return move(model, step, random, out);
    case 9:
      return remove(model, step, out);
    case 10:
      return setConfigOf(model, step, random, out);
    case 11:
      return setNodeTypeOf(model, step, random, out);
    case 12:
      if (!model.cloneMode()) {
        return configMutate(model, step, random, out);
      }
      return "none";
    default:
      return "none";
  }
}

Edit extendedLayout(const Step& step, bool inClone) {
  return Edit{
      .kind = EditKind::Layout,
      .width = step.width % 5 == 0 ? YGUndefined
                                   : static_cast<float>(step.width % 481),
      .height = step.height % 5 == 0 ? YGUndefined
                                     : static_cast<float>(step.height % 481),
      .rtl = step.direction % 2 == 1,
      .inClone = inClone};
}

} // namespace

std::uint32_t errataMask(bool history) {
  std::uint32_t mask = 0;
  for (std::uint32_t bit = 0; bit < 31; ++bit) {
    const std::uint32_t flag = 1U << bit;
    // A value that is no flag of the enum has no name
    if (std::string_view{YGErrataToString(static_cast<YGErrata>(flag))} !=
        "unknown") {
      mask |= flag;
    }
  }
  return history ? mask : mask & ~HISTORY_ERRATA;
}

Model::Model(const Scenario& scenario)
    : scaleIndex_{scenario.scale},
      grid_{scenario.grid},
      lanes_{scenario.lanes},
      errataDrawn_{errataMask(scenario.historyErrata)},
      dropped_{scenario.dropped},
      extended_{scenario.extended} {
  nodes_.reserve(MAX_NODES);
}

Model Model::cloneSession() const {
  Model copy = *this;
  copy.cloneMode_ = true;
  for (std::size_t index = 1; index < copy.nodes_.size(); ++index) {
    copy.nodes_[index].shared = copy.nodes_[index].alive;
  }
  return copy;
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
      state.config = edit.config;
      state.text = edit.measured;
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
    case EditKind::CloneStart:
    case EditKind::CloneEnd:
      return;
    case EditKind::SetConfig:
      nodes_[edit.node].config = edit.config;
      return;
    case EditKind::ConfigNew:
      configs_[edit.config] = ConfigState{
          .scale = edit.scale,
          .errata = edit.errata,
          .features = edit.features};
      return;
    case EditKind::ConfigScale:
      configs_[edit.config].scale = edit.scale;
      return;
    case EditKind::ConfigErrata:
      configs_[edit.config].errata = edit.errata;
      configs_[edit.config].features = edit.features;
      return;
    case EditKind::SetNodeType:
      nodes_[edit.node].text = edit.text;
      return;
    case EditKind::EnsureOwned:
      nodes_[edit.node].shared = false;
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

ExtPlanner::ExtPlanner(const Scenario& scenario)
    : original_{scenario}, rootEntropy_{scenario.rootEntropy} {}

void ExtPlanner::planRoot(std::vector<Edit>& out) {
  Random random{rootEntropy_};
  original_.configs().resize(CONFIG_POOL);
  for (std::size_t index = 0; index < CONFIG_POOL; ++index) {
    std::uint64_t draw = 0;
    emit(
        original_,
        out,
        Edit{
            .kind = EditKind::ConfigNew,
            .config = index,
            .scale = CONFIG_SCALES[random.below(CONFIG_SCALES.size())],
            .errata = static_cast<std::uint32_t>(draw = random.next()) &
                original_.errataDrawn(),
            .features = static_cast<std::uint32_t>(draw >> 32U) & 3U});
  }
  emit(
      original_,
      out,
      Edit{
          .kind = EditKind::NewNode,
          .node = 0,
          .config = random.below(CONFIG_POOL)});
  initialStyle(original_, 0, random, out);
}

std::string ExtPlanner::planStep(const Step& step, std::vector<Edit>& out) {
  if (endPending_) {
    clone_.reset();
    endPending_ = false;
  }
  if (clone_) {
    const auto label = planOp(*clone_, step, out);
    out.push_back(extendedLayout(step, true));
    remaining_ -= 1;
    if (remaining_ == 0) {
      out.push_back(Edit{.kind = EditKind::CloneEnd});
      original_.adoptSettings(*clone_);
      endPending_ = true;
    }
    return "clone:" + label;
  }
  if (static_cast<std::size_t>(step.op) % EXT_OP_COUNT == CLONE_OP) {
    remaining_ = 1 + static_cast<std::size_t>(step.entropy % 3);
    clone_ = original_.cloneSession();
    out.push_back(Edit{.kind = EditKind::CloneStart});
    return "clonestart";
  }
  const auto label = planOp(original_, step, out);
  out.push_back(extendedLayout(step, false));
  return label;
}

std::size_t ExtPlanner::settingCount() const {
  const auto clone = clone_ ? clone_->settingCount() : 0;
  return std::max(original_.settingCount(), clone);
}

} // namespace nacar::oracle
