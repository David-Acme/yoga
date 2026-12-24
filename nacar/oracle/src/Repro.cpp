/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Repro.h"

#include <cmath>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "nacar/oracle/src/Extended.h"
#include "nacar/oracle/src/Model.h"
#include "nacar/oracle/src/Properties.h"
#include "nacar/oracle/src/Scenario.h"

namespace nacar::oracle {
namespace {

std::string nodeName(std::size_t index) {
  return "n" + std::to_string(index);
}

std::string freshName(std::size_t index) {
  return "f" + std::to_string(index);
}

std::string layoutArgument(float value) {
  return std::isnan(value) ? std::string{"YGUndefined"} : formatFloat(value);
}

std::string freshCheck(const Model& model, const Edit& layout) {
  std::ostringstream out;
  out << "  {\n"
      << "  // Fresh tree built from this step's state, with no edit history.\n"
      << "  YGConfigRef freshConfig = YGConfigNew();\n"
      << "  YGConfigSetPointScaleFactor(freshConfig, "
      << formatFloat(model.scale()) << ");\n"
      << printLanesFeature(model.lanes(), "freshConfig");
  for (const auto node : model.alive()) {
    out << "  YGNodeRef " << freshName(node)
        << " = YGNodeNewWithConfig(freshConfig);\n";
    if (model.node(node).measured) {
      out << "  YGNodeSetMeasureFunc(" << freshName(node)
          << ", nacar::oracle::measureLeaf);\n"
          << "  YGNodeSetContext(" << freshName(node) << ", &leaf" << node
          << ");\n";
    }
    forEachSetting(
        model,
        node,
        [&out, node](Prop prop, std::size_t sub, const Value& value) {
          if (!isCountProp(prop) && !isTrackProp(prop) &&
              value == defaultValue(prop)) {
            return;
          }
          out << "  " << printProperty(prop, sub, value, freshName(node))
              << "\n";
        });
  }
  for (const auto parent : model.alive()) {
    const auto& children = model.node(parent).children;
    for (std::size_t position = 0; position < children.size(); ++position) {
      out << "  YGNodeInsertChild(" << freshName(parent) << ", "
          << freshName(children[position]) << ", " << position << ");\n";
    }
  }
  out << "  YGNodeCalculateLayout(f0, " << layoutArgument(layout.width) << ", "
      << layoutArgument(layout.height) << ", "
      << (layout.rtl ? "YGDirectionRTL" : "YGDirectionLTR") << ");\n\n";
  for (const auto node : model.alive()) {
    out << "  nacar::oracle::expectSameLayout(" << nodeName(node) << ", "
        << freshName(node) << ", \"node " << node << "\");\n"
        << "  nacar::oracle::expectFiniteLayout(" << nodeName(node)
        << ", \"live node " << node << "\");\n"
        << "  nacar::oracle::expectFiniteLayout(" << freshName(node)
        << ", \"fresh node " << node << "\");\n";
  }
  out << "  }\n";
  return out.str();
}

} // namespace

std::string reproduce(const Scenario& scenario, const std::string& testName) {
  if (scenario.extended) {
    return reproduceExtended(scenario, testName);
  }
  Model model{scenario};
  std::vector<Edit> edits;
  planRoot(model, scenario.rootEntropy, edits);
  std::vector<std::string> checks;
  for (const auto& step : scenario.steps) {
    const auto first = edits.size();
    planStep(model, step, edits);
    checks.resize(edits.size());
    for (auto index = first; index < edits.size(); ++index) {
      if (edits[index].kind == EditKind::Layout) {
        checks[index] = freshCheck(model, edits[index]);
      }
    }
  }
  checks.resize(edits.size());

  std::ostringstream out;
  out << "#include <gtest/gtest.h>\n"
      << "#include <yoga/Yoga.h>\n\n"
      << "#include \"nacar/oracle/src/Expect.h\"\n\n"
      << "TEST(HistoryOracleReproduction, " << testName << ") {\n"
      << "  YGConfigRef config = YGConfigNew();\n"
      << "  YGConfigSetPointScaleFactor(config, "
      << formatFloat(SCALES[scenario.scale]) << ");\n"
      << printLanesFeature(scenario.lanes, "config");

  for (std::size_t index = 0; index < edits.size(); ++index) {
    const auto& edit = edits[index];
    switch (edit.kind) {
      case EditKind::NewNode:
        out << "  YGNodeRef " << nodeName(edit.node)
            << " = YGNodeNewWithConfig(config);\n";
        if (edit.measured) {
          out << "  nacar::oracle::LeafParams leaf" << edit.node << "{};\n"
              << "  YGNodeSetMeasureFunc(" << nodeName(edit.node)
              << ", nacar::oracle::measureLeaf);\n"
              << "  YGNodeSetContext(" << nodeName(edit.node) << ", &leaf"
              << edit.node << ");\n";
        }
        break;
      case EditKind::Set:
        out << "  "
            << printProperty(
                   edit.prop, edit.sub, edit.value, nodeName(edit.node))
            << "\n";
        break;
      case EditKind::Leaf:
        out << "  leaf" << edit.node << " = nacar::oracle::LeafParams{.width = "
            << formatFloat(edit.width)
            << ", .height = " << formatFloat(edit.height) << "};\n";
        break;
      case EditKind::Insert:
        out << "  YGNodeInsertChild(" << nodeName(edit.parent) << ", "
            << nodeName(edit.node) << ", " << edit.index << ");\n";
        break;
      case EditKind::Remove:
        out << "  YGNodeRemoveChild(" << nodeName(edit.parent) << ", "
            << nodeName(edit.node) << ");\n";
        break;
      case EditKind::Free:
        out << "  YGNodeFreeRecursive(" << nodeName(edit.node) << ");\n";
        break;
      case EditKind::MarkDirty:
        out << "  YGNodeMarkDirty(" << nodeName(edit.node) << ");\n";
        break;
      case EditKind::Layout:
        out << "  YGNodeCalculateLayout(n0, " << layoutArgument(edit.width)
            << ", " << layoutArgument(edit.height) << ", "
            << (edit.rtl ? "YGDirectionRTL" : "YGDirectionLTR") << ");\n";
        out << checks[index];
        break;
      default:
        throw std::logic_error{
            "an extended-pass edit reached the flex or grid repro"};
    }
  }

  out << "}\n";
  return out.str();
}

} // namespace nacar::oracle
