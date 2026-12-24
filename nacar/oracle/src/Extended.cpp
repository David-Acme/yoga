/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Extended.h"

#include "nacar/oracle/src/Depth.h"
#include "nacar/oracle/src/EmbedderCopy.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/Invariants.h"
#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Model.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Scenario.h"

#if NACAR_ORACLE_HAS_EXTENDED

namespace nacar::oracle {
namespace {

constexpr std::uint64_t FNV_OFFSET = 1469598103934665603ULL;
constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;

std::uint64_t fold(std::uint64_t hash, std::uint32_t word) {
  return (hash ^ word) * FNV_PRIME;
}

std::string describeFloat(float value) {
  std::ostringstream text;
  text << std::setprecision(9) << static_cast<double>(value) << " (0x"
       << std::hex << std::setw(8) << std::setfill('0') << bitsOf(value) << ")";
  return text.str();
}

std::string formatLayoutArgument(float value) {
  return std::isnan(value) ? std::string{"YGUndefined"} : formatFloat(value);
}

/** The layout experiments of a config, one bit of `features` each. */
constexpr std::array<std::pair<YGExperimentalFeature, const char*>, 2> FEATURES{
    {
        {YGExperimentalFeatureWebFlexBasis,
         "YGExperimentalFeatureWebFlexBasis"},
        {YGExperimentalFeatureFixFlexBasisFitContent,
         "YGExperimentalFeatureFixFlexBasisFitContent"},
    }};

void setFeatures(YGConfigRef config, std::uint32_t features) {
  for (std::size_t bit = 0; bit < FEATURES.size(); ++bit) {
    YGConfigSetExperimentalFeatureEnabled(
        config, FEATURES[bit].first, (features >> bit & 1U) != 0);
  }
}

/** Live handles of one tree and its measure-context storage. The original
 * and a clone session each have one. */
struct TreeState {
  std::array<YGNodeRef, MAX_NODES> refs{};
  std::array<LeafParams, MAX_NODES> leaves{};
};

/** The same final state as `model`, built from scratch with its own configs,
 * node types and settings. Every config of the pool is mirrored, including
 * the ones no node uses. With `unrounded`, every config has point scale 0: the
 * reference of the grid rule. */
class FreshTree {
 public:
  /** `scale` above 0 replaces the scale of every config. */
  FreshTree(const Model& model, float scale, bool unrounded = false) {
    leaves_.resize(MAX_NODES);
    for (const auto& config : model.configs()) {
      auto* ref = YGConfigNew();
      YGConfigSetPointScaleFactor(
          ref, unrounded ? 0.0F : (scale > 0 ? scale : config.scale));
      YGConfigSetErrata(ref, static_cast<YGErrata>(config.errata));
      setFeatures(ref, config.features);
      configs_.push_back(ref);
    }
    for (const auto index : model.alive()) {
      const auto& state = model.node(index);
      refs_[index] = YGNodeNewWithConfig(configs_[state.config]);
      if (state.measured) {
        leaves_[index] = state.leaf;
        YGNodeSetMeasureFunc(refs_[index], measureLeaf);
        YGNodeSetContext(refs_[index], &leaves_[index]);
      }
      YGNodeSetNodeType(
          refs_[index], state.text ? YGNodeTypeText : YGNodeTypeDefault);
      forEachSetting(
          model,
          index,
          [this, index](Prop prop, std::size_t sub, const Value& value) {
            applyProperty(refs_[index], prop, sub, value);
          });
    }
    for (const auto parent : model.alive()) {
      const auto& children = model.node(parent).children;
      for (std::size_t position = 0; position < children.size(); ++position) {
        YGNodeInsertChild(refs_[parent], refs_[children[position]], position);
      }
    }
  }

  FreshTree(const FreshTree&) = delete;
  FreshTree& operator=(const FreshTree&) = delete;
  FreshTree(FreshTree&&) = delete;
  FreshTree& operator=(FreshTree&&) = delete;

  ~FreshTree() {
    if (refs_[0] != nullptr) {
      YGNodeFreeRecursive(refs_[0]);
    }
    for (auto* config : configs_) {
      YGConfigFree(config);
    }
  }

  /** Lays out the root with the step's available size and direction, as the
   * live tree was laid out. */
  void layout(const Edit& edit, bool depth, std::uint64_t entropy) {
    const auto direction = edit.rtl ? YGDirectionRTL : YGDirectionLTR;
    if (depth) {
      layoutWithDepth(refs_[0], edit.width, edit.height, direction, entropy);
    } else {
      YGNodeCalculateLayout(refs_[0], edit.width, edit.height, direction);
    }
  }

  YGNodeRef ref(std::size_t index) const {
    return refs_[index];
  }

  const std::array<YGNodeRef, MAX_NODES>& refs() const {
    return refs_;
  }

 private:
  std::array<YGNodeRef, MAX_NODES> refs_{};
  std::vector<LeafParams> leaves_;
  std::vector<YGConfigRef> configs_;
};

/** The node and its ancestors, in model order, read from `refs`. */
std::vector<YGNodeConstRef> chainOf(
    const Model& model,
    const std::array<YGNodeRef, MAX_NODES>& refs,
    std::size_t node) {
  std::vector<YGNodeConstRef> chain;
  for (auto current = node; current != NO_NODE;
       current = model.node(current).parent) {
    chain.push_back(refs[current]);
  }
  return chain;
}

class Run {
 public:
  Run(const Scenario& scenario, const RunOptions& options)
      : planner_{scenario},
        depth_{options.depth},
        depthBlind_{options.depthBlind},
        scale_{options.scale} {}

  Run(const Run&) = delete;
  Run& operator=(const Run&) = delete;
  Run(Run&&) = delete;
  Run& operator=(Run&&) = delete;

  ~Run() {
    if (inSession_ && clone_.refs[0] != nullptr) {
      YGNodeFreeRecursive(clone_.refs[0]);
    }
    if (original_.refs[0] != nullptr) {
      YGNodeFreeRecursive(original_.refs[0]);
    }
    for (auto* config : configs_) {
      if (config != nullptr) {
        YGConfigFree(config);
      }
    }
  }

  Report execute(const Scenario& scenario) {
    report_.fingerprint = FNV_OFFSET;
    std::vector<Edit> edits;
    try {
      planner_.planRoot(edits);
      label_ = "root";
      for (const auto& edit : edits) {
        apply(edit);
      }
      for (std::size_t index = 0; index < scenario.steps.size(); ++index) {
        step_ = index;
        seen_ = {};
        depthSeen_ = false;
        entropy_ = scenario.steps[index].entropy;
        if (depth_) {
          const auto nodes = writableNodes();
          editDepth(entropy_, nodes);
          editDepthLeaves(entropy_, nodes, depthBlind_);
        }
        edits.clear();
        label_ = planner_.planStep(scenario.steps[index], edits);
        for (const auto& edit : edits) {
          apply(edit);
        }
        report_.stepsRun += 1;
      }
    } catch (const std::exception& error) {
      report_.asserted = true;
      report_.assertStep = step_;
      report_.assertMessage = error.what();
    }
    report_.settingCount = planner_.settingCount();
    return std::move(report_);
  }

 private:
  /** The nodes of the current tree that this step may write: all of them, or
   * in a clone session those the clone owns. */
  std::vector<YGNodeRef> writableNodes() {
    const Model* model = inSession_ ? planner_.clone() : &planner_.original();
    std::vector<YGNodeRef> nodes;
    for (const auto index : model->alive()) {
      const auto ref = (inSession_ ? clone_ : original_).refs[index];
      if (!inSession_ || index == 0 || ref != original_.refs[index]) {
        nodes.push_back(ref);
      }
    }
    return nodes;
  }

  float scaleOf(const Edit& edit) const {
    return scale_ > 0 ? scale_ : edit.scale;
  }

  void checkRounding(YGNodeRef root, const char* which) {
    if (!roundedAsByFullPass(root)) {
      roundingFailure(which);
    }
  }

  void roundingFailure(const std::string& which) {
    report_.roundingSteps += 1;
    if (report_.roundingDetail.empty()) {
      report_.roundingDetail =
          "step " + std::to_string(step_) + " " + label_ + " " + which;
    }
  }

  /** The legacy pass leaves cached subtrees it moved without the flag, so the
   * flags are read but not judged there. */
  void checkFlags(const Model& model, const TreeState& tree) {
    EmbedderCopy& embedder = inSession_ ? cloneCopy_ : originalCopy_;
    const bool followed = embedder.follows(
        model, [&](std::size_t index) { return tree.refs[index]; });
    if (!followed && !legacyRounding(tree.refs[0])) {
      roundingFailure(inSession_ ? "clone flags" : "tree flags");
    }
  }

  void overflowFailure(const std::string& detail) {
    report_.overflowSteps += 1;
    if (report_.overflowDetail.empty()) {
      report_.overflowDetail =
          "step " + std::to_string(step_) + " " + label_ + " " + detail;
    }
  }

  void depthFailure(const std::string& detail) {
    if (depthSeen_) {
      return;
    }
    depthSeen_ = true;
    report_.depthSteps += 1;
    if (report_.depthDetail.empty()) {
      report_.depthDetail =
          "step " + std::to_string(step_) + " " + label_ + " " + detail;
    }
  }

  void apply(const Edit& edit) {
    TreeState& tree = inSession_ ? clone_ : original_;
    switch (edit.kind) {
      case EditKind::ConfigNew:
        configs_[edit.config] = YGConfigNew();
        YGConfigSetPointScaleFactor(configs_[edit.config], scaleOf(edit));
        YGConfigSetErrata(
            configs_[edit.config], static_cast<YGErrata>(edit.errata));
        setFeatures(configs_[edit.config], edit.features);
        return;
      case EditKind::ConfigScale:
        YGConfigSetPointScaleFactor(configs_[edit.config], scaleOf(edit));
        return;
      case EditKind::ConfigErrata:
        YGConfigSetErrata(
            configs_[edit.config], static_cast<YGErrata>(edit.errata));
        setFeatures(configs_[edit.config], edit.features);
        return;
      case EditKind::NewNode: {
        auto* ref = YGNodeNewWithConfig(configs_[edit.config]);
        tree.refs[edit.node] = ref;
        if (edit.measured) {
          YGNodeSetMeasureFunc(ref, measureLeaf);
          YGNodeSetContext(ref, &tree.leaves[edit.node]);
        }
        return;
      }
      case EditKind::Set:
        applyProperty(tree.refs[edit.node], edit.prop, edit.sub, edit.value);
        return;
      case EditKind::Leaf:
        tree.leaves[edit.node] =
            LeafParams{.width = edit.width, .height = edit.height};
        YGNodeSetContext(tree.refs[edit.node], &tree.leaves[edit.node]);
        return;
      case EditKind::Insert:
        YGNodeInsertChild(
            tree.refs[edit.parent], tree.refs[edit.node], edit.index);
        return;
      case EditKind::Remove:
        YGNodeRemoveChild(tree.refs[edit.parent], tree.refs[edit.node]);
        return;
      case EditKind::Free: {
        // A node still shared with the original belongs to the original tree:
        // the clone only drops its reference to it.
        const bool shared =
            inSession_ && clone_.refs[edit.node] == original_.refs[edit.node];
        if (!shared) {
          YGNodeFreeRecursive(tree.refs[edit.node]);
        }
        tree.refs[edit.node] = nullptr;
        return;
      }
      case EditKind::MarkDirty:
        YGNodeMarkDirty(tree.refs[edit.node]);
        return;
      case EditKind::Layout:
        layout(edit);
        return;
      case EditKind::SetConfig:
        YGNodeSetConfig(tree.refs[edit.node], configs_[edit.config]);
        return;
      case EditKind::SetNodeType:
        YGNodeSetNodeType(
            tree.refs[edit.node],
            edit.text ? YGNodeTypeText : YGNodeTypeDefault);
        return;
      case EditKind::EnsureOwned:
        ensureOwned(edit);
        return;
      case EditKind::CloneStart:
        startClone();
        return;
      case EditKind::CloneEnd:
        endClone();
        return;
    }
  }

  /** Copy-on-write of a node still shared with the original. Anything the
   * library already copied during a layout is owned and left alone. */
  void ensureOwned(const Edit& edit) {
    if (!inSession_) {
      throw std::logic_error{"a copy outside a clone session"};
    }
    if (clone_.refs[edit.node] != original_.refs[edit.node]) {
      return;
    }
    auto* copy = YGNodeClone(original_.refs[edit.node]);
    if (edit.measured) {
      YGNodeSetContext(copy, &clone_.leaves[edit.node]);
    }
    YGNodeSwapChild(clone_.refs[edit.parent], copy, edit.index);
    clone_.refs[edit.node] = copy;
  }

  void startClone() {
    if (inSession_) {
      throw std::logic_error{"a clone session is already open"};
    }
    sessionNodes_ = planner_.original().alive();
    std::vector<YGNodeConstRef> nodes;
    for (const auto index : sessionNodes_) {
      nodes.push_back(original_.refs[index]);
    }
    snapshot_ = snapshotOf(nodes);
    depthSnapshot_.clear();
    for (const auto node : nodes) {
      depthSnapshot_.push_back(readDepth(node));
    }
    clone_ = TreeState{};
    clone_.refs[0] = YGNodeClone(original_.refs[0]);
    for (const auto index : sessionNodes_) {
      if (index != 0) {
        clone_.refs[index] = original_.refs[index];
      }
    }
    clone_.leaves = original_.leaves;
    cloneCopy_ = originalCopy_;
    inSession_ = true;
  }

  void endClone() {
    checkOriginal();
    YGNodeFreeRecursive(clone_.refs[0]);
    clone_ = TreeState{};
    inSession_ = false;
    checkOriginal();
  }

  void layout(const Edit& edit) {
    if (edit.inClone != inSession_) {
      throw std::logic_error{
          "the planner and the engine disagree about the clone session"};
    }
    const Model* model = inSession_ ? planner_.clone() : &planner_.original();
    if (model == nullptr) {
      throw std::logic_error{"a clone layout without a clone model"};
    }
    TreeState& tree = inSession_ ? clone_ : original_;
    const auto direction = edit.rtl ? YGDirectionRTL : YGDirectionLTR;
    if (depth_) {
      layoutWithDepth(
          tree.refs[0], edit.width, edit.height, direction, entropy_);
    } else {
      YGNodeCalculateLayout(tree.refs[0], edit.width, edit.height, direction);
    }
    if (inSession_) {
      refresh(*model, tree);
      checkRounding(tree.refs[0], "clone");
      // Rounding the clone must not have written a node it shares
      checkRounding(original_.refs[0], "original");
    } else {
      checkRounding(tree.refs[0], "tree");
    }
    checkFlags(*model, tree);
    checkTree(*model, tree, edit, inSession_);
    if (inSession_) {
      checkOriginal();
    }
  }

  /** The library may copy a shared child during a layout and attach the copy
   * to an owned parent. Re-reads the live children so each handle is current.
   */
  void refresh(const Model& model, TreeState& tree) {
    for (const auto parent : model.subtree(0)) {
      const auto& children = model.node(parent).children;
      if (YGNodeGetChildCount(tree.refs[parent]) != children.size()) {
        throw std::logic_error{"a live child count differs from the model"};
      }
      for (std::size_t position = 0; position < children.size(); ++position) {
        tree.refs[children[position]] =
            YGNodeGetChild(tree.refs[parent], position);
      }
    }
  }

  /** Compares the nodes under the root: Yoga lays out only that subtree, so a
   * detached node keeps its last state and is neither compared nor clean. */
  void checkTree(
      const Model& model,
      const TreeState& tree,
      const Edit& layout,
      bool clone) {
    FreshTree fresh{model, scale_};
    if (depth_) {
      for (const auto node : model.alive()) {
        copyDepthStyle(tree.refs[node], fresh.ref(node));
      }
    }
    fresh.layout(layout, depth_, entropy_);
    // The unrounded reference measures the same content as the live tree
    FreshTree reference{model, scale_, true};
    if (depth_) {
      for (const auto node : model.alive()) {
        copyDepthStyle(tree.refs[node], reference.ref(node));
      }
    }
    reference.layout(layout, depth_, entropy_);
    const auto nodes = model.subtree(0);
    // A depth is measured for the box as laid out, so it may differ where that
    // box does
    bool sameBoxes = true;
    for (const auto node : nodes) {
      sameBoxes = sameBoxes &&
          sameLayout(readLayout(tree.refs[node]), readLayout(fresh.ref(node)));
    }
    for (const auto node : nodes) {
      if (YGNodeLayoutGetHadOverflow(tree.refs[node]) !=
          YGNodeLayoutGetHadOverflow(fresh.ref(node))) {
        overflowFailure(
            std::string{clone ? "clone " : ""} + "node " +
            std::to_string(node));
        break;
      }
    }
    if (hasSilentContainer(tree.refs[0])) {
      report_.silentSteps += 1;
      if (report_.silentDetail.empty()) {
        report_.silentDetail = "step " + std::to_string(step_) + " " + label_;
      }
    }
    for (const auto node : nodes) {
      const auto actual = readLayout(tree.refs[node]);
      const auto expected = readLayout(fresh.ref(node));
      for (std::size_t field = 0; field < LAYOUT_FIELD_COUNT; ++field) {
        report_.fingerprint = fold(
            fold(report_.fingerprint, bitsOf(actual[field])),
            bitsOf(expected[field]));
        // Built only for a finding: this loop runs for every field of every
        // node after every layout
        const auto detail = [&] {
          return "node " + std::to_string(node) + " " +
              LAYOUT_FIELD_NAMES[field] +
              " live=" + describeFloat(actual[field]) +
              " fresh=" + describeFloat(expected[field]);
        };
        if (bitsOf(actual[field]) != bitsOf(expected[field])) {
          record(
              clone ? FailureKind::CloneMismatch : FailureKind::Mismatch,
              std::string{"mismatch "} + LAYOUT_FIELD_NAMES[field] + " " +
                  label_,
              detail());
        }
        if (!std::isfinite(actual[field])) {
          record(
              clone ? FailureKind::CloneNonFinite : FailureKind::NonFinite,
              std::string{"nonfinite "} + LAYOUT_FIELD_NAMES[field] + " " +
                  label_,
              detail());
        }
      }
    }
    if (depth_) {
      for (const auto node : nodes) {
        const auto actual = readDepth(tree.refs[node]);
        const auto expected = readDepth(fresh.ref(node));
        for (const auto word :
             {actual[0], actual[1], expected[0], expected[1]}) {
          report_.fingerprint = fold(report_.fingerprint, word);
        }
        if ((sameBoxes && actual != expected) || !isFinite(actual)) {
          depthFailure(
              std::string{clone ? "clone " : ""} + "node " +
              std::to_string(node) + " live depth and z " +
              describeFloat(std::bit_cast<float>(actual[0])) + " " +
              describeFloat(std::bit_cast<float>(actual[1])) + " fresh " +
              describeFloat(std::bit_cast<float>(expected[0])) + " " +
              describeFloat(std::bit_cast<float>(expected[1])));
        }
      }
    }
    for (const auto node : nodes) {
      if (YGNodeIsDirty(tree.refs[node])) {
        record(
            clone ? FailureKind::CloneDirty : FailureKind::Dirty,
            "dirty " + label_ + " display=" +
                std::to_string(
                    static_cast<int>(YGNodeStyleGetDisplay(tree.refs[node]))),
            "node " + std::to_string(node));
      }
    }
    for (const auto node : nodes) {
      const auto check = gridCheck(
          chainOf(model, tree.refs, node),
          chainOf(model, reference.refs(), node));
      if (check.violated) {
        record(
            clone ? FailureKind::CloneGrid : FailureKind::Grid,
            "grid " + check.shape + " " + label_,
            "node " + std::to_string(node) + " " + check.detail);
      }
    }
  }

  /** The original's layout and dirty flags, against the snapshot taken when
   * the clone session began. */
  void checkOriginal() {
    std::vector<YGNodeConstRef> nodes;
    for (const auto index : sessionNodes_) {
      nodes.push_back(original_.refs[index]);
    }
    for (std::size_t index = 0; index < nodes.size(); ++index) {
      if (YGNodeLayoutGetHadOverflow(nodes[index]) !=
          snapshot_.overflows[index]) {
        overflowFailure(
            "the original's node " + std::to_string(sessionNodes_[index]));
        break;
      }
    }
    const auto layouts = layoutDifference(snapshot_, nodes);
    if (layouts.found) {
      record(
          FailureKind::CloneOriginalLayout,
          "clone-original-layout " + layouts.what + " " + label_,
          "node " + std::to_string(sessionNodes_[layouts.node]));
    }
    if (depth_) {
      for (std::size_t index = 0; index < nodes.size(); ++index) {
        if (readDepth(nodes[index]) != depthSnapshot_[index]) {
          depthFailure(
              "the original's node " + std::to_string(sessionNodes_[index]) +
              " changed depth or z during a clone session");
        }
      }
    }
    const auto dirty = dirtyDifference(snapshot_, nodes);
    if (dirty.found) {
      record(
          FailureKind::CloneOriginalDirty,
          "clone-original-dirty " + label_,
          "node " + std::to_string(sessionNodes_[dirty.node]));
    }
  }

  void record(FailureKind kind, std::string key, std::string detail) {
    const auto index = static_cast<std::size_t>(kind);
    if (seen_[index]) {
      return;
    }
    seen_[index] = true;
    report_.findings.push_back(
        Finding{
            .step = step_,
            .kind = kind,
            .label = label_,
            .key = std::move(key),
            .detail = std::move(detail)});
  }

  ExtPlanner planner_;
  bool depth_;
  bool depthBlind_;
  float scale_;
  bool depthSeen_ = false;
  std::uint64_t entropy_ = 0;
  std::vector<DepthValues> depthSnapshot_;
  Report report_;
  std::array<YGConfigRef, CONFIG_POOL> configs_{};
  TreeState original_;
  TreeState clone_;
  EmbedderCopy originalCopy_;
  EmbedderCopy cloneCopy_;
  bool inSession_ = false;
  std::vector<std::size_t> sessionNodes_;
  NodeSnapshot snapshot_;
  std::size_t step_ = 0;
  std::string label_;
  std::array<bool, FAILURE_KIND_COUNT> seen_{};
};

/** Prints the same planned edits and checks as Run, as one GoogleTest TEST.
 * Live nodes are named n<i> (original) and cref[i] (clone), so the printed
 * code reads the same handles the engine does. */
class Printer {
 public:
  Printer(const Scenario& scenario, const std::string& testName)
      : planner_{scenario}, scenario_{scenario}, testName_{testName} {}

  std::string print() {
    out_ << "#include <gtest/gtest.h>\n"
         << "#include <yoga/Yoga.h>\n\n"
         << "#include \"nacar/oracle/src/Expect.h\"\n"
         << "#include \"nacar/oracle/src/Invariants.h\"\n\n"
         << "TEST(HistoryOracleReproduction, " << testName_ << ") {\n"
         << "  YGNodeRef cref[" << MAX_NODES << "] = {};\n"
         << "  nacar::oracle::LeafParams cleaves[" << MAX_NODES << "] = {};\n";
    std::vector<Edit> edits;
    planner_.planRoot(edits);
    for (const auto& edit : edits) {
      emit(edit);
    }
    for (const auto& step : scenario_.steps) {
      edits.clear();
      planner_.planStep(step, edits);
      for (const auto& edit : edits) {
        emit(edit);
      }
    }
    if (inSession_) {
      out_ << "  YGNodeFreeRecursive(cref[0]);\n";
    }
    out_ << "  YGNodeFreeRecursive(n0);\n";
    for (std::size_t config = 0; config < CONFIG_POOL; ++config) {
      out_ << "  YGConfigFree(" << configName(config) << ");\n";
    }
    out_ << "}\n";
    return out_.str();
  }

 private:
  static std::string configName(std::size_t config) {
    return "cfg" + std::to_string(config);
  }

  static std::string origName(std::size_t node) {
    return "n" + std::to_string(node);
  }

  static std::string cloneName(std::size_t node) {
    return "cref[" + std::to_string(node) + "]";
  }

  std::string nameOf(std::size_t node) const {
    return inSession_ ? cloneName(node) : origName(node);
  }

  bool sessionNode(std::size_t node) const {
    return std::find(sessionNodes_.begin(), sessionNodes_.end(), node) !=
        sessionNodes_.end();
  }

  std::string namesOf(const std::vector<std::size_t>& nodes, bool clone) const {
    std::string text;
    for (const auto node : nodes) {
      text += (text.empty() ? "" : ", ") +
          (clone ? cloneName(node) : origName(node));
    }
    return text;
  }

  void emit(const Edit& edit) {
    switch (edit.kind) {
      case EditKind::ConfigNew:
        out_ << "  YGConfigRef " << configName(edit.config)
             << " = YGConfigNew();\n"
             << "  YGConfigSetPointScaleFactor(" << configName(edit.config)
             << ", " << formatFloat(edit.scale) << ");\n"
             << "  YGConfigSetErrata(" << configName(edit.config)
             << ", static_cast<YGErrata>(" << edit.errata << "));\n";
        printFeatures(configName(edit.config), edit.features);
        return;
      case EditKind::ConfigScale:
        out_ << "  YGConfigSetPointScaleFactor(" << configName(edit.config)
             << ", " << formatFloat(edit.scale) << ");\n";
        return;
      case EditKind::ConfigErrata:
        out_ << "  YGConfigSetErrata(" << configName(edit.config)
             << ", static_cast<YGErrata>(" << edit.errata << "));\n";
        printFeatures(configName(edit.config), edit.features);
        return;
      case EditKind::NewNode:
        printNewNode(edit);
        return;
      case EditKind::Set:
        out_ << "  "
             << printProperty(
                    edit.prop, edit.sub, edit.value, nameOf(edit.node))
             << "\n";
        return;
      case EditKind::Leaf:
        printLeaf(edit);
        return;
      case EditKind::Insert:
        out_ << "  YGNodeInsertChild(" << nameOf(edit.parent) << ", "
             << nameOf(edit.node) << ", " << edit.index << ");\n";
        return;
      case EditKind::Remove:
        out_ << "  YGNodeRemoveChild(" << nameOf(edit.parent) << ", "
             << nameOf(edit.node) << ");\n";
        return;
      case EditKind::Free:
        if (!inSession_) {
          out_ << "  YGNodeFreeRecursive(" << origName(edit.node) << ");\n";
          return;
        }
        if (sessionNode(edit.node)) {
          out_ << "  if (" << cloneName(edit.node)
               << " != " << origName(edit.node) << ") YGNodeFreeRecursive("
               << cloneName(edit.node) << ");\n";
        } else {
          out_ << "  YGNodeFreeRecursive(" << cloneName(edit.node) << ");\n";
        }
        out_ << "  " << cloneName(edit.node) << " = nullptr;\n";
        return;
      case EditKind::MarkDirty:
        out_ << "  YGNodeMarkDirty(" << nameOf(edit.node) << ");\n";
        return;
      case EditKind::Layout:
        printLayout(edit);
        return;
      case EditKind::SetConfig:
        out_ << "  YGNodeSetConfig(" << nameOf(edit.node) << ", "
             << configName(edit.config) << ");\n";
        return;
      case EditKind::SetNodeType:
        out_ << "  YGNodeSetNodeType(" << nameOf(edit.node) << ", "
             << (edit.text ? "YGNodeTypeText" : "YGNodeTypeDefault") << ");\n";
        return;
      case EditKind::EnsureOwned:
        out_ << "  if (" << cloneName(edit.node)
             << " == " << origName(edit.node) << ") {\n"
             << "    " << cloneName(edit.node) << " = YGNodeClone("
             << origName(edit.node) << ");\n";
        if (edit.measured) {
          out_ << "    YGNodeSetContext(" << cloneName(edit.node)
               << ", &cleaves[" << edit.node << "]);\n";
        }
        out_ << "    YGNodeSwapChild(" << cloneName(edit.parent) << ", "
             << cloneName(edit.node) << ", " << edit.index << ");\n  }\n";
        return;
      case EditKind::CloneStart:
        printCloneStart();
        return;
      case EditKind::CloneEnd:
        printCloneEnd();
        return;
    }
  }

  void printFeatures(const std::string& config, std::uint32_t features) {
    for (std::size_t bit = 0; bit < FEATURES.size(); ++bit) {
      out_ << "  YGConfigSetExperimentalFeatureEnabled(" << config << ", "
           << FEATURES[bit].second << ", "
           << ((features >> bit & 1U) != 0 ? "true" : "false") << ");\n";
    }
  }

  void printNewNode(const Edit& edit) {
    const auto config = configName(edit.config);
    if (!inSession_) {
      out_ << "  YGNodeRef " << origName(edit.node) << " = YGNodeNewWithConfig("
           << config << ");\n";
      if (edit.measured) {
        out_ << "  nacar::oracle::LeafParams leaf" << edit.node << "{};\n"
             << "  YGNodeSetMeasureFunc(" << origName(edit.node)
             << ", nacar::oracle::measureLeaf);\n"
             << "  YGNodeSetContext(" << origName(edit.node) << ", &leaf"
             << edit.node << ");\n";
      }
      return;
    }
    out_ << "  " << cloneName(edit.node) << " = YGNodeNewWithConfig(" << config
         << ");\n";
    if (edit.measured) {
      out_ << "  YGNodeSetMeasureFunc(" << cloneName(edit.node)
           << ", nacar::oracle::measureLeaf);\n"
           << "  YGNodeSetContext(" << cloneName(edit.node) << ", &cleaves["
           << edit.node << "]);\n";
    }
  }

  void printLeaf(const Edit& edit) {
    const auto params =
        "nacar::oracle::LeafParams{.width = " + formatFloat(edit.width) +
        ", .height = " + formatFloat(edit.height) + "}";
    if (!inSession_) {
      out_ << "  leaf" << edit.node << " = " << params << ";\n"
           << "  YGNodeSetContext(" << origName(edit.node) << ", &leaf"
           << edit.node << ");\n";
      return;
    }
    out_ << "  cleaves[" << edit.node << "] = " << params << ";\n"
         << "  YGNodeSetContext(" << cloneName(edit.node) << ", &cleaves["
         << edit.node << "]);\n";
  }

  void printCloneStart() {
    sessionNodes_ = planner_.original().alive();
    snapshotName_ = "snapshot" + std::to_string(++sessions_);
    out_ << "  const auto " << snapshotName_ << " = nacar::oracle::snapshotOf({"
         << namesOf(sessionNodes_, false) << "});\n"
         << "  cref[0] = YGNodeClone(n0);\n";
    for (const auto node : sessionNodes_) {
      if (node == 0) {
        continue;
      }
      out_ << "  cref[" << node << "] = " << origName(node) << ";\n";
      if (planner_.original().node(node).measured) {
        out_ << "  cleaves[" << node << "] = leaf" << node << ";\n";
      }
    }
    inSession_ = true;
  }

  void printCloneEnd() {
    printOriginalChecks("clone end, before the free");
    out_ << "  YGNodeFreeRecursive(cref[0]);\n  cref[0] = nullptr;\n";
    printOriginalChecks("clone end, after the free");
    inSession_ = false;
  }

  void printOriginalChecks(const std::string& where) {
    const auto names = namesOf(sessionNodes_, false);
    out_ << "  EXPECT_FALSE(nacar::oracle::layoutDifference(" << snapshotName_
         << ", {" << names << "}).found) << \"clone-original-layout " << where
         << "\";\n"
         << "  EXPECT_FALSE(nacar::oracle::dirtyDifference(" << snapshotName_
         << ", {" << names << "}).found) << \"clone-original-dirty " << where
         << "\";\n";
  }

  void printLayout(const Edit& edit) {
    const Model& model = inSession_ ? *planner_.clone() : planner_.original();
    const auto root = inSession_ ? cloneName(0) : origName(0);
    const auto direction = edit.rtl ? "YGDirectionRTL" : "YGDirectionLTR";
    out_ << "  YGNodeCalculateLayout(" << root << ", "
         << formatLayoutArgument(edit.width) << ", "
         << formatLayoutArgument(edit.height) << ", " << direction << ");\n";
    if (inSession_) {
      for (const auto parent : model.subtree(0)) {
        const auto& children = model.node(parent).children;
        for (std::size_t position = 0; position < children.size(); ++position) {
          out_ << "  " << cloneName(children[position]) << " = YGNodeGetChild("
               << cloneName(parent) << ", " << position << ");\n";
        }
      }
    }
    printFreshCheck(model, edit);
    if (inSession_) {
      printOriginalChecks("layout");
    }
  }

  void printFresh(
      const Model& model,
      const std::string& tree,
      bool unrounded,
      const Edit& layout) {
    for (std::size_t config = 0; config < model.configs().size(); ++config) {
      const auto& value = model.configs()[config];
      const auto name = tree + "cfg" + std::to_string(config);
      out_ << "  YGConfigRef " << name << " = YGConfigNew();\n"
           << "  YGConfigSetPointScaleFactor(" << name << ", "
           << formatFloat(unrounded ? 0.0F : value.scale) << ");\n"
           << "  YGConfigSetErrata(" << name << ", static_cast<YGErrata>("
           << value.errata << "));\n";
      printFeatures(name, value.features);
    }
    const auto alive = model.alive();
    for (const auto node : alive) {
      const auto& state = model.node(node);
      const auto fresh = tree + std::to_string(node);
      const auto leaf = tree + "leaf" + std::to_string(node);
      out_ << "  YGNodeRef " << fresh << " = YGNodeNewWithConfig(" << tree
           << "cfg" << state.config << ");\n";
      if (state.measured) {
        out_ << "  nacar::oracle::LeafParams " << leaf
             << "{.width = " << formatFloat(state.leaf.width)
             << ", .height = " << formatFloat(state.leaf.height) << "};\n"
             << "  YGNodeSetMeasureFunc(" << fresh
             << ", nacar::oracle::measureLeaf);\n"
             << "  YGNodeSetContext(" << fresh << ", &" << leaf << ");\n";
      }
      out_ << "  YGNodeSetNodeType(" << fresh << ", "
           << (state.text ? "YGNodeTypeText" : "YGNodeTypeDefault") << ");\n";
      forEachSetting(
          model,
          node,
          [this, &fresh](Prop prop, std::size_t sub, const Value& value) {
            if (!isCountProp(prop) && !isTrackProp(prop) &&
                value == defaultValue(prop)) {
              return;
            }
            out_ << "  " << printProperty(prop, sub, value, fresh) << "\n";
          });
    }
    for (const auto parent : alive) {
      const auto& children = model.node(parent).children;
      for (std::size_t position = 0; position < children.size(); ++position) {
        out_ << "  YGNodeInsertChild(" << tree << parent << ", " << tree
             << children[position] << ", " << position << ");\n";
      }
    }
    out_ << "  YGNodeCalculateLayout(" << tree << "0, "
         << formatLayoutArgument(layout.width) << ", "
         << formatLayoutArgument(layout.height) << ", "
         << (layout.rtl ? "YGDirectionRTL" : "YGDirectionLTR") << ");\n\n";
  }

  void printFree(const Model& model, const std::string& tree) {
    out_ << "  YGNodeFreeRecursive(" << tree << "0);\n";
    for (std::size_t config = 0; config < model.configs().size(); ++config) {
      out_ << "  YGConfigFree(" << tree << "cfg" << config << ");\n";
    }
  }

  static std::string treeNames(
      const std::vector<std::size_t>& nodes,
      const std::string& tree) {
    std::string text;
    for (const auto node : nodes) {
      text += (text.empty() ? "" : ", ") + tree + std::to_string(node);
    }
    return text;
  }

  void printFreshCheck(const Model& model, const Edit& layout) {
    out_ << "  {\n"
         << "  // Fresh trees built from this step's state, with no edit "
            "history: f<N> with the model's configs, and u<N> with every "
            "config at point scale 0, the unrounded reference of the grid "
            "rule.\n";
    printFresh(model, "f", false, layout);
    printFresh(model, "u", true, layout);
    const auto laidOut = model.subtree(0);
    for (const auto node : laidOut) {
      const auto live = inSession_ ? cloneName(node) : origName(node);
      out_ << "  nacar::oracle::expectSameLayout(" << live << ", f" << node
           << ", \"node " << node << "\");\n"
           << "  nacar::oracle::expectFiniteLayout(" << live << ", \"live node "
           << node << "\");\n"
           << "  EXPECT_FALSE(YGNodeIsDirty(" << live << ")) << \"dirty node "
           << node << "\";\n";
    }
    for (const auto node : laidOut) {
      std::vector<std::size_t> chain;
      for (auto current = node; current != NO_NODE;
           current = model.node(current).parent) {
        chain.push_back(current);
      }
      out_ << "  EXPECT_FALSE(nacar::oracle::gridCheck({"
           << namesOf(chain, inSession_) << "}, {" << treeNames(chain, "u")
           << "}).violated) << \"grid node " << node << "\";\n";
    }
    printFree(model, "f");
    printFree(model, "u");
    out_ << "  }\n";
  }

  ExtPlanner planner_;
  const Scenario& scenario_;
  std::string testName_;
  std::ostringstream out_;
  bool inSession_ = false;
  std::size_t sessions_ = 0;
  std::string snapshotName_;
  std::vector<std::size_t> sessionNodes_;
};

} // namespace

Report runExtendedScenario(
    const Scenario& scenario,
    const RunOptions& options) {
  Run run{scenario, options};
  return run.execute(scenario);
}

std::string reproduceExtended(
    const Scenario& scenario,
    const std::string& testName) {
  Printer printer{scenario, testName};
  return printer.print();
}

} // namespace nacar::oracle

#else

namespace nacar::oracle {

Report runExtendedScenario(
    const Scenario& /*scenario*/,
    const RunOptions& /*options*/) {
  Report report;
  report.asserted = true;
  report.assertMessage =
      "the extended pass needs YGNodeClone, YGNodeSetNodeType and "
      "YGConfigSetErrata";
  return report;
}

std::string reproduceExtended(
    const Scenario& /*scenario*/,
    const std::string& /*testName*/) {
  return "// the extended pass needs this fork's API\n";
}

} // namespace nacar::oracle

#endif
