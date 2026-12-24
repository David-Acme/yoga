/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Engine.h"
#include "nacar/oracle/src/EmbedderCopy.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "nacar/oracle/src/Depth.h"
#include "nacar/oracle/src/Extended.h"
#include "nacar/oracle/src/Layout.h"
#include "nacar/oracle/src/Model.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {
namespace {

constexpr std::uint64_t FNV_OFFSET = 1469598103934665603ULL;
constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;

std::uint64_t fold(std::uint64_t hash, std::uint32_t word) {
  return (hash ^ word) * FNV_PRIME;
}

std::string describe(float value) {
  std::array<char, 64> buffer{};
  std::snprintf(
      buffer.data(),
      buffer.size(),
      "%.9g (0x%08x)",
      static_cast<double>(value),
      bitsOf(value));
  return buffer.data();
}

std::string describeValue(const Value& value) {
  return std::to_string(static_cast<int>(value.kind)) + ":" +
      describe(value.number);
}

constexpr std::array<double, 3> PIXEL_SCALES = {1.0, 2.0, 3.0};

struct Box {
  bool rendered = true;
  std::array<double, 4> edges{};
};

Box boxOf(YGNodeRef node) {
  Box box;
  double x = 0.0;
  double y = 0.0;
  for (auto current = node; current != nullptr;
       current = YGNodeGetParent(current)) {
    x += static_cast<double>(YGNodeLayoutGetLeft(current));
    y += static_cast<double>(YGNodeLayoutGetTop(current));
    box.rendered =
        box.rendered && YGNodeStyleGetDisplay(current) != YGDisplayNone;
  }
  const auto width = static_cast<double>(YGNodeLayoutGetWidth(node));
  const auto height = static_cast<double>(YGNodeLayoutGetHeight(node));
  box.edges = {x, x + width, y, y + height};
  return box;
}

bool pixelDiffers(double live, double fresh, double scale) {
  const bool liveFinite = std::isfinite(live);
  const bool freshFinite = std::isfinite(fresh);
  if (!liveFinite || !freshFinite) {
    return liveFinite != freshFinite;
  }
  return std::round(live * scale) != std::round(fresh * scale);
}

bool boxesDiffer(const Box& live, const Box& fresh) {
  if (!live.rendered && !fresh.rendered) {
    return false;
  }
  for (const auto scale : PIXEL_SCALES) {
    for (std::size_t edge = 0; edge < live.edges.size(); ++edge) {
      if (pixelDiffers(live.edges[edge], fresh.edges[edge], scale)) {
        return true;
      }
    }
  }
  return false;
}

class LiveTree {
 public:
  LiveTree(Model& model, float scale) : model_{model}, config_{YGConfigNew()} {
    YGConfigSetPointScaleFactor(config_, scale);
    enableLanes(config_, model.lanes());
  }

  LiveTree(const LiveTree&) = delete;
  LiveTree& operator=(const LiveTree&) = delete;
  LiveTree(LiveTree&&) = delete;
  LiveTree& operator=(LiveTree&&) = delete;

  ~LiveTree() {
    if (refs_[0] != nullptr) {
      YGNodeFreeRecursive(refs_[0]);
    }
    YGConfigFree(config_);
  }

  void apply(const Edit& edit) {
    switch (edit.kind) {
      case EditKind::NewNode: {
        auto* node = YGNodeNewWithConfig(config_);
        refs_[edit.node] = node;
        if (model_.node(edit.node).measured) {
          YGNodeSetMeasureFunc(node, measureLeaf);
          YGNodeSetContext(node, &model_.node(edit.node).leaf);
        }
        return;
      }
      case EditKind::Set:
        applyProperty(refs_[edit.node], edit.prop, edit.sub, edit.value);
        return;
      case EditKind::Leaf:
        return;
      case EditKind::Insert:
        YGNodeInsertChild(refs_[edit.parent], refs_[edit.node], edit.index);
        return;
      case EditKind::Remove:
        YGNodeRemoveChild(refs_[edit.parent], refs_[edit.node]);
        return;
      case EditKind::Free:
        YGNodeFreeRecursive(refs_[edit.node]);
        return;
      case EditKind::MarkDirty:
        YGNodeMarkDirty(refs_[edit.node]);
        return;
      case EditKind::Layout:
        return;
      default:
        throw std::logic_error{
            "an extended-pass edit reached the flex or grid pass"};
    }
  }

  YGNodeRef ref(std::size_t index) const {
    return refs_[index];
  }

 private:
  Model& model_;
  YGConfigRef config_;
  std::array<YGNodeRef, MAX_NODES> refs_{};
};

/** The same final state built from scratch, with no edit history. */
class FreshTree {
 public:
  FreshTree(Model& model, float scale) : config_{YGConfigNew()} {
    YGConfigSetPointScaleFactor(config_, scale);
    enableLanes(config_, model.lanes());
    for (const auto index : model.alive()) {
      auto& state = model.node(index);
      refs_[index] = YGNodeNewWithConfig(config_);
      if (state.measured) {
        YGNodeSetMeasureFunc(refs_[index], measureLeaf);
        YGNodeSetContext(refs_[index], &state.leaf);
      }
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
    YGConfigFree(config_);
  }

  YGNodeRef root() const {
    return refs_[0];
  }
  YGNodeRef ref(std::size_t index) const {
    return refs_[index];
  }

 private:
  YGConfigRef config_;
  std::array<YGNodeRef, MAX_NODES> refs_{};
};

void checkModel(
    const Model& model,
    const LiveTree& live,
    std::size_t step,
    Report& report) {
  if (!report.modelMismatch.empty()) {
    return;
  }
  for (const auto node : model.alive()) {
    for (std::size_t index = 0; index < PROP_COUNT; ++index) {
      const auto prop = static_cast<Prop>(index);
      if (!isEnabled(prop, model.grid()) || !hasReadback(prop)) {
        continue;
      }
      for (std::size_t sub = 0; sub < subCount(prop); ++sub) {
        auto expected = model.node(node).style[slotOf(prop, sub)];
        if (expected.kind == Kind::Span) {
          expected = Value::ofAuto();
        } else if (expected.kind == Kind::Undefined) {
          // A cleared value reads back as the default
          expected = defaultValue(prop);
        }
        const auto actual = readProperty(live.ref(node), prop, sub);
        if (actual != expected) {
          report.modelMismatch = "step " + std::to_string(step) + " node " +
              std::to_string(node) + " " + propName(prop) + " sub " +
              std::to_string(sub) + " model " + describeValue(expected) +
              " yoga " + describeValue(actual);
          return;
        }
      }
    }
  }
}

float scaleOf(const Model& model, const RunOptions& options) {
  return options.scale > 0 ? options.scale : model.scale();
}

bool hasDirtyNode(YGNodeRef node) {
  if (YGNodeIsDirty(node)) {
    return true;
  }
  for (std::size_t index = 0; index < YGNodeGetChildCount(node); ++index) {
    if (hasDirtyNode(YGNodeGetChild(node, index))) {
      return true;
    }
  }
  return false;
}

void verify(
    Model& model,
    const LiveTree& live,
    EmbedderCopy& embedder,
    const Edit& layout,
    std::size_t step,
    const std::string& label,
    Report& report,
    const RunOptions& options,
    std::uint64_t entropy) {
  const auto direction = layout.rtl ? YGDirectionRTL : YGDirectionLTR;
  const auto calculate = [&](YGNodeRef root) {
    if (options.depth) {
      layoutWithDepth(root, layout.width, layout.height, direction, entropy);
    } else {
      YGNodeCalculateLayout(root, layout.width, layout.height, direction);
    }
  };
  calculate(live.ref(0));
  if (hasDirtyNode(live.ref(0))) {
    report.dirtySteps += 1;
  }
  const bool flagged = embedder.follows(
      model, [&](std::size_t index) { return live.ref(index); });
  if (!flagged || !roundedAsByFullPass(live.ref(0))) {
    report.roundingSteps += 1;
    if (report.roundingDetail.empty()) {
      report.roundingDetail = "step " + std::to_string(step) + " " + label +
          (flagged ? "" : " flags");
    }
  }
  FreshTree fresh{model, scaleOf(model, options)};
  if (options.depth) {
    for (const auto node : model.alive()) {
      copyDepthStyle(live.ref(node), fresh.ref(node));
    }
  }
  calculate(fresh.root());

  if (options.depth) {
    bool differs = false;
    // A depth is measured for the box as laid out, so it may differ where that
    // box does
    bool sameBoxes = true;
    for (const auto node : model.alive()) {
      sameBoxes = sameBoxes &&
          sameLayout(readLayout(live.ref(node)), readLayout(fresh.ref(node)));
    }
    for (const auto node : model.alive()) {
      const auto actual = readDepth(live.ref(node));
      const auto expected = readDepth(fresh.ref(node));
      for (const auto word : {actual[0], actual[1], expected[0], expected[1]}) {
        report.fingerprint = fold(report.fingerprint, word);
      }
      if (!differs &&
          ((sameBoxes && actual != expected) || !isFinite(actual))) {
        differs = true;
        report.depthSteps += 1;
        if (report.depthDetail.empty()) {
          report.depthDetail = "step " + std::to_string(step) + " " + label +
              " node " + std::to_string(node) + " live depth and z " +
              describe(std::bit_cast<float>(actual[0])) + " " +
              describe(std::bit_cast<float>(actual[1])) + " fresh " +
              describe(std::bit_cast<float>(expected[0])) + " " +
              describe(std::bit_cast<float>(expected[1]));
        }
      }
    }
  }

  StepFailure failure;
  failure.step = step;
  failure.label = label;
  bool visible = false;
  bool overflowDiffers = false;
  for (const auto node : model.alive()) {
    if (!overflowDiffers &&
        YGNodeLayoutGetHadOverflow(live.ref(node)) !=
            YGNodeLayoutGetHadOverflow(fresh.ref(node))) {
      overflowDiffers = true;
      report.overflowSteps += 1;
      if (report.overflowDetail.empty()) {
        report.overflowDetail = "step " + std::to_string(step) + " " + label +
            " node " + std::to_string(node);
      }
    }
    const auto actual = readLayout(live.ref(node));
    const auto expected = readLayout(fresh.ref(node));
    for (std::size_t field = 0; field < LAYOUT_FIELD_COUNT; ++field) {
      report.fingerprint = fold(report.fingerprint, bitsOf(actual[field]));
      report.fingerprint = fold(report.fingerprint, bitsOf(expected[field]));
      // Built only for a text that is kept: this loop runs for every field of
      // every node after every layout
      const auto where = [&] {
        return "node " + std::to_string(node) + " " + LAYOUT_FIELD_NAMES[field];
      };
      if (bitsOf(actual[field]) != bitsOf(expected[field]) &&
          std::isfinite(actual[field]) && std::isfinite(expected[field])) {
        failure.maxDelta = std::max(
            failure.maxDelta,
            std::fabs(
                static_cast<double>(actual[field]) -
                static_cast<double>(expected[field])));
      }
      if (options.trace) {
        report.trace.push_back(
            "step " + std::to_string(step) + " " + label + " " + where() +
            " live=" + describe(actual[field]) +
            " fresh=" + describe(expected[field]));
      }
      const bool liveFinite = std::isfinite(actual[field]);
      const bool freshFinite = std::isfinite(expected[field]);
      if (!(liveFinite && freshFinite) && !failure.nonFinite) {
        const char* origin =
            liveFinite ? "fresh-only" : (freshFinite ? "live-only" : "both");
        failure.nonFinite = true;
        failure.nonFiniteKey = std::string{"nonfinite "} + origin + " " +
            LAYOUT_FIELD_NAMES[field] + " " + label;
        failure.nonFiniteDetail = where() + " live=" + describe(actual[field]) +
            " fresh=" + describe(expected[field]);
      }
      if (bitsOf(actual[field]) != bitsOf(expected[field]) &&
          !failure.mismatch) {
        failure.mismatch = true;
        failure.mismatchKey =
            std::string{"mismatch "} + LAYOUT_FIELD_NAMES[field] + " " + label;
        failure.mismatchDetail = where() + " live=" + describe(actual[field]) +
            " fresh=" + describe(expected[field]);
      }
    }
    if (options.magnitudes && !visible) {
      visible = boxesDiffer(boxOf(live.ref(node)), boxOf(fresh.ref(node)));
    }
  }
  if (hasSilentContainer(live.ref(0))) {
    report.silentSteps += 1;
    if (report.silentDetail.empty()) {
      report.silentDetail = "step " + std::to_string(step) + " " + label;
    }
  }
  if (failure.mismatch || failure.nonFinite) {
    failure.visible = visible;
    report.failures.push_back(std::move(failure));
  }
}

} // namespace

const char* failureKindName(FailureKind kind) {
  switch (kind) {
    case FailureKind::Mismatch:
      return "mismatch";
    case FailureKind::NonFinite:
      return "nonfinite";
    case FailureKind::Dirty:
      return "dirty";
    case FailureKind::Grid:
      return "grid";
    case FailureKind::CloneMismatch:
      return "clone-mismatch";
    case FailureKind::CloneNonFinite:
      return "clone-nonfinite";
    case FailureKind::CloneDirty:
      return "clone-dirty";
    case FailureKind::CloneGrid:
      return "clone-grid";
    case FailureKind::CloneOriginalLayout:
      return "clone-original-layout";
    case FailureKind::CloneOriginalDirty:
      return "clone-original-dirty";
  }
  return "unknown";
}

std::size_t Report::findingSteps(FailureKind kind) const {
  std::size_t count = 0;
  for (const auto& finding : findings) {
    count += finding.kind == kind ? 1U : 0U;
  }
  return count;
}

const Finding* Report::firstFinding(FailureKind kind) const {
  for (const auto& finding : findings) {
    if (finding.kind == kind) {
      return &finding;
    }
  }
  return nullptr;
}

std::size_t Report::mismatchSteps() const {
  std::size_t count = 0;
  for (const auto& failure : failures) {
    count += failure.mismatch ? 1U : 0U;
  }
  return count;
}

std::size_t Report::nonFiniteSteps() const {
  std::size_t count = 0;
  for (const auto& failure : failures) {
    count += failure.nonFinite ? 1U : 0U;
  }
  return count;
}

const StepFailure* Report::firstMismatch() const {
  for (const auto& failure : failures) {
    if (failure.mismatch) {
      return &failure;
    }
  }
  return nullptr;
}

const StepFailure* Report::firstNonFinite() const {
  for (const auto& failure : failures) {
    if (failure.nonFinite) {
      return &failure;
    }
  }
  return nullptr;
}

Report runScenario(const Scenario& scenario, RunOptions options) {
  if (scenario.extended) {
    return runExtendedScenario(scenario, options);
  }
  Report report;
  report.fingerprint = FNV_OFFSET;
  Model model{scenario};
  LiveTree live{model, scaleOf(model, options)};
  EmbedderCopy embedder;
  std::vector<Edit> edits;
  std::size_t step = 0;
  try {
    planRoot(model, scenario.rootEntropy, edits);
    for (const auto& edit : edits) {
      live.apply(edit);
    }
    for (step = 0; step < scenario.steps.size(); ++step) {
      edits.clear();
      const auto entropy = scenario.steps[step].entropy;
      if (options.depth) {
        std::vector<YGNodeRef> nodes;
        for (const auto node : model.alive()) {
          nodes.push_back(live.ref(node));
        }
        editDepth(entropy, nodes);
        editDepthLeaves(entropy, nodes, options.depthBlind);
      }
      const auto label = planStep(model, scenario.steps[step], edits);
      const bool laidOut =
          options.layoutEveryStep || step + 1 == scenario.steps.size();
      for (const auto& edit : edits) {
        if (edit.kind == EditKind::Layout) {
          if (laidOut) {
            verify(
                model,
                live,
                embedder,
                edit,
                step,
                label,
                report,
                options,
                entropy);
          }
        } else {
          live.apply(edit);
        }
      }
      report.stepsRun += 1;
      if (options.checkModel) {
        checkModel(model, live, step, report);
      }
    }
  } catch (const std::exception& error) {
    report.asserted = true;
    report.assertStep = step;
    report.assertMessage = error.what();
  }
  report.settingCount = model.settingCount();
  return report;
}

} // namespace nacar::oracle
