/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "nacar/oracle/src/Properties.h"

#include <yoga/Yoga.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace nacar::oracle {
namespace {

struct PropSpec {
  const char* name;
  std::size_t subs;
};

constexpr std::array<PropSpec, PROP_COUNT> SPECS = {{
    {"Direction", 1},
    {"FlexDirection", 1},
    {"FlexWrap", 1},
    {"Overflow", 1},
    {"Display", 1},
    {"PositionType", 1},
    {"BoxSizing", 1},
    {"Order", 1},
    {"JustifyContent", 1},
    {"AlignItems", 1},
    {"AlignSelf", 1},
    {"AlignContent", 1},
    {"FlexGrow", 1},
    {"FlexShrink", 1},
    {"FlexBasis", 1},
    {"AspectRatio", 1},
    {"Width", 1},
    {"Height", 1},
    {"MinWidth", 1},
    {"MinHeight", 1},
    {"MaxWidth", 1},
    {"MaxHeight", 1},
    {"Position", EDGE_COUNT},
    {"Margin", EDGE_COUNT},
    {"Padding", EDGE_COUNT},
    {"Border", EDGE_COUNT},
    {"Gap", GUTTER_COUNT},
    {"JustifyItems", 1},
    {"JustifySelf", 1},
    {"GridAutoFlow", 1},
    {"GridColumnStart", 1},
    {"GridColumnEnd", 1},
    {"GridRowStart", 1},
    {"GridRowEnd", 1},
    {"GridTemplateColumnsCount", 1},
    {"GridTemplateRowsCount", 1},
    {"GridAutoColumnsCount", 1},
    {"GridAutoRowsCount", 1},
    {"GridTemplateColumn", TRACK_COUNT},
    {"GridTemplateRow", TRACK_COUNT},
    {"GridAutoColumn", TRACK_COUNT},
    {"GridAutoRow", TRACK_COUNT},
}};

constexpr std::array<std::size_t, PROP_COUNT + 1> SLOT_OFFSETS = [] {
  std::array<std::size_t, PROP_COUNT + 1> offsets{};
  for (std::size_t index = 0; index < PROP_COUNT; ++index) {
    offsets[index + 1] = offsets[index] + SPECS[index].subs;
  }
  return offsets;
}();

constexpr std::size_t GRID_FIRST = static_cast<std::size_t>(Prop::JustifyItems);

constexpr std::array<YGEdge, EDGE_COUNT> EDGES = {
    YGEdgeLeft,
    YGEdgeTop,
    YGEdgeRight,
    YGEdgeBottom,
    YGEdgeStart,
    YGEdgeEnd,
    YGEdgeHorizontal,
    YGEdgeVertical,
    YGEdgeAll};
constexpr std::array<const char*, EDGE_COUNT> EDGE_NAMES = {
    "YGEdgeLeft",
    "YGEdgeTop",
    "YGEdgeRight",
    "YGEdgeBottom",
    "YGEdgeStart",
    "YGEdgeEnd",
    "YGEdgeHorizontal",
    "YGEdgeVertical",
    "YGEdgeAll"};
constexpr std::array<YGGutter, GUTTER_COUNT> GUTTERS = {
    YGGutterColumn,
    YGGutterRow,
    YGGutterAll};
constexpr std::array<const char*, GUTTER_COUNT> GUTTER_NAMES = {
    "YGGutterColumn",
    "YGGutterRow",
    "YGGutterAll"};

struct EnumChoice {
  int value;
  const char* name;
};

#define NACAR_CHOICE(value)         \
  EnumChoice {                      \
    static_cast<int>(value), #value \
  }

constexpr std::array<EnumChoice, 3> DIRECTIONS = {
    NACAR_CHOICE(YGDirectionInherit),
    NACAR_CHOICE(YGDirectionLTR),
    NACAR_CHOICE(YGDirectionRTL)};
constexpr std::array<EnumChoice, 4> FLEX_DIRECTIONS = {
    NACAR_CHOICE(YGFlexDirectionColumn),
    NACAR_CHOICE(YGFlexDirectionColumnReverse),
    NACAR_CHOICE(YGFlexDirectionRow),
    NACAR_CHOICE(YGFlexDirectionRowReverse)};
constexpr std::array<EnumChoice, 3> WRAPS = {
    NACAR_CHOICE(YGWrapNoWrap),
    NACAR_CHOICE(YGWrapWrap),
    NACAR_CHOICE(YGWrapWrapReverse)};
constexpr std::array<EnumChoice, 3> OVERFLOWS = {
    NACAR_CHOICE(YGOverflowVisible),
    NACAR_CHOICE(YGOverflowHidden),
    NACAR_CHOICE(YGOverflowScroll)};
#if NACAR_ORACLE_HAS_GRID_LANES
constexpr std::array<EnumChoice, 5> DISPLAYS = {
    NACAR_CHOICE(YGDisplayFlex),
    NACAR_CHOICE(YGDisplayNone),
    NACAR_CHOICE(YGDisplayContents),
    NACAR_CHOICE(YGDisplayGrid),
    NACAR_CHOICE(YGDisplayGridLanes)};
constexpr int LANES_DISPLAY = YGDisplayGridLanes;
#elif NACAR_ORACLE_HAS_GRID
constexpr std::array<EnumChoice, 4> DISPLAYS = {
    NACAR_CHOICE(YGDisplayFlex),
    NACAR_CHOICE(YGDisplayNone),
    NACAR_CHOICE(YGDisplayContents),
    NACAR_CHOICE(YGDisplayGrid)};
#else
constexpr std::array<EnumChoice, 3> DISPLAYS = {
    NACAR_CHOICE(YGDisplayFlex),
    NACAR_CHOICE(YGDisplayNone),
    NACAR_CHOICE(YGDisplayContents)};
#endif
constexpr std::array<EnumChoice, 2> POSITION_TYPES = {
    NACAR_CHOICE(YGPositionTypeRelative),
    NACAR_CHOICE(YGPositionTypeAbsolute)};
constexpr std::array<EnumChoice, 2> BOX_SIZINGS = {
    NACAR_CHOICE(YGBoxSizingBorderBox),
    NACAR_CHOICE(YGBoxSizingContentBox)};
constexpr std::array<EnumChoice, 6> JUSTIFY_CONTENTS = {
    NACAR_CHOICE(YGJustifyFlexStart),
    NACAR_CHOICE(YGJustifyCenter),
    NACAR_CHOICE(YGJustifyFlexEnd),
    NACAR_CHOICE(YGJustifySpaceBetween),
    NACAR_CHOICE(YGJustifySpaceAround),
    NACAR_CHOICE(YGJustifySpaceEvenly)};
constexpr std::array<EnumChoice, 5> ALIGN_ITEMS = {
    NACAR_CHOICE(YGAlignFlexStart),
    NACAR_CHOICE(YGAlignCenter),
    NACAR_CHOICE(YGAlignFlexEnd),
    NACAR_CHOICE(YGAlignStretch),
    NACAR_CHOICE(YGAlignBaseline)};
constexpr std::array<EnumChoice, 6> ALIGN_SELF = {
    NACAR_CHOICE(YGAlignAuto),
    NACAR_CHOICE(YGAlignFlexStart),
    NACAR_CHOICE(YGAlignCenter),
    NACAR_CHOICE(YGAlignFlexEnd),
    NACAR_CHOICE(YGAlignStretch),
    NACAR_CHOICE(YGAlignBaseline)};
constexpr std::array<EnumChoice, 7> ALIGN_CONTENT = {
    NACAR_CHOICE(YGAlignFlexStart),
    NACAR_CHOICE(YGAlignCenter),
    NACAR_CHOICE(YGAlignFlexEnd),
    NACAR_CHOICE(YGAlignStretch),
    NACAR_CHOICE(YGAlignSpaceBetween),
    NACAR_CHOICE(YGAlignSpaceAround),
    NACAR_CHOICE(YGAlignSpaceEvenly)};

#if NACAR_ORACLE_HAS_GRID
constexpr std::array<EnumChoice, 4> JUSTIFY_ITEMS = {
    NACAR_CHOICE(YGJustifyFlexStart),
    NACAR_CHOICE(YGJustifyCenter),
    NACAR_CHOICE(YGJustifyFlexEnd),
    NACAR_CHOICE(YGJustifyStretch)};
constexpr std::array<EnumChoice, 5> JUSTIFY_SELF = {
    NACAR_CHOICE(YGJustifyAuto),
    NACAR_CHOICE(YGJustifyFlexStart),
    NACAR_CHOICE(YGJustifyCenter),
    NACAR_CHOICE(YGJustifyFlexEnd),
    NACAR_CHOICE(YGJustifyStretch)};
constexpr std::array<EnumChoice, 4> GRID_AUTO_FLOWS = {
    NACAR_CHOICE(YGGridAutoFlowRow),
    NACAR_CHOICE(YGGridAutoFlowRowDense),
    NACAR_CHOICE(YGGridAutoFlowColumn),
    NACAR_CHOICE(YGGridAutoFlowColumnDense)};
constexpr int GRID_DISPLAY = YGDisplayGrid;
#else
constexpr int GRID_DISPLAY = YGDisplayFlex;
#endif
#if !NACAR_ORACLE_HAS_GRID_LANES
constexpr int LANES_DISPLAY = GRID_DISPLAY;
#endif

#undef NACAR_CHOICE

std::span<const EnumChoice> choicesOf(Prop prop) {
  switch (prop) {
    case Prop::Direction:
      return DIRECTIONS;
    case Prop::FlexDirection:
      return FLEX_DIRECTIONS;
    case Prop::FlexWrap:
      return WRAPS;
    case Prop::Overflow:
      return OVERFLOWS;
    case Prop::Display:
      return DISPLAYS;
    case Prop::PositionType:
      return POSITION_TYPES;
    case Prop::BoxSizing:
      return BOX_SIZINGS;
    case Prop::JustifyContent:
      return JUSTIFY_CONTENTS;
    case Prop::AlignItems:
      return ALIGN_ITEMS;
    case Prop::AlignSelf:
      return ALIGN_SELF;
    case Prop::AlignContent:
      return ALIGN_CONTENT;
#if NACAR_ORACLE_HAS_GRID
    case Prop::JustifyItems:
      return JUSTIFY_ITEMS;
    case Prop::JustifySelf:
      return JUSTIFY_SELF;
    case Prop::GridAutoFlow:
      return GRID_AUTO_FLOWS;
#endif
    default:
      return {};
  }
}

const char* enumName(Prop prop, int value) {
  for (const auto& choice : choicesOf(prop)) {
    if (choice.value == value) {
      return choice.name;
    }
  }
  std::abort();
}

#if NACAR_ORACLE_HAS_GRID || NACAR_ORACLE_HAS_ORDER
std::string formatInt(float value) {
  std::array<char, 32> buffer{};
  std::snprintf(buffer.data(), buffer.size(), "%d", static_cast<int>(value));
  return buffer.data();
}
#endif

#if NACAR_ORACLE_HAS_GRID
std::string formatSize(float value) {
  std::array<char, 32> buffer{};
  std::snprintf(
      buffer.data(), buffer.size(), "%zu", static_cast<std::size_t>(value));
  return buffer.data();
}

YGGridTrackType trackType(std::uint8_t code) {
  switch (code) {
    case 1:
      return YGGridTrackTypePoints;
    case 2:
      return YGGridTrackTypePercent;
    case 3:
      return YGGridTrackTypeFr;
    default:
      return YGGridTrackTypeAuto;
  }
}

const char* trackTypeName(std::uint8_t code) {
  switch (code) {
    case 1:
      return "YGGridTrackTypePoints";
    case 2:
      return "YGGridTrackTypePercent";
    case 3:
      return "YGGridTrackTypeFr";
    default:
      return "YGGridTrackTypeAuto";
  }
}
#endif

// A length of zero, or the clearing of a length whose default is zero
Value length(Random& random, std::uint32_t most) {
  const auto points = random.between(0, most);
  return points == 0 ? Value::ofUndefined()
                     : Value::ofPoints(static_cast<float>(points));
}

Value extent(Random& random) {
  switch (random.below(8)) {
    case 0:
      return Value::ofAuto();
    case 1:
      return Value::ofUndefined();
    case 2:
      return Value::ofPercent(static_cast<float>(random.between(0, 100)));
    default:
      return Value::ofPoints(static_cast<float>(random.between(0, 96)));
  }
}

Value bound(Random& random) {
  switch (random.below(8)) {
    case 0:
    case 1:
      return Value::ofUndefined();
    case 2:
      return Value::ofPercent(static_cast<float>(random.between(0, 100)));
    default:
      return Value::ofPoints(static_cast<float>(random.between(0, 96)));
  }
}

Value position(Random& random) {
  switch (random.below(8)) {
    case 0:
      return Value::ofUndefined();
    case 1:
      return Value::ofAuto();
    case 2:
      return Value::ofPercent(static_cast<float>(random.between(0, 100)));
    default:
      return Value::ofPoints(static_cast<float>(random.between(0, 96)));
  }
}

Value margin(Random& random) {
  switch (random.below(8)) {
    case 0:
    case 1:
      return Value::ofAuto();
    case 2:
      return Value::ofPercent(static_cast<float>(random.between(0, 100)));
    default:
      return length(random, 8);
  }
}

Value padding(Random& random) {
  if (random.below(4) == 0) {
    return Value::ofPercent(static_cast<float>(random.between(0, 100)));
  }
  return length(random, 8);
}

Value gap(Random& random) {
  if (random.below(4) == 0) {
    return Value::ofPercent(static_cast<float>(random.between(0, 100)));
  }
  return length(random, 6);
}

Value gridLine(Random& random) {
  switch (random.below(4)) {
    case 0:
      return Value::ofAuto();
    case 1:
      return Value::ofSpan(static_cast<float>(random.between(1, 3)));
    default:
      return Value::ofNumber(static_cast<float>(random.between(1, 4)));
  }
}

Value gridTrack(Random& random) {
  switch (random.below(5)) {
    case 0:
      return Value::ofTrack(0, 0.0F, 0.0F);
    case 1:
      return Value::ofTrack(1, static_cast<float>(random.between(0, 96)), 0.0F);
    case 2:
      return Value::ofTrack(
          2, static_cast<float>(random.between(0, 100)), 0.0F);
    case 3:
      return Value::ofTrack(3, static_cast<float>(random.between(1, 3)), 0.0F);
    default: {
      const auto number = static_cast<float>(random.between(1, 3));
      const auto minimum = static_cast<float>(random.between(0, 48));
      return Value::ofTrack(4, number, minimum);
    }
  }
}

void noAuto(YGNodeRef /*node*/) {
  std::abort();
}

using PointsSetter = void (*)(YGNodeRef, float);
using AutoSetter = void (*)(YGNodeRef);

void applySized(
    YGNodeRef node,
    const Value& v,
    PointsSetter points,
    PointsSetter percent,
    AutoSetter automatic) {
  switch (v.kind) {
    case Kind::Percent:
      percent(node, v.number);
      return;
    case Kind::Auto:
      automatic(node);
      return;
    case Kind::Points:
      points(node, v.number);
      return;
    default:
      points(node, YGUndefined);
      return;
  }
}

using EdgePointsSetter = void (*)(YGNodeRef, YGEdge, float);
using EdgeAutoSetter = void (*)(YGNodeRef, YGEdge);

void applyEdged(
    YGNodeRef node,
    YGEdge edge,
    const Value& v,
    EdgePointsSetter points,
    EdgePointsSetter percent,
    EdgeAutoSetter automatic) {
  switch (v.kind) {
    case Kind::Percent:
      percent(node, edge, v.number);
      return;
    case Kind::Auto:
      automatic(node, edge);
      return;
    case Kind::Points:
      points(node, edge, v.number);
      return;
    default:
      points(node, edge, YGUndefined);
      return;
  }
}

Value fromYogaValue(YGValue value) {
  switch (value.unit) {
    case YGUnitPoint:
      return Value::ofPoints(value.value);
    case YGUnitPercent:
      return Value::ofPercent(value.value);
    case YGUnitAuto:
      return Value::ofAuto();
    default:
      return Value::ofUndefined();
  }
}

// The number a setter gets: a cleared value is YGUndefined
float numberOf(const Value& v) {
  return v.kind == Kind::Undefined ? YGUndefined : v.number;
}

} // namespace

std::string formatFloat(float value) {
  if (std::isnan(value)) {
    return "YGUndefined";
  }
  std::array<char, 64> buffer{};
  std::snprintf(
      buffer.data(), buffer.size(), "%.9g", static_cast<double>(value));
  std::string text = buffer.data();
  if (text.find_first_of(".e") == std::string::npos) {
    text += ".0";
  }
  return text + "F";
}

Value Value::ofUndefined() {
  return Value{};
}

Value Value::ofPoints(float points) {
  return Value{.kind = Kind::Points, .number = points};
}

Value Value::ofPercent(float percent) {
  return Value{.kind = Kind::Percent, .number = percent};
}

Value Value::ofAuto() {
  return Value{.kind = Kind::Auto};
}

Value Value::ofNumber(float number) {
  return Value{.kind = Kind::Number, .number = number};
}

Value Value::ofSpan(float span) {
  return Value{.kind = Kind::Span, .number = span};
}

Value Value::ofTrack(std::uint8_t type, float number, float minimum) {
  return Value{
      .kind = Kind::Track, .number = number, .minimum = minimum, .track = type};
}

std::size_t slotCount() {
  return SLOT_OFFSETS[PROP_COUNT];
}

std::size_t slotOf(Prop prop, std::size_t sub) {
  return SLOT_OFFSETS[static_cast<std::size_t>(prop)] + sub;
}

std::size_t subCount(Prop prop) {
  return SPECS[static_cast<std::size_t>(prop)].subs;
}

bool isEnabled(Prop prop, bool grid) {
  if (prop == Prop::Order) {
    return HAS_ORDER;
  }
  if (static_cast<std::size_t>(prop) >= GRID_FIRST) {
    return grid && HAS_GRID;
  }
  return true;
}

bool isTrackProp(Prop prop) {
  return prop == Prop::GridTemplateColumn || prop == Prop::GridTemplateRow ||
      prop == Prop::GridAutoColumn || prop == Prop::GridAutoRow;
}

bool isCountProp(Prop prop) {
  return prop == Prop::GridTemplateColumnsCount ||
      prop == Prop::GridTemplateRowsCount ||
      prop == Prop::GridAutoColumnsCount || prop == Prop::GridAutoRowsCount;
}

Prop countOf(Prop trackProp) {
  switch (trackProp) {
    case Prop::GridTemplateColumn:
      return Prop::GridTemplateColumnsCount;
    case Prop::GridTemplateRow:
      return Prop::GridTemplateRowsCount;
    case Prop::GridAutoColumn:
      return Prop::GridAutoColumnsCount;
    default:
      return Prop::GridAutoRowsCount;
  }
}

Prop tracksOf(Prop countProp) {
  switch (countProp) {
    case Prop::GridTemplateColumnsCount:
      return Prop::GridTemplateColumn;
    case Prop::GridTemplateRowsCount:
      return Prop::GridTemplateRow;
    case Prop::GridAutoColumnsCount:
      return Prop::GridAutoColumn;
    default:
      return Prop::GridAutoRow;
  }
}

bool isAlwaysApplied(Prop prop) {
  return static_cast<std::size_t>(prop) >= GRID_FIRST;
}

const char* propName(Prop prop) {
  return SPECS[static_cast<std::size_t>(prop)].name;
}

Value defaultValue(Prop prop) {
  switch (prop) {
    case Prop::Direction:
      return Value::ofNumber(YGDirectionInherit);
    case Prop::FlexDirection:
      return Value::ofNumber(YGFlexDirectionColumn);
    case Prop::FlexWrap:
      return Value::ofNumber(YGWrapNoWrap);
    case Prop::Overflow:
      return Value::ofNumber(YGOverflowVisible);
    case Prop::Display:
      return Value::ofNumber(YGDisplayFlex);
    case Prop::PositionType:
      return Value::ofNumber(YGPositionTypeRelative);
    case Prop::BoxSizing:
      return Value::ofNumber(YGBoxSizingBorderBox);
    case Prop::Order:
    case Prop::FlexGrow:
    case Prop::FlexShrink:
      return Value::ofNumber(0.0F);
    case Prop::JustifyContent:
#if NACAR_ORACLE_HAS_CSS_NORMAL
      return Value::ofNumber(YGJustifyAuto);
#else
      return Value::ofNumber(YGJustifyFlexStart);
#endif
    case Prop::AlignItems:
      return Value::ofNumber(YGAlignStretch);
    case Prop::AlignSelf:
      return Value::ofNumber(YGAlignAuto);
    case Prop::AlignContent:
#if NACAR_ORACLE_HAS_CSS_NORMAL
      return Value::ofNumber(YGAlignAuto);
#else
      return Value::ofNumber(YGAlignFlexStart);
#endif
    case Prop::FlexBasis:
    case Prop::Width:
    case Prop::Height:
      return Value::ofAuto();
    case Prop::AspectRatio:
    case Prop::MinWidth:
    case Prop::MinHeight:
    case Prop::MaxWidth:
    case Prop::MaxHeight:
    case Prop::Position:
    case Prop::Margin:
    case Prop::Padding:
    case Prop::Border:
    case Prop::Gap:
      return Value::ofUndefined();
#if NACAR_ORACLE_HAS_GRID
    case Prop::JustifyItems:
      return Value::ofNumber(YGJustifyStretch);
    case Prop::JustifySelf:
      return Value::ofNumber(YGJustifyAuto);
    case Prop::GridAutoFlow:
      return Value::ofNumber(YGGridAutoFlowRow);
#else
    case Prop::JustifyItems:
    case Prop::JustifySelf:
    case Prop::GridAutoFlow:
      return Value::ofUndefined();
#endif
    case Prop::GridColumnStart:
    case Prop::GridColumnEnd:
    case Prop::GridRowStart:
    case Prop::GridRowEnd:
      return Value::ofAuto();
    case Prop::GridTemplateColumnsCount:
    case Prop::GridTemplateRowsCount:
    case Prop::GridAutoColumnsCount:
    case Prop::GridAutoRowsCount:
      return Value::ofNumber(0.0F);
    case Prop::GridTemplateColumn:
    case Prop::GridTemplateRow:
    case Prop::GridAutoColumn:
    case Prop::GridAutoRow:
      return Value::ofTrack(0, 0.0F, 0.0F);
    case Prop::Count:
      break;
  }
  std::abort();
}

Value randomValue(Prop prop, bool grid, Random& random) {
  switch (prop) {
    case Prop::Order:
      return Value::ofNumber(static_cast<float>(random.below(4)) - 1.0F);
    case Prop::FlexGrow:
    case Prop::FlexShrink: {
      // Zero is the default, so it is drawn as the clearing of the factor
      const auto factor = random.below(3);
      return factor == 0 ? Value::ofUndefined()
                         : Value::ofNumber(static_cast<float>(factor));
    }
    case Prop::AspectRatio:
      if (random.below(3) == 0) {
        return Value::ofUndefined();
      }
      return Value::ofNumber(static_cast<float>(random.between(1, 4)) * 0.5F);
    case Prop::FlexBasis:
    case Prop::Width:
    case Prop::Height:
      return extent(random);
    case Prop::MinWidth:
    case Prop::MinHeight:
    case Prop::MaxWidth:
    case Prop::MaxHeight:
      return bound(random);
    case Prop::Position:
      return position(random);
    case Prop::Margin:
      return margin(random);
    case Prop::Padding:
      return padding(random);
    case Prop::Border: {
      const auto width = random.below(4);
      return width == 0 ? Value::ofUndefined()
                        : Value::ofPoints(static_cast<float>(width));
    }
    case Prop::Gap:
      return gap(random);
    case Prop::Display: {
      const auto pick = random.below(grid ? 4U : 3U);
      if (pick == 3U) {
        return Value::ofNumber(static_cast<float>(GRID_DISPLAY));
      }
      return Value::ofNumber(static_cast<float>(DISPLAYS[pick].value));
    }
    case Prop::GridColumnStart:
    case Prop::GridColumnEnd:
    case Prop::GridRowStart:
    case Prop::GridRowEnd:
      return gridLine(random);
    case Prop::GridTemplateColumnsCount:
    case Prop::GridTemplateRowsCount:
    case Prop::GridAutoColumnsCount:
    case Prop::GridAutoRowsCount:
      return Value::ofNumber(static_cast<float>(random.below(4)));
    case Prop::GridTemplateColumn:
    case Prop::GridTemplateRow:
    case Prop::GridAutoColumn:
    case Prop::GridAutoRow:
      return gridTrack(random);
    case Prop::Direction:
    case Prop::FlexDirection:
    case Prop::FlexWrap:
    case Prop::Overflow:
    case Prop::PositionType:
    case Prop::BoxSizing:
    case Prop::JustifyContent:
    case Prop::AlignItems:
    case Prop::AlignSelf:
    case Prop::AlignContent:
    case Prop::JustifyItems:
    case Prop::JustifySelf:
    case Prop::GridAutoFlow: {
      const auto choices = choicesOf(prop);
      if (choices.empty()) {
        std::abort();
      }
      const auto& choice =
          choices[random.below(static_cast<std::uint32_t>(choices.size()))];
      return Value::ofNumber(static_cast<float>(choice.value));
    }
    case Prop::Count:
      break;
  }
  std::abort();
}

Value lanesDisplay() {
  return Value::ofNumber(static_cast<float>(LANES_DISPLAY));
}

Value randomLanesDisplay(Random& random) {
  constexpr std::array<int, 8> CHOICES = {
      LANES_DISPLAY,
      LANES_DISPLAY,
      LANES_DISPLAY,
      LANES_DISPLAY,
      GRID_DISPLAY,
      YGDisplayFlex,
      YGDisplayNone,
      YGDisplayContents};
  return Value::ofNumber(static_cast<float>(CHOICES[random.below(8)]));
}

void enableLanes(
    [[maybe_unused]] YGConfigRef config,
    [[maybe_unused]] bool lanes) {
#if NACAR_ORACLE_HAS_GRID_LANES
  if (lanes) {
    YGConfigSetExperimentalFeatureEnabled(
        config, YGExperimentalFeatureGridLanes, true);
  }
#endif
}

std::string printLanesFeature(bool lanes, std::string_view config) {
  return lanes ? "  YGConfigSetExperimentalFeatureEnabled(" +
          std::string{config} + ", YGExperimentalFeatureGridLanes, true);\n"
               : std::string{};
}

// A new tree never sets what the live one cleared, so the two are compared
bool needsApplying(Prop prop, std::size_t /*sub*/, const Value& value) {
  return value.kind != Kind::Undefined &&
      (isAlwaysApplied(prop) || value != defaultValue(prop));
}

void applyProperty(YGNodeRef node, Prop prop, std::size_t sub, const Value& v) {
  switch (prop) {
    case Prop::Direction:
      YGNodeStyleSetDirection(node, static_cast<YGDirection>(v.number));
      return;
    case Prop::FlexDirection:
      YGNodeStyleSetFlexDirection(node, static_cast<YGFlexDirection>(v.number));
      return;
    case Prop::FlexWrap:
      YGNodeStyleSetFlexWrap(node, static_cast<YGWrap>(v.number));
      return;
    case Prop::Overflow:
      YGNodeStyleSetOverflow(node, static_cast<YGOverflow>(v.number));
      return;
    case Prop::Display:
      YGNodeStyleSetDisplay(node, static_cast<YGDisplay>(v.number));
      return;
    case Prop::PositionType:
      YGNodeStyleSetPositionType(node, static_cast<YGPositionType>(v.number));
      return;
    case Prop::BoxSizing:
      YGNodeStyleSetBoxSizing(node, static_cast<YGBoxSizing>(v.number));
      return;
    case Prop::Order:
#if NACAR_ORACLE_HAS_ORDER
      YGNodeStyleSetOrder(node, static_cast<int>(v.number));
#endif
      return;
    case Prop::JustifyContent:
      YGNodeStyleSetJustifyContent(node, static_cast<YGJustify>(v.number));
      return;
    case Prop::AlignItems:
      YGNodeStyleSetAlignItems(node, static_cast<YGAlign>(v.number));
      return;
    case Prop::AlignSelf:
      YGNodeStyleSetAlignSelf(node, static_cast<YGAlign>(v.number));
      return;
    case Prop::AlignContent:
      YGNodeStyleSetAlignContent(node, static_cast<YGAlign>(v.number));
      return;
    case Prop::FlexGrow:
      YGNodeStyleSetFlexGrow(node, numberOf(v));
      return;
    case Prop::FlexShrink:
      YGNodeStyleSetFlexShrink(node, numberOf(v));
      return;
    case Prop::FlexBasis:
      applySized(
          node,
          v,
          YGNodeStyleSetFlexBasis,
          YGNodeStyleSetFlexBasisPercent,
          YGNodeStyleSetFlexBasisAuto);
      return;
    case Prop::AspectRatio:
      YGNodeStyleSetAspectRatio(node, numberOf(v));
      return;
    case Prop::Width:
      applySized(
          node,
          v,
          YGNodeStyleSetWidth,
          YGNodeStyleSetWidthPercent,
          YGNodeStyleSetWidthAuto);
      return;
    case Prop::Height:
      applySized(
          node,
          v,
          YGNodeStyleSetHeight,
          YGNodeStyleSetHeightPercent,
          YGNodeStyleSetHeightAuto);
      return;
    case Prop::MinWidth:
      applySized(
          node,
          v,
          YGNodeStyleSetMinWidth,
          YGNodeStyleSetMinWidthPercent,
          noAuto);
      return;
    case Prop::MinHeight:
      applySized(
          node,
          v,
          YGNodeStyleSetMinHeight,
          YGNodeStyleSetMinHeightPercent,
          noAuto);
      return;
    case Prop::MaxWidth:
      applySized(
          node,
          v,
          YGNodeStyleSetMaxWidth,
          YGNodeStyleSetMaxWidthPercent,
          noAuto);
      return;
    case Prop::MaxHeight:
      applySized(
          node,
          v,
          YGNodeStyleSetMaxHeight,
          YGNodeStyleSetMaxHeightPercent,
          noAuto);
      return;
    case Prop::Position:
      applyEdged(
          node,
          EDGES[sub],
          v,
          YGNodeStyleSetPosition,
          YGNodeStyleSetPositionPercent,
          YGNodeStyleSetPositionAuto);
      return;
    case Prop::Margin:
      applyEdged(
          node,
          EDGES[sub],
          v,
          YGNodeStyleSetMargin,
          YGNodeStyleSetMarginPercent,
          YGNodeStyleSetMarginAuto);
      return;
    case Prop::Padding:
      if (v.kind == Kind::Percent) {
        YGNodeStyleSetPaddingPercent(node, EDGES[sub], v.number);
      } else {
        YGNodeStyleSetPadding(node, EDGES[sub], numberOf(v));
      }
      return;
    case Prop::Border:
      YGNodeStyleSetBorder(node, EDGES[sub], numberOf(v));
      return;
    case Prop::Gap:
      if (v.kind == Kind::Percent) {
        YGNodeStyleSetGapPercent(node, GUTTERS[sub], v.number);
      } else {
        YGNodeStyleSetGap(node, GUTTERS[sub], numberOf(v));
      }
      return;
    default:
      break;
  }
#if NACAR_ORACLE_HAS_GRID
  switch (prop) {
    case Prop::JustifyItems:
      YGNodeStyleSetJustifyItems(node, static_cast<YGJustify>(v.number));
      return;
    case Prop::JustifySelf:
      YGNodeStyleSetJustifySelf(node, static_cast<YGJustify>(v.number));
      return;
    case Prop::GridAutoFlow:
      YGNodeStyleSetGridAutoFlow(node, static_cast<YGGridAutoFlow>(v.number));
      return;
    case Prop::GridColumnStart:
      if (v.kind == Kind::Auto) {
        YGNodeStyleSetGridColumnStartAuto(node);
      } else if (v.kind == Kind::Span) {
        YGNodeStyleSetGridColumnStartSpan(node, static_cast<int>(v.number));
      } else {
        YGNodeStyleSetGridColumnStart(node, static_cast<int>(v.number));
      }
      return;
    case Prop::GridColumnEnd:
      if (v.kind == Kind::Auto) {
        YGNodeStyleSetGridColumnEndAuto(node);
      } else if (v.kind == Kind::Span) {
        YGNodeStyleSetGridColumnEndSpan(node, static_cast<int>(v.number));
      } else {
        YGNodeStyleSetGridColumnEnd(node, static_cast<int>(v.number));
      }
      return;
    case Prop::GridRowStart:
      if (v.kind == Kind::Auto) {
        YGNodeStyleSetGridRowStartAuto(node);
      } else if (v.kind == Kind::Span) {
        YGNodeStyleSetGridRowStartSpan(node, static_cast<int>(v.number));
      } else {
        YGNodeStyleSetGridRowStart(node, static_cast<int>(v.number));
      }
      return;
    case Prop::GridRowEnd:
      if (v.kind == Kind::Auto) {
        YGNodeStyleSetGridRowEndAuto(node);
      } else if (v.kind == Kind::Span) {
        YGNodeStyleSetGridRowEndSpan(node, static_cast<int>(v.number));
      } else {
        YGNodeStyleSetGridRowEnd(node, static_cast<int>(v.number));
      }
      return;
    case Prop::GridTemplateColumnsCount:
      YGNodeStyleSetGridTemplateColumnsCount(
          node, static_cast<std::size_t>(v.number));
      return;
    case Prop::GridTemplateRowsCount:
      YGNodeStyleSetGridTemplateRowsCount(
          node, static_cast<std::size_t>(v.number));
      return;
    case Prop::GridAutoColumnsCount:
      YGNodeStyleSetGridAutoColumnsCount(
          node, static_cast<std::size_t>(v.number));
      return;
    case Prop::GridAutoRowsCount:
      YGNodeStyleSetGridAutoRowsCount(node, static_cast<std::size_t>(v.number));
      return;
    case Prop::GridTemplateColumn:
    case Prop::GridTemplateRow:
    case Prop::GridAutoColumn:
    case Prop::GridAutoRow: {
      const bool column =
          prop == Prop::GridTemplateColumn || prop == Prop::GridAutoColumn;
      const bool automatic =
          prop == Prop::GridAutoColumn || prop == Prop::GridAutoRow;
      if (v.track == 4) {
        if (column && automatic) {
          YGNodeStyleSetGridAutoColumnMinMax(
              node,
              sub,
              YGGridTrackTypePoints,
              v.minimum,
              YGGridTrackTypeFr,
              v.number);
        } else if (column) {
          YGNodeStyleSetGridTemplateColumnMinMax(
              node,
              sub,
              YGGridTrackTypePoints,
              v.minimum,
              YGGridTrackTypeFr,
              v.number);
        } else if (automatic) {
          YGNodeStyleSetGridAutoRowMinMax(
              node,
              sub,
              YGGridTrackTypePoints,
              v.minimum,
              YGGridTrackTypeFr,
              v.number);
        } else {
          YGNodeStyleSetGridTemplateRowMinMax(
              node,
              sub,
              YGGridTrackTypePoints,
              v.minimum,
              YGGridTrackTypeFr,
              v.number);
        }
        return;
      }
      const auto type = trackType(v.track);
      if (column && automatic) {
        YGNodeStyleSetGridAutoColumn(node, sub, type, v.number);
      } else if (column) {
        YGNodeStyleSetGridTemplateColumn(node, sub, type, v.number);
      } else if (automatic) {
        YGNodeStyleSetGridAutoRow(node, sub, type, v.number);
      } else {
        YGNodeStyleSetGridTemplateRow(node, sub, type, v.number);
      }
      return;
    }
    default:
      break;
  }
#endif
}

std::string printProperty(
    Prop prop,
    [[maybe_unused]] std::size_t sub,
    const Value& v,
    std::string_view node) {
  const std::string n{node};
  const auto edge = std::string{EDGE_NAMES[sub % EDGE_COUNT]};
  const auto gutter = std::string{GUTTER_NAMES[sub % GUTTER_COUNT]};
  auto sized = [&](const char* points,
                   const char* percent,
                   const char* automatic) -> std::string {
    switch (v.kind) {
      case Kind::Percent:
        return std::string{percent} + "(" + n + ", " + formatFloat(v.number) +
            ");";
      case Kind::Auto:
        return std::string{automatic} + "(" + n + ");";
      case Kind::Points:
        return std::string{points} + "(" + n + ", " + formatFloat(v.number) +
            ");";
      default:
        return std::string{points} + "(" + n + ", YGUndefined);";
    }
  };
  auto edged = [&](const char* points,
                   const char* percent,
                   const char* automatic) -> std::string {
    switch (v.kind) {
      case Kind::Percent:
        return std::string{percent} + "(" + n + ", " + edge + ", " +
            formatFloat(v.number) + ");";
      case Kind::Auto:
        return std::string{automatic} + "(" + n + ", " + edge + ");";
      case Kind::Points:
        return std::string{points} + "(" + n + ", " + edge + ", " +
            formatFloat(v.number) + ");";
      default:
        return std::string{points} + "(" + n + ", " + edge + ", YGUndefined);";
    }
  };
  switch (prop) {
    case Prop::Direction:
    case Prop::FlexDirection:
    case Prop::FlexWrap:
    case Prop::Overflow:
    case Prop::Display:
    case Prop::PositionType:
    case Prop::BoxSizing:
    case Prop::JustifyContent:
    case Prop::AlignItems:
    case Prop::AlignSelf:
    case Prop::AlignContent: {
      const char* setter = nullptr;
      switch (prop) {
        case Prop::Direction:
          setter = "YGNodeStyleSetDirection";
          break;
        case Prop::FlexDirection:
          setter = "YGNodeStyleSetFlexDirection";
          break;
        case Prop::FlexWrap:
          setter = "YGNodeStyleSetFlexWrap";
          break;
        case Prop::Overflow:
          setter = "YGNodeStyleSetOverflow";
          break;
        case Prop::Display:
          setter = "YGNodeStyleSetDisplay";
          break;
        case Prop::PositionType:
          setter = "YGNodeStyleSetPositionType";
          break;
        case Prop::BoxSizing:
          setter = "YGNodeStyleSetBoxSizing";
          break;
        case Prop::JustifyContent:
          setter = "YGNodeStyleSetJustifyContent";
          break;
        case Prop::AlignItems:
          setter = "YGNodeStyleSetAlignItems";
          break;
        case Prop::AlignSelf:
          setter = "YGNodeStyleSetAlignSelf";
          break;
        default:
          setter = "YGNodeStyleSetAlignContent";
          break;
      }
      return std::string{setter} + "(" + n + ", " +
          enumName(prop, static_cast<int>(v.number)) + ");";
    }
    case Prop::Order:
#if NACAR_ORACLE_HAS_ORDER
      return "YGNodeStyleSetOrder(" + n + ", " + formatInt(v.number) + ");";
#else
      return {};
#endif
    case Prop::FlexGrow:
      return "YGNodeStyleSetFlexGrow(" + n + ", " + formatFloat(numberOf(v)) +
          ");";
    case Prop::FlexShrink:
      return "YGNodeStyleSetFlexShrink(" + n + ", " + formatFloat(numberOf(v)) +
          ");";
    case Prop::FlexBasis:
      return sized(
          "YGNodeStyleSetFlexBasis",
          "YGNodeStyleSetFlexBasisPercent",
          "YGNodeStyleSetFlexBasisAuto");
    case Prop::AspectRatio:
      return "YGNodeStyleSetAspectRatio(" + n + ", " +
          (v.kind == Kind::Undefined ? std::string{"YGUndefined"}
                                     : formatFloat(v.number)) +
          ");";
    case Prop::Width:
      return sized(
          "YGNodeStyleSetWidth",
          "YGNodeStyleSetWidthPercent",
          "YGNodeStyleSetWidthAuto");
    case Prop::Height:
      return sized(
          "YGNodeStyleSetHeight",
          "YGNodeStyleSetHeightPercent",
          "YGNodeStyleSetHeightAuto");
    case Prop::MinWidth:
      return sized(
          "YGNodeStyleSetMinWidth", "YGNodeStyleSetMinWidthPercent", "");
    case Prop::MinHeight:
      return sized(
          "YGNodeStyleSetMinHeight", "YGNodeStyleSetMinHeightPercent", "");
    case Prop::MaxWidth:
      return sized(
          "YGNodeStyleSetMaxWidth", "YGNodeStyleSetMaxWidthPercent", "");
    case Prop::MaxHeight:
      return sized(
          "YGNodeStyleSetMaxHeight", "YGNodeStyleSetMaxHeightPercent", "");
    case Prop::Position:
      return edged(
          "YGNodeStyleSetPosition",
          "YGNodeStyleSetPositionPercent",
          "YGNodeStyleSetPositionAuto");
    case Prop::Margin:
      return edged(
          "YGNodeStyleSetMargin",
          "YGNodeStyleSetMarginPercent",
          "YGNodeStyleSetMarginAuto");
    case Prop::Padding:
      if (v.kind == Kind::Percent) {
        return "YGNodeStyleSetPaddingPercent(" + n + ", " + edge + ", " +
            formatFloat(v.number) + ");";
      }
      return "YGNodeStyleSetPadding(" + n + ", " + edge + ", " +
          formatFloat(numberOf(v)) + ");";
    case Prop::Border:
      return "YGNodeStyleSetBorder(" + n + ", " + edge + ", " +
          formatFloat(numberOf(v)) + ");";
    case Prop::Gap:
      if (v.kind == Kind::Percent) {
        return "YGNodeStyleSetGapPercent(" + n + ", " + gutter + ", " +
            formatFloat(v.number) + ");";
      }
      return "YGNodeStyleSetGap(" + n + ", " + gutter + ", " +
          formatFloat(numberOf(v)) + ");";
    default:
      break;
  }
#if NACAR_ORACLE_HAS_GRID
  switch (prop) {
    case Prop::JustifyItems:
      return "YGNodeStyleSetJustifyItems(" + n + ", " +
          enumName(prop, static_cast<int>(v.number)) + ");";
    case Prop::JustifySelf:
      return "YGNodeStyleSetJustifySelf(" + n + ", " +
          enumName(prop, static_cast<int>(v.number)) + ");";
    case Prop::GridAutoFlow:
      return "YGNodeStyleSetGridAutoFlow(" + n + ", " +
          enumName(prop, static_cast<int>(v.number)) + ");";
    case Prop::GridColumnStart:
    case Prop::GridColumnEnd:
    case Prop::GridRowStart:
    case Prop::GridRowEnd: {
      const bool start =
          prop == Prop::GridColumnStart || prop == Prop::GridRowStart;
      const bool column =
          prop == Prop::GridColumnStart || prop == Prop::GridColumnEnd;
      std::string base =
          column ? "YGNodeStyleSetGridColumn" : "YGNodeStyleSetGridRow";
      base += start ? "Start" : "End";
      if (v.kind == Kind::Auto) {
        return base + "Auto(" + n + ");";
      }
      if (v.kind == Kind::Span) {
        return base + "Span(" + n + ", " + formatInt(v.number) + ");";
      }
      return base + "(" + n + ", " + formatInt(v.number) + ");";
    }
    case Prop::GridTemplateColumnsCount:
      return "YGNodeStyleSetGridTemplateColumnsCount(" + n + ", " +
          formatSize(v.number) + ");";
    case Prop::GridTemplateRowsCount:
      return "YGNodeStyleSetGridTemplateRowsCount(" + n + ", " +
          formatSize(v.number) + ");";
    case Prop::GridAutoColumnsCount:
      return "YGNodeStyleSetGridAutoColumnsCount(" + n + ", " +
          formatSize(v.number) + ");";
    case Prop::GridAutoRowsCount:
      return "YGNodeStyleSetGridAutoRowsCount(" + n + ", " +
          formatSize(v.number) + ");";
    case Prop::GridTemplateColumn:
    case Prop::GridTemplateRow:
    case Prop::GridAutoColumn:
    case Prop::GridAutoRow: {
      const bool column =
          prop == Prop::GridTemplateColumn || prop == Prop::GridAutoColumn;
      const bool automatic =
          prop == Prop::GridAutoColumn || prop == Prop::GridAutoRow;
      std::string base = "YGNodeStyleSetGrid";
      base += automatic ? "Auto" : "Template";
      base += column ? "Column" : "Row";
      const std::string index = std::to_string(sub);
      if (v.track == 4) {
        return base + "MinMax(" + n + ", " + index +
            ", YGGridTrackTypePoints, " + formatFloat(v.minimum) +
            ", YGGridTrackTypeFr, " + formatFloat(v.number) + ");";
      }
      return base + "(" + n + ", " + index + ", " + trackTypeName(v.track) +
          ", " + formatFloat(v.number) + ");";
    }
    default:
      break;
  }
#endif
  return {};
}

bool hasReadback(Prop prop) {
  switch (prop) {
    case Prop::Direction:
    case Prop::FlexDirection:
    case Prop::FlexWrap:
    case Prop::Overflow:
    case Prop::Display:
    case Prop::PositionType:
    case Prop::BoxSizing:
    case Prop::JustifyContent:
    case Prop::AlignItems:
    case Prop::AlignSelf:
    case Prop::AlignContent:
    case Prop::FlexGrow:
    case Prop::FlexShrink:
    case Prop::FlexBasis:
    case Prop::AspectRatio:
    case Prop::Width:
    case Prop::Height:
    case Prop::MinWidth:
    case Prop::MinHeight:
    case Prop::MaxWidth:
    case Prop::MaxHeight:
    case Prop::Position:
    case Prop::Margin:
    case Prop::Padding:
    case Prop::Border:
    case Prop::Gap:
      return NACAR_ORACLE_HAS_GAP_VALUE == 1;
    case Prop::Order:
      return HAS_ORDER;
#if NACAR_ORACLE_HAS_GRID
    case Prop::JustifyItems:
    case Prop::JustifySelf:
    case Prop::GridAutoFlow:
    case Prop::GridColumnStart:
    case Prop::GridColumnEnd:
    case Prop::GridRowStart:
    case Prop::GridRowEnd:
      return true;
#endif
    default:
      return false;
  }
}

Value readProperty(YGNodeConstRef node, Prop prop, std::size_t sub) {
  switch (prop) {
    case Prop::Direction:
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetDirection(node)));
    case Prop::FlexDirection:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetFlexDirection(node)));
    case Prop::FlexWrap:
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetFlexWrap(node)));
    case Prop::Overflow:
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetOverflow(node)));
    case Prop::Display:
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetDisplay(node)));
    case Prop::PositionType:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetPositionType(node)));
    case Prop::BoxSizing:
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetBoxSizing(node)));
    case Prop::Order:
#if NACAR_ORACLE_HAS_ORDER
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetOrder(node)));
#else
      break;
#endif
    case Prop::JustifyContent:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetJustifyContent(node)));
    case Prop::AlignItems:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetAlignItems(node)));
    case Prop::AlignSelf:
      return Value::ofNumber(static_cast<float>(YGNodeStyleGetAlignSelf(node)));
    case Prop::AlignContent:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetAlignContent(node)));
    case Prop::FlexGrow:
      return Value::ofNumber(YGNodeStyleGetFlexGrow(node));
    case Prop::FlexShrink:
      return Value::ofNumber(YGNodeStyleGetFlexShrink(node));
    case Prop::FlexBasis:
      return fromYogaValue(YGNodeStyleGetFlexBasis(node));
    case Prop::AspectRatio: {
      const float ratio = YGNodeStyleGetAspectRatio(node);
      return std::isnan(ratio) ? Value::ofUndefined() : Value::ofNumber(ratio);
    }
    case Prop::Width:
      return fromYogaValue(YGNodeStyleGetWidth(node));
    case Prop::Height:
      return fromYogaValue(YGNodeStyleGetHeight(node));
    case Prop::MinWidth:
      return fromYogaValue(YGNodeStyleGetMinWidth(node));
    case Prop::MinHeight:
      return fromYogaValue(YGNodeStyleGetMinHeight(node));
    case Prop::MaxWidth:
      return fromYogaValue(YGNodeStyleGetMaxWidth(node));
    case Prop::MaxHeight:
      return fromYogaValue(YGNodeStyleGetMaxHeight(node));
    case Prop::Position:
      return fromYogaValue(YGNodeStyleGetPosition(node, EDGES[sub]));
    case Prop::Margin:
      return fromYogaValue(YGNodeStyleGetMargin(node, EDGES[sub]));
    case Prop::Padding:
      return fromYogaValue(YGNodeStyleGetPadding(node, EDGES[sub]));
    case Prop::Border: {
      const float border = YGNodeStyleGetBorder(node, EDGES[sub]);
      return std::isnan(border) ? Value::ofUndefined()
                                : Value::ofPoints(border);
    }
    case Prop::Gap:
#if NACAR_ORACLE_HAS_GAP_VALUE
      return fromYogaValue(YGNodeStyleGetGap(node, GUTTERS[sub]));
#else
      break;
#endif
#if NACAR_ORACLE_HAS_GRID
    case Prop::JustifyItems:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetJustifyItems(node)));
    case Prop::JustifySelf:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetJustifySelf(node)));
    case Prop::GridAutoFlow:
      return Value::ofNumber(
          static_cast<float>(YGNodeStyleGetGridAutoFlow(node)));
    case Prop::GridColumnStart:
    case Prop::GridColumnEnd:
    case Prop::GridRowStart:
    case Prop::GridRowEnd: {
      // Yoga reads an auto or span line as 0, so both read back as auto.
      const int line = prop == Prop::GridColumnStart
          ? YGNodeStyleGetGridColumnStart(node)
          : prop == Prop::GridColumnEnd ? YGNodeStyleGetGridColumnEnd(node)
          : prop == Prop::GridRowStart  ? YGNodeStyleGetGridRowStart(node)
                                        : YGNodeStyleGetGridRowEnd(node);
      return line == 0 ? Value::ofAuto()
                       : Value::ofNumber(static_cast<float>(line));
    }
#endif
    default:
      break;
  }
  return Value{};
}

} // namespace nacar::oracle
