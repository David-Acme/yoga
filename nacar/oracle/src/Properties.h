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
#include <span>
#include <string>
#include <string_view>

#include "nacar/oracle/src/Random.h"

#ifndef NACAR_ORACLE_HAS_ORDER
#define NACAR_ORACLE_HAS_ORDER 0
#endif

#ifndef NACAR_ORACLE_HAS_GRID
#define NACAR_ORACLE_HAS_GRID 0
#endif

#ifndef NACAR_ORACLE_HAS_GRID_LANES
#define NACAR_ORACLE_HAS_GRID_LANES 0
#endif

#ifndef NACAR_ORACLE_HAS_CSS_NORMAL
#define NACAR_ORACLE_HAS_CSS_NORMAL 0
#endif

#ifndef NACAR_ORACLE_HAS_GAP_VALUE
#define NACAR_ORACLE_HAS_GAP_VALUE 0
#endif

#ifndef NACAR_ORACLE_HAS_EXTENDED
#define NACAR_ORACLE_HAS_EXTENDED 0
#endif

namespace nacar::oracle {

inline constexpr bool HAS_ORDER = NACAR_ORACLE_HAS_ORDER != 0;
inline constexpr bool HAS_GRID = NACAR_ORACLE_HAS_GRID != 0;
inline constexpr bool HAS_GRID_LANES = NACAR_ORACLE_HAS_GRID_LANES != 0;
/** The extended pass needs YGNodeClone, YGNodeSetNodeType and
 * YGConfigSetErrata. */
inline constexpr bool HAS_EXTENDED = NACAR_ORACLE_HAS_EXTENDED != 0;

inline constexpr std::size_t EDGE_COUNT = 9;
inline constexpr std::size_t GUTTER_COUNT = 3;
inline constexpr std::size_t TRACK_COUNT = 3;

/** Every style property the generator can set. Order matters: count props come
 * before their track props so a fresh tree sizes the track list first. */
enum class Prop : std::uint8_t {
  Direction,
  FlexDirection,
  FlexWrap,
  Overflow,
  Display,
  PositionType,
  BoxSizing,
  Order,
  JustifyContent,
  AlignItems,
  AlignSelf,
  AlignContent,
  FlexGrow,
  FlexShrink,
  FlexBasis,
  AspectRatio,
  Width,
  Height,
  MinWidth,
  MinHeight,
  MaxWidth,
  MaxHeight,
  Position,
  Margin,
  Padding,
  Border,
  Gap,
  JustifyItems,
  JustifySelf,
  GridAutoFlow,
  GridColumnStart,
  GridColumnEnd,
  GridRowStart,
  GridRowEnd,
  GridTemplateColumnsCount,
  GridTemplateRowsCount,
  GridAutoColumnsCount,
  GridAutoRowsCount,
  GridTemplateColumn,
  GridTemplateRow,
  GridAutoColumn,
  GridAutoRow,
  Count
};

inline constexpr std::size_t PROP_COUNT = static_cast<std::size_t>(Prop::Count);

enum class Kind : std::uint8_t {
  Undefined,
  Points,
  Percent,
  Auto,
  Number,
  Span,
  Track
};

/**
 * One style value. Track values use `track` for the grid track type (0 auto,
 * 1 points, 2 percent, 3 fr, 4 minmax), `number` for the size and `minimum`
 * for the points minimum of a minmax track.
 */
struct Value {
  Kind kind = Kind::Undefined;
  float number = 0.0F;
  float minimum = 0.0F;
  std::uint8_t track = 0;

  bool operator==(const Value& other) const = default;

  static Value ofUndefined();
  static Value ofPoints(float points);
  static Value ofPercent(float percent);
  static Value ofAuto();
  static Value ofNumber(float number);
  static Value ofSpan(float span);
  static Value ofTrack(std::uint8_t type, float number, float minimum);
};

/** Slot count of one node's style: every (property, sub-index) pair. */
std::size_t slotCount();
std::size_t slotOf(Prop prop, std::size_t sub);

std::size_t subCount(Prop prop);
bool isEnabled(Prop prop, bool grid);
bool isTrackProp(Prop prop);
bool isCountProp(Prop prop);
Prop countOf(Prop trackProp);
Prop tracksOf(Prop countProp);
/** Set on every node at creation and in every fresh tree, even at defaults. */
bool isAlwaysApplied(Prop prop);
const char* propName(Prop prop);

Value defaultValue(Prop prop);
/** C++ float literal that round-trips, or YGUndefined for NaN. */
std::string formatFloat(float value);
Value randomValue(Prop prop, bool grid, Random& random);
/** The Display value of a grid lanes container. */
Value lanesDisplay();
/** A Display value of a grid lanes tree: lanes half of the time, else grid,
 * flex, none or contents. */
Value randomLanesDisplay(Random& random);
/** Turns the experimental grid lanes feature of `config` on, when `lanes`. */
void enableLanes(YGConfigRef config, bool lanes);
/** The line of a reproduction that does what enableLanes does. */
std::string printLanesFeature(bool lanes, std::string_view config);

/** True when the fresh tree must apply this slot. */
bool needsApplying(Prop prop, std::size_t sub, const Value& value);

void applyProperty(YGNodeRef node, Prop prop, std::size_t sub, const Value& v);
std::string printProperty(
    Prop prop,
    std::size_t sub,
    const Value& v,
    std::string_view node);
/** Reads a slot back from Yoga for the model self-check. Flex props only. */
Value readProperty(YGNodeConstRef node, Prop prop, std::size_t sub);
bool hasReadback(Prop prop);

} // namespace nacar::oracle
