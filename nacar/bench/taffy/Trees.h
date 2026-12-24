/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Reads the trees of the comparison with Taffy and builds them in Yoga. The
// Rust side of the same format and arithmetic is in src/.

#pragma once

#include <yoga/Yoga.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nacar {

struct Unsupported {
  std::string name;
};

[[noreturn]] inline void unsupported(std::string name) {
  std::replace(name.begin(), name.end(), ' ', '_');
  throw Unsupported{std::move(name)};
}

struct Measure {
  enum class Kind { Words, Ahem, Chars, Intrinsic, Blocks, Text, Image };
  Kind kind = Kind::Words;
  // The words, or the characters of Scenarios.cpp's text
  int words = 0;
  float size = 10;
  float line = 10;
  bool vertical = false;
  // The glyphs between the places where a line may break
  std::vector<int> segments;
  // The text of Yoga's own fixtures
  std::string text;
  // Up to two inline blocks 10 high: their widths together and the wider one
  float full = 0;
  float longest = 0;
  // Any text of one font: the baseline of a line, the widths of its words, and
  // of the space before each; a space below zero is a forced break
  float ascent = 0;
  std::vector<float> widths;
  std::vector<float> spaces;
};

enum class Kind { Node, Contents, Helper };

struct Element {
  Kind kind = Kind::Helper;
  int index = -1;
  std::vector<std::pair<std::string, std::string>> css;
  std::optional<Measure> measure;
  std::vector<std::size_t> children;
  // The leaf that the leaf operations of the benchmark change
  bool mid = false;
};

struct Case {
  std::string id;
  float width = YGUndefined;
  float height = YGUndefined;
  bool round = false;
  // data-experiments names it, as Yoga's own tests turn it on
  bool webFlexBasis = false;
  // The page is the box the root sits in: a block box, the viewport of Taffy's
  // fixtures, or none: the sizes are the owner's
  enum class Page { Block, Viewport, Owner };
  Page page = Page::Block;
  std::vector<Element> elements;
};

inline std::string_view trim(std::string_view text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text[0]))) {
    text.remove_prefix(1);
  }
  while (!text.empty() &&
         std::isspace(static_cast<unsigned char>(text.back()))) {
    text.remove_suffix(1);
  }
  return text;
}

inline std::vector<std::string> split(std::string_view text, char by) {
  std::vector<std::string> parts;
  std::size_t from = 0;
  for (;;) {
    const std::size_t to = text.find(by, from);
    parts.emplace_back(text.substr(from, to - from));
    if (to == std::string_view::npos) {
      return parts;
    }
    from = to + 1;
  }
}

// Splits on spaces outside parentheses
inline std::vector<std::string> words(std::string_view text) {
  std::vector<std::string> parts;
  std::string part;
  int depth = 0;
  for (const char c : text) {
    depth += c == '(' || c == '[' ? 1 : c == ')' || c == ']' ? -1 : 0;
    if (depth == 0 && std::isspace(static_cast<unsigned char>(c))) {
      if (!part.empty()) {
        parts.push_back(part);
        part.clear();
      }
    } else {
      part += c;
    }
  }
  if (!part.empty()) {
    parts.push_back(part);
  }
  return parts;
}

// The value of "name": in a flat JSON object: a number or a string
inline std::string jsonValue(const std::string& line, const char* name) {
  const std::string key = "\"" + std::string(name) + "\":";
  std::size_t at = line.find(key);
  if (at == std::string::npos) {
    return "";
  }
  at += key.size();
  while (at < line.size() && line[at] == ' ') {
    at++;
  }
  std::string out;
  if (at >= line.size() || line[at] != '"') {
    while (at < line.size() && line[at] != ',' && line[at] != '}') {
      out += line[at++];
    }
    return out;
  }
  for (at++; at < line.size() && line[at] != '"'; at++) {
    if (line[at] != '\\') {
      out += line[at];
      continue;
    }
    const char c = line[++at];
    if (c == 'u') {
      const long code =
          std::strtol(line.substr(at + 1, 4).c_str(), nullptr, 16);
      at += 4;
      if (code < 0x80) {
        out += static_cast<char>(code);
      } else if (code < 0x800) {
        out += static_cast<char>(0xC0 | (code >> 6));
        out += static_cast<char>(0x80 | (code & 0x3F));
      } else {
        out += static_cast<char>(0xE0 | (code >> 12));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
      }
    } else {
      out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
    }
  }
  return out;
}

inline std::optional<std::string> attribute(
    std::string_view tag,
    std::string_view name) {
  std::size_t from = 0;
  for (;;) {
    const std::size_t at = tag.find(name, from);
    if (at == std::string_view::npos) {
      return std::nullopt;
    }
    from = at + name.size();
    if ((at != 0 && !std::isspace(static_cast<unsigned char>(tag[at - 1]))) ||
        from >= tag.size() || tag[from] != '=') {
      continue;
    }
    std::string_view value = tag.substr(from + 1);
    if (!value.empty() && (value[0] == '"' || value[0] == '\'')) {
      const char quote = value[0];
      value.remove_prefix(1);
      return std::string(value.substr(0, value.find(quote)));
    }
    return std::string(value.substr(0, value.find(' ')));
  }
}

inline std::string percentDecode(std::string_view encoded) {
  std::string decoded;
  for (std::size_t i = 0; i < encoded.size(); i++) {
    if (encoded[i] == '%' && i + 2 < encoded.size()) {
      const std::string hex(encoded.substr(i + 1, 2));
      decoded += static_cast<char>(std::strtol(hex.c_str(), nullptr, 16));
      i += 2;
    } else {
      decoded += encoded[i];
    }
  }
  return decoded;
}

inline Measure parseMeasure(const std::string& text) {
  Measure measure;
  if (text.rfind("words:", 0) == 0) {
    measure.words = std::atoi(text.c_str() + 6);
    return measure;
  }
  if (text.rfind("intrinsic:", 0) == 0) {
    measure.kind = Measure::Kind::Intrinsic;
    measure.text = percentDecode(text.substr(10));
    return measure;
  }
  if (text.rfind("chars:", 0) == 0) {
    measure.kind = Measure::Kind::Chars;
    measure.words = std::atoi(text.c_str() + 6);
    return measure;
  }
  const auto fields = split(text, ':');
  if (fields[0] == "image") {
    measure.kind = Measure::Kind::Image;
    measure.widths = {std::strtof(fields.at(1).c_str(), nullptr)};
    measure.line = std::strtof(fields.at(2).c_str(), nullptr);
    return measure;
  }
  if (fields[0] == "text") {
    measure.kind = Measure::Kind::Text;
    measure.line = std::strtof(fields.at(1).c_str(), nullptr);
    measure.ascent = std::strtof(fields.at(2).c_str(), nullptr);
    measure.spaces.push_back(0);
    const auto runs = split(fields.at(3), ',');
    for (std::size_t i = 0; i < runs.size(); i++) {
      (i % 2 == 0 ? measure.widths : measure.spaces)
          .push_back(
              runs[i] == "/" ? -1 : std::strtof(runs[i].c_str(), nullptr));
    }
    return measure;
  }
  measure.kind = Measure::Kind::Ahem;
  measure.size = std::strtof(fields.at(1).c_str(), nullptr);
  measure.line = std::strtof(fields.at(2).c_str(), nullptr);
  const std::string decoded = percentDecode(fields.at(3));
  // Characters between zero width spaces (E2 80 8B)
  int length = 0;
  for (std::size_t i = 0; i < decoded.size(); i++) {
    if (decoded.compare(i, 3, "\xE2\x80\x8B") == 0) {
      measure.segments.push_back(length);
      length = 0;
      i += 2;
    } else if ((static_cast<unsigned char>(decoded[i]) & 0xC0) != 0x80) {
      length++;
    }
  }
  measure.segments.push_back(length);
  return measure;
}

inline void parseHtml(const std::string& html, Case& tree) {
  std::vector<std::size_t> open;
  for (std::size_t at = html.find('<'); at != std::string::npos;
       at = html.find('<', at + 1)) {
    const std::string_view tag =
        std::string_view(html).substr(at + 1, html.find('>', at) - at - 1);
    if (tag.rfind("/span", 0) == 0) {
      continue;
    }
    if (tag == "/i") {
      continue;
    }
    if (tag.rfind("i ", 0) == 0) {
      auto& measure = tree.elements[open.back()].measure;
      if (!measure) {
        measure = Measure{};
        measure->kind = Measure::Kind::Blocks;
      }
      const std::string style = attribute(tag, "style").value_or("");
      const std::size_t at = style.rfind("width:");
      if (at == std::string::npos || ++measure->words > 2) {
        unsupported("inline blocks");
      }
      const float width = std::strtof(style.c_str() + at + 6, nullptr);
      measure->full += width;
      measure->longest = std::max(measure->longest, width);
      continue;
    }
    if (tag.rfind('/', 0) == 0) {
      open.pop_back();
      continue;
    }
    if (tag.rfind("span", 0) == 0) {
      auto& measure = tree.elements[open.back()].measure;
      if (!measure) {
        measure = Measure{};
      }
      measure->words++;
      continue;
    }
    Element element;
    const auto kind = attribute(tag, "class");
    element.kind = kind == "n" ? Kind::Node
        : kind == "m"          ? Kind::Contents
                               : Kind::Helper;
    if (attribute(tag, "data-round") == "1") {
      tree.round = true;
    }
    if (attribute(tag, "data-experiments").value_or("").find("WebFlexBasis") !=
        std::string::npos) {
      tree.webFlexBasis = true;
    }
    if (const auto page = attribute(tag, "data-page")) {
      tree.page = *page == "owner" ? Case::Page::Owner : Case::Page::Viewport;
    }
    element.mid = attribute(tag, "data-mid") == "1";
    if (const auto index = attribute(tag, "data-i");
        index && element.kind == Kind::Node) {
      element.index = std::atoi(index->c_str());
    }
    if (const auto style = attribute(tag, "style")) {
      for (const auto& declaration : split(*style, ';')) {
        const std::size_t colon = declaration.find(':');
        if (colon != std::string::npos) {
          element.css.emplace_back(
              trim(std::string_view(declaration).substr(0, colon)),
              trim(std::string_view(declaration).substr(colon + 1)));
        }
      }
    }
    if (const auto measure = attribute(tag, "data-measure")) {
      element.measure = parseMeasure(*measure);
    }
    const std::size_t me = tree.elements.size();
    tree.elements.push_back(std::move(element));
    if (!open.empty()) {
      tree.elements[open.back()].children.push_back(me);
    }
    open.push_back(me);
  }
}

inline bool parseLine(const std::string& line, Case& tree) {
  if (trim(line).empty()) {
    return false;
  }
  std::string width;
  std::string height;
  std::string html;
  if (line[0] == '{') {
    tree.id = jsonValue(line, "seed");
    if (tree.id.empty()) {
      tree.id = jsonValue(line, "id");
    }
    width = jsonValue(line, "vw");
    height = jsonValue(line, "vh");
    html = jsonValue(line, "html");
  } else {
    const auto fields = split(line, '\t');
    tree.id = fields.at(0);
    width = fields.at(1);
    height = fields.at(2);
    html = fields.at(3);
  }
  const auto available = [](const std::string& text) {
    if (text.empty() || text == "max") {
      return YGUndefined;
    }
    if (text == "min") {
      unsupported("available:min-content");
    }
    return std::strtof(text.c_str(), nullptr);
  };
  tree.width = available(width);
  tree.height = available(height);
  parseHtml(html, tree);
  return true;
}

// ---------------------------------------------------------------- measures

inline YGSize wordsSize(const Measure& m, float w, YGMeasureMode mode) {
  const float full = 10.0f * static_cast<float>(m.words);
  const float width = mode == YGMeasureModeExactly ? w
      : mode == YGMeasureModeAtMost && w < full    ? std::max(w, 10.0f)
                                                   : full;
  const int per = std::max(1, static_cast<int>((width + 0.001f) / 10));
  return {width, 10.0f * static_cast<float>((m.words + per - 1) / per)};
}

// The text of the text-grid Chrome set, as its generator measures it: one line,
// or two in less than its width
inline YGSize blocksSize(const Measure& m, float w, YGMeasureMode mode) {
  const float width = mode == YGMeasureModeUndefined ? m.full
      : mode == YGMeasureModeExactly                 ? w
                                                     : std::fmin(m.full, w);
  return {width, width < m.full ? 20.0f : 10.0f};
}

// measureText of Scenarios.cpp: 7 units a character, 18 a line
inline YGSize charsSize(const Measure& m, float width, YGMeasureMode mode) {
  const float natural = static_cast<float>(m.words) * 7.0f;
  if (mode == YGMeasureModeUndefined) {
    return {natural, 18.0f};
  }
  const float available =
      mode == YGMeasureModeExactly ? width : std::min(width, natural);
  const float lines =
      std::max(1.0f, std::ceil(natural / std::max(width, 7.0f)));
  return {available, lines * 18.0f};
}

inline YGSize ahemSize(
    const Measure& m,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  float longest = 0;
  float all = 0;
  for (const int segment : m.segments) {
    longest = std::max(longest, static_cast<float>(segment) * m.size);
    all += static_cast<float>(segment) * m.size;
  }
  const float inlineSize = m.vertical ? height : width;
  const YGMeasureMode inlineMode = m.vertical ? heightMode : widthMode;
  float inlineResult = inlineMode == YGMeasureModeExactly ? inlineSize
      : inlineMode == YGMeasureModeAtMost ? std::min(inlineSize, all)
                                          : all;
  inlineResult = std::max(inlineResult, longest);
  const int perLine = static_cast<int>(std::floor(inlineResult / m.size));
  int lines = 1;
  int used = 0;
  for (const int segment : m.segments) {
    if (used + segment > perLine) {
      if (used > 0) {
        lines++;
      }
      used = segment;
    } else {
      used += segment;
    }
  }
  float block = static_cast<float>(lines) * m.line;
  const YGMeasureMode blockMode = m.vertical ? widthMode : heightMode;
  if (blockMode == YGMeasureModeExactly) {
    block = m.vertical ? width : height;
  }
  return m.vertical ? YGSize{block, inlineResult} : YGSize{inlineResult, block};
}

// Greedy lines, as `white-space: normal` breaks them. Chrome's widths are
// multiples of 1/64, so a word fits that is over by less than that
inline YGSize textSize(const Measure& m, float width, YGMeasureMode widthMode) {
  constexpr float kUnit = 1.0f / 64;
  float longest = 0;
  float all = 0;
  float line = 0;
  for (std::size_t i = 0; i < m.widths.size(); i++) {
    longest = std::max(longest, m.widths[i]);
    line = m.spaces[i] < 0 || i == 0 ? m.widths[i]
                                     : line + m.spaces[i] + m.widths[i];
    all = std::max(all, line);
  }
  const float result = widthMode == YGMeasureModeExactly ? width
      : widthMode == YGMeasureModeAtMost
      ? std::max(std::min(width, all), longest)
      : all;
  float lines = 1;
  float used = m.widths[0];
  for (std::size_t i = 1; i < m.widths.size(); i++) {
    const float next = used + m.spaces[i] + m.widths[i];
    if (m.spaces[i] < 0 || next > result + kUnit) {
      lines++;
      used = m.widths[i];
    } else {
      used = next;
    }
  }
  return {result, lines * m.line};
}

// IntrinsicSizeMeasure and calculateHeight of tests/util/TestUtil.cpp
inline float intrinsicHeight(const std::string& text, float width) {
  if (static_cast<float>(text.size()) * 10 <= width) {
    return 10;
  }
  float lines = 1;
  float used = 0;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t space = std::min(text.find(' ', at), text.size());
    const float length = static_cast<float>(space - at) * 10;
    at = space + 1;
    if (length > width) {
      lines += used > 0 ? 2 : 1;
      used = 0;
    } else if (used + length <= width) {
      used += length + 10;
    } else {
      lines++;
      used = length + 10;
    }
  }
  return 10 * (used == 0 ? lines - 1 : lines);
}

inline YGSize intrinsicSize(
    YGNodeConstRef node,
    const Measure& m,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const float full = static_cast<float>(m.text.size()) * 10;
  const float measured = widthMode == YGMeasureModeExactly ? width
      : widthMode == YGMeasureModeAtMost ? std::min(full, width)
                                         : full;
  if (heightMode == YGMeasureModeExactly) {
    return {measured, height};
  }
  float longest = 0;
  for (const auto& word : split(m.text, ' ')) {
    longest = std::max(longest, static_cast<float>(word.size()) * 10);
  }
  const float lines = intrinsicHeight(
      m.text,
      YGNodeStyleGetFlexDirection(node) == YGFlexDirectionColumn
          ? measured
          : std::max(longest, measured));
  return {
      measured,
      heightMode == YGMeasureModeAtMost ? std::min(lines, height) : lines};
}

inline YGSize measureLeaf(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const auto& measure = *static_cast<const Measure*>(YGNodeGetContext(node));
  switch (measure.kind) {
    case Measure::Kind::Words:
      return wordsSize(measure, width, widthMode);
    case Measure::Kind::Chars:
      return charsSize(measure, width, widthMode);
    case Measure::Kind::Blocks:
      return blocksSize(measure, width, widthMode);
    case Measure::Kind::Intrinsic:
      return intrinsicSize(node, measure, width, widthMode, height, heightMode);
    case Measure::Kind::Image: {
      // Its natural size, or its ratio against a side that is given
      const float ratio = measure.widths[0] / measure.line;
      const bool w = widthMode == YGMeasureModeExactly;
      const bool h = heightMode == YGMeasureModeExactly;
      return {
          w ? width
              : h ? height * ratio
                  : measure.widths[0],
          h ? height
              : w ? width / ratio
                  : measure.line};
    }
    case Measure::Kind::Text: {
      const YGSize size = textSize(measure, width, widthMode);
      return {
          size.width,
          heightMode == YGMeasureModeExactly ? height : size.height};
    }
    case Measure::Kind::Ahem:
      break;
  }
  return ahemSize(measure, width, widthMode, height, heightMode);
}

// Ahem has an ascent of 0.8 em, in the middle of its line
inline float baselineLeaf(YGNodeConstRef node, float, float) {
  const auto& m = *static_cast<const Measure*>(YGNodeGetContext(node));
  return YGNodeLayoutGetPadding(node, YGEdgeTop) +
      YGNodeLayoutGetBorder(node, YGEdgeTop) +
      (m.kind == Measure::Kind::Text ? m.ascent
                                     : (m.line - m.size) / 2 + 0.8f * m.size);
}

// ------------------------------------------------------------------ styles

inline float number(const std::string& property, std::string_view text) {
  const std::string copy(text);
  char* end = nullptr;
  const float value = std::strtof(copy.c_str(), &end);
  if (copy.empty() || end != copy.c_str() + copy.size()) {
    unsupported(property + ":" + copy);
  }
  return value;
}

struct Length {
  enum class Unit { Points, Percent, Auto, MaxContent, FitContent, Stretch };
  Unit unit = Unit::Auto;
  float value = 0;
};

inline Length length(const std::string& property, const std::string& text) {
  using U = Length::Unit;
  if (text == "auto" || text == "none" || text == "normal") {
    return {text == "normal" ? U::Points : U::Auto, 0};
  }
  if (text == "max-content") {
    return {U::MaxContent, 0};
  }
  if (text == "fit-content") {
    return {U::FitContent, 0};
  }
  if (text == "stretch") {
    return {U::Stretch, 0};
  }
  if (text == "0") {
    return {U::Points, 0};
  }
  if (text.size() > 2 && text.compare(text.size() - 2, 2, "px") == 0) {
    return {U::Points, number(property, {text.data(), text.size() - 2})};
  }
  if (text.size() > 1 && text.back() == '%') {
    return {U::Percent, number(property, {text.data(), text.size() - 1})};
  }
  unsupported(property + ":" + text);
}

struct SizeSetters {
  void (*points)(YGNodeRef, float);
  void (*percent)(YGNodeRef, float);
  void (*automatic)(YGNodeRef);
  void (*maxContent)(YGNodeRef);
  void (*fitContent)(YGNodeRef);
  void (*stretch)(YGNodeRef);
};

inline void setSize(
    YGNodeRef node,
    const SizeSetters& set,
    const Length& l,
    const std::string& property) {
  switch (l.unit) {
    case Length::Unit::Points:
      set.points(node, l.value);
      return;
    case Length::Unit::Percent:
      set.percent(node, l.value);
      return;
    case Length::Unit::Auto:
      if (set.automatic != nullptr) {
        set.automatic(node);
      }
      return;
    case Length::Unit::MaxContent:
      set.maxContent(node);
      return;
    case Length::Unit::FitContent:
      set.fitContent(node);
      return;
    case Length::Unit::Stretch:
      set.stretch(node);
      return;
  }
  unsupported(property);
}

inline YGAlign align(const std::string& property, const std::string& text) {
  if (text == "auto") {
    return YGAlignAuto;
  }
  if (text == "normal" || text == "stretch") {
    return YGAlignStretch;
  }
  if (text == "flex-start") {
    return YGAlignFlexStart;
  }
  if (text == "flex-end") {
    return YGAlignFlexEnd;
  }
  if (text == "start") {
    return YGAlignStart;
  }
  if (text == "end") {
    return YGAlignEnd;
  }
  if (text == "center") {
    return YGAlignCenter;
  }
  if (text == "baseline" || text == "first baseline") {
    return YGAlignBaseline;
  }
  if (text == "space-between") {
    return YGAlignSpaceBetween;
  }
  if (text == "space-around") {
    return YGAlignSpaceAround;
  }
  if (text == "space-evenly") {
    return YGAlignSpaceEvenly;
  }
  unsupported(property + ":" + text);
}

inline YGJustify justify(const std::string& property, const std::string& text) {
  if (text == "auto" || (text == "normal" && property == "justify-content")) {
    return YGJustifyAuto;
  }
  if (text == "normal" || text == "stretch" || text == "legacy") {
    return YGJustifyStretch;
  }
  if (text == "flex-start") {
    return YGJustifyFlexStart;
  }
  if (text == "flex-end") {
    return YGJustifyFlexEnd;
  }
  if (text == "start") {
    return YGJustifyStart;
  }
  if (text == "end") {
    return YGJustifyEnd;
  }
  if (text == "center") {
    return YGJustifyCenter;
  }
  if (text == "space-between") {
    return YGJustifySpaceBetween;
  }
  if (text == "space-around") {
    return YGJustifySpaceAround;
  }
  if (text == "space-evenly") {
    return YGJustifySpaceEvenly;
  }
  unsupported(property + ":" + text);
}

// One track: a length, fr, auto, max-content or fit-content(length)
inline std::pair<YGGridTrackType, float> track(
    const std::string& property,
    const std::string& text) {
  if (text == "auto") {
    return {YGGridTrackTypeAuto, 0.0f};
  }
  if (text == "max-content") {
    return {YGGridTrackTypeMaxContent, 0.0f};
  }
  if (text.size() > 2 && text.compare(text.size() - 2, 2, "fr") == 0) {
    return {
        YGGridTrackTypeFr, number(property, {text.data(), text.size() - 2})};
  }
  if (text.rfind("fit-content(", 0) == 0) {
    const Length l = length(property, text.substr(12, text.size() - 13));
    if (l.unit != Length::Unit::Points) {
      unsupported(property + ":" + text);
    }
    return {YGGridTrackTypeFitContent, l.value};
  }
  const Length l = length(property, text);
  if (l.unit == Length::Unit::Points) {
    return {YGGridTrackTypePoints, l.value};
  }
  if (l.unit == Length::Unit::Percent) {
    return {YGGridTrackTypePercent, l.value};
  }
  unsupported(property + ":" + text);
}

struct TrackSetters {
  void (*count)(YGNodeRef, std::size_t);
  void (*set)(YGNodeRef, std::size_t, YGGridTrackType, float);
  void (*minmax)(
      YGNodeRef,
      std::size_t,
      YGGridTrackType,
      float,
      YGGridTrackType,
      float);
  void (*repeat)(YGNodeRef, YGGridAutoRepeat, std::size_t, std::size_t);
};

inline void setTracks(
    YGNodeRef node,
    const TrackSetters& to,
    const std::string& property,
    const std::string& text) {
  std::vector<std::string> tracks;
  YGGridAutoRepeat autoRepeat = YGGridAutoRepeatNone;
  std::size_t repeatStart = 0;
  std::size_t repeatCount = 0;
  if (text != "none") {
    for (const auto& part : words(text)) {
      if (part.rfind("repeat(", 0) == 0) {
        const std::string inside = part.substr(7, part.size() - 8);
        const std::size_t comma = inside.find(',');
        const std::string times(
            trim(std::string_view(inside).substr(0, comma)));
        const auto repeated =
            words(trim(std::string_view(inside).substr(comma + 1)));
        if (times == "auto-fill" || times == "auto-fit") {
          if (to.repeat == nullptr || autoRepeat != YGGridAutoRepeatNone) {
            unsupported(property + ":" + times);
          }
          autoRepeat = times == "auto-fill" ? YGGridAutoRepeatAutoFill
                                            : YGGridAutoRepeatAutoFit;
          repeatStart = tracks.size();
          repeatCount = repeated.size();
          tracks.insert(tracks.end(), repeated.begin(), repeated.end());
        } else {
          for (int i = 0; i < std::atoi(times.c_str()); i++) {
            tracks.insert(tracks.end(), repeated.begin(), repeated.end());
          }
        }
      } else {
        tracks.push_back(part);
      }
    }
  }
  to.count(node, tracks.size());
  for (std::size_t i = 0; i < tracks.size(); i++) {
    const std::string& t = tracks[i];
    if (t[0] == '[') {
      unsupported("grid-line-names");
    }
    if (t.rfind("minmax(", 0) == 0) {
      const std::string inside = t.substr(7, t.size() - 8);
      const std::size_t comma = inside.find(',');
      const auto low = track(
          property,
          std::string(trim(std::string_view(inside).substr(0, comma))));
      const auto high = track(
          property,
          std::string(trim(std::string_view(inside).substr(comma + 1))));
      to.minmax(node, i, low.first, low.second, high.first, high.second);
    } else {
      const auto one = track(property, t);
      to.set(node, i, one.first, one.second);
    }
  }
  if (autoRepeat != YGGridAutoRepeatNone) {
    to.repeat(node, autoRepeat, repeatStart, repeatCount);
  }
}

struct LineSetters {
  void (*line)(YGNodeRef, int);
  void (*span)(YGNodeRef, int);
  void (*automatic)(YGNodeRef);
};

inline void setLine(
    YGNodeRef node,
    const LineSetters& to,
    const std::string& property,
    const std::string& text) {
  const auto parts = words(text);
  if (text == "auto") {
    to.automatic(node);
  } else if (parts.size() == 2 && parts[0] == "span") {
    to.span(node, static_cast<int>(number(property, parts[1])));
  } else if (parts.size() == 1) {
    to.line(node, static_cast<int>(number(property, parts[0])));
  } else {
    unsupported(property + ":" + text);
  }
}

inline void setAreas(YGNodeRef node, const std::string& text) {
  if (text == "none") {
    return;
  }
  std::vector<std::vector<std::string>> rows;
  const auto quoted =
      split(text, text.find('"') != std::string::npos ? '"' : '\'');
  for (std::size_t i = 1; i < quoted.size(); i += 2) {
    rows.push_back(words(quoted[i]));
  }
  struct Area {
    std::string name;
    int rowStart, rowEnd, columnStart, columnEnd;
  };
  std::vector<Area> areas;
  for (std::size_t r = 0; r < rows.size(); r++) {
    if (rows[r].size() != rows[0].size()) {
      unsupported("grid-template-areas:" + text);
    }
    for (std::size_t c = 0; c < rows[r].size(); c++) {
      const std::string& name = rows[r][c];
      if (name.find_first_not_of('.') == std::string::npos) {
        continue;
      }
      const int row = static_cast<int>(r) + 1;
      const int column = static_cast<int>(c) + 1;
      auto found = std::find_if(areas.begin(), areas.end(), [&](const Area& a) {
        return a.name == name;
      });
      if (found == areas.end()) {
        areas.push_back({name, row, row + 1, column, column + 1});
      } else {
        found->rowEnd = std::max(found->rowEnd, row + 1);
        found->columnEnd = std::max(found->columnEnd, column + 1);
      }
    }
  }
  YGNodeStyleSetGridTemplateAreasCount(
      node, rows.size(), rows.empty() ? 0 : rows[0].size(), areas.size());
  for (std::size_t i = 0; i < areas.size(); i++) {
    const Area& a = areas[i];
    YGNodeStyleSetGridTemplateArea(
        node,
        i,
        a.name.c_str(),
        a.rowStart,
        a.rowEnd,
        a.columnStart,
        a.columnEnd);
  }
}

// Declarations that change no box of these trees
inline bool paintsOnly(const std::string& p) {
  const auto starts = [&](const char* prefix) {
    return p.rfind(prefix, 0) == 0;
  };
  const auto ends = [&](const char* suffix) {
    const std::size_t n = std::strlen(suffix);
    return p.size() >= n && p.compare(p.size() - n, n, suffix) == 0;
  };
  return p == "color" || p == "z-index" || p == "opacity" ||
      p == "visibility" || p == "vertical-align" || p == "line-height" ||
      starts("background") || starts("outline") || starts("font") ||
      starts("border-image") ||
      (starts("border") && (ends("-color") || ends("-style")));
}

inline YGEdge edge(std::string_view name) {
  return name == "left"        ? YGEdgeLeft
      : name == "right"        ? YGEdgeRight
      : name == "top"          ? YGEdgeTop
      : name == "bottom"       ? YGEdgeBottom
      : name == "inline-start" ? YGEdgeStart
      : name == "inline-end"   ? YGEdgeEnd
                               : YGEdgeAll;
}

inline void setMargin(
    YGNodeRef node,
    YGEdge e,
    const std::string& k,
    const std::string& v) {
  const Length l = length(k, v);
  if (l.unit == Length::Unit::Points) {
    YGNodeStyleSetMargin(node, e, l.value);
  } else if (l.unit == Length::Unit::Percent) {
    YGNodeStyleSetMarginPercent(node, e, l.value);
  } else if (l.unit == Length::Unit::Auto) {
    YGNodeStyleSetMarginAuto(node, e);
  } else {
    unsupported(k + ":" + v);
  }
}

inline void setPadding(
    YGNodeRef node,
    YGEdge e,
    const std::string& k,
    const std::string& v) {
  const Length l = length(k, v);
  if (l.unit == Length::Unit::Points) {
    YGNodeStyleSetPadding(node, e, l.value);
  } else if (l.unit == Length::Unit::Percent) {
    YGNodeStyleSetPaddingPercent(node, e, l.value);
  } else {
    unsupported(k + ":" + v);
  }
}

inline void setBorder(
    YGNodeRef node,
    YGEdge e,
    const std::string& k,
    const std::string& v) {
  const Length l = length(k, v);
  if (l.unit != Length::Unit::Points) {
    unsupported(k + ":" + v);
  }
  YGNodeStyleSetBorder(node, e, l.value);
}

// `1px`, `1px 2px`, up to four, in the order of CSS
inline void forFour(
    const std::string& text,
    void (*set)(YGNodeRef, YGEdge, const std::string&, const std::string&),
    YGNodeRef node,
    const std::string& property) {
  const auto v = words(text);
  const auto at = [&](std::size_t i) { return v[std::min(i, v.size() - 1)]; };
  set(node, YGEdgeTop, property, at(0));
  set(node, YGEdgeRight, property, at(1));
  set(node, YGEdgeBottom, property, v.size() > 2 ? v[2] : at(0));
  set(node, YGEdgeLeft, property, v.size() > 3 ? v[3] : at(1));
}

inline void style(YGNodeRef node, const Element& element) {
  static constexpr SizeSetters width{
      YGNodeStyleSetWidth,
      YGNodeStyleSetWidthPercent,
      YGNodeStyleSetWidthAuto,
      YGNodeStyleSetWidthMaxContent,
      YGNodeStyleSetWidthFitContent,
      YGNodeStyleSetWidthStretch};
  static constexpr SizeSetters height{
      YGNodeStyleSetHeight,
      YGNodeStyleSetHeightPercent,
      YGNodeStyleSetHeightAuto,
      YGNodeStyleSetHeightMaxContent,
      YGNodeStyleSetHeightFitContent,
      YGNodeStyleSetHeightStretch};
  static constexpr SizeSetters minWidth{
      YGNodeStyleSetMinWidth,
      YGNodeStyleSetMinWidthPercent,
      nullptr,
      YGNodeStyleSetMinWidthMaxContent,
      YGNodeStyleSetMinWidthFitContent,
      YGNodeStyleSetMinWidthStretch};
  static constexpr SizeSetters minHeight{
      YGNodeStyleSetMinHeight,
      YGNodeStyleSetMinHeightPercent,
      nullptr,
      YGNodeStyleSetMinHeightMaxContent,
      YGNodeStyleSetMinHeightFitContent,
      YGNodeStyleSetMinHeightStretch};
  static constexpr SizeSetters maxWidth{
      YGNodeStyleSetMaxWidth,
      YGNodeStyleSetMaxWidthPercent,
      nullptr,
      YGNodeStyleSetMaxWidthMaxContent,
      YGNodeStyleSetMaxWidthFitContent,
      YGNodeStyleSetMaxWidthStretch};
  static constexpr SizeSetters maxHeight{
      YGNodeStyleSetMaxHeight,
      YGNodeStyleSetMaxHeightPercent,
      nullptr,
      YGNodeStyleSetMaxHeightMaxContent,
      YGNodeStyleSetMaxHeightFitContent,
      YGNodeStyleSetMaxHeightStretch};
  static constexpr TrackSetters templateColumns{
      YGNodeStyleSetGridTemplateColumnsCount,
      YGNodeStyleSetGridTemplateColumn,
      YGNodeStyleSetGridTemplateColumnMinMax,
      YGNodeStyleSetGridTemplateColumnsAutoRepeat};
  static constexpr TrackSetters templateRows{
      YGNodeStyleSetGridTemplateRowsCount,
      YGNodeStyleSetGridTemplateRow,
      YGNodeStyleSetGridTemplateRowMinMax,
      YGNodeStyleSetGridTemplateRowsAutoRepeat};
  static constexpr TrackSetters autoColumns{
      YGNodeStyleSetGridAutoColumnsCount,
      YGNodeStyleSetGridAutoColumn,
      YGNodeStyleSetGridAutoColumnMinMax,
      nullptr};
  static constexpr TrackSetters autoRows{
      YGNodeStyleSetGridAutoRowsCount,
      YGNodeStyleSetGridAutoRow,
      YGNodeStyleSetGridAutoRowMinMax,
      nullptr};
  static constexpr LineSetters rowStart{
      YGNodeStyleSetGridRowStart,
      YGNodeStyleSetGridRowStartSpan,
      YGNodeStyleSetGridRowStartAuto};
  static constexpr LineSetters rowEnd{
      YGNodeStyleSetGridRowEnd,
      YGNodeStyleSetGridRowEndSpan,
      YGNodeStyleSetGridRowEndAuto};
  static constexpr LineSetters columnStart{
      YGNodeStyleSetGridColumnStart,
      YGNodeStyleSetGridColumnStartSpan,
      YGNodeStyleSetGridColumnStartAuto};
  static constexpr LineSetters columnEnd{
      YGNodeStyleSetGridColumnEnd,
      YGNodeStyleSetGridColumnEndSpan,
      YGNodeStyleSetGridColumnEndAuto};

  // The page's stylesheet, .n { display: flex; box-sizing: border-box;
  // position: relative }, and the initial values of CSS where Yoga's differ
  YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
  YGNodeStyleSetFlexShrink(node, 1);
  YGNodeStyleSetAlignContent(node, YGAlignStretch);
  if (element.kind != Kind::Node) {
    YGNodeStyleSetBoxSizing(node, YGBoxSizingContentBox);
    YGNodeStyleSetPositionType(node, YGPositionTypeStatic);
  }

  bool scrolls = false;
  float scrollbar = 0;
  std::string overflowX = "visible";
  std::string overflowY = "visible";
  bool block = element.kind == Kind::Helper;
  for (const auto& [k, v] : element.css) {
    if (k == "direction") {
      YGNodeStyleSetDirection(
          node, v == "rtl" ? YGDirectionRTL : YGDirectionLTR);
    } else if (k == "display") {
      block = v == "block";
      if (v == "flex") {
        YGNodeStyleSetDisplay(node, YGDisplayFlex);
      } else if (v == "grid") {
        YGNodeStyleSetDisplay(node, YGDisplayGrid);
      } else if (v == "none") {
        YGNodeStyleSetDisplay(node, YGDisplayNone);
      } else if (v == "contents") {
        YGNodeStyleSetDisplay(node, YGDisplayContents);
      } else if (v == "grid-lanes") {
        YGNodeStyleSetDisplay(node, YGDisplayGridLanes);
      } else if (v != "block") {
        unsupported("display:" + v);
      }
    } else if (k == "position") {
      if (v != "relative" && v != "static" && v != "absolute") {
        unsupported("position:" + v);
      }
      YGNodeStyleSetPositionType(
          node,
          v == "relative"     ? YGPositionTypeRelative
              : v == "static" ? YGPositionTypeStatic
                              : YGPositionTypeAbsolute);
    } else if (k == "box-sizing") {
      YGNodeStyleSetBoxSizing(
          node,
          v == "content-box" ? YGBoxSizingContentBox : YGBoxSizingBorderBox);
    } else if (k == "width") {
      setSize(node, width, length(k, v), k);
    } else if (k == "height") {
      setSize(node, height, length(k, v), k);
    } else if (k == "min-width") {
      setSize(node, minWidth, length(k, v), k);
    } else if (k == "min-height") {
      setSize(node, minHeight, length(k, v), k);
    } else if (k == "max-width") {
      setSize(node, maxWidth, length(k, v), k);
    } else if (k == "max-height") {
      setSize(node, maxHeight, length(k, v), k);
    } else if (k == "flex-basis") {
      const Length l = length(k, v);
      if (l.unit == Length::Unit::Points) {
        YGNodeStyleSetFlexBasis(node, l.value);
      } else if (l.unit == Length::Unit::Percent) {
        YGNodeStyleSetFlexBasisPercent(node, l.value);
      } else if (l.unit == Length::Unit::Auto) {
        YGNodeStyleSetFlexBasisAuto(node);
      } else if (l.unit == Length::Unit::MaxContent) {
        YGNodeStyleSetFlexBasisMaxContent(node);
      } else if (l.unit == Length::Unit::FitContent) {
        YGNodeStyleSetFlexBasisFitContent(node);
      } else {
        YGNodeStyleSetFlexBasisStretch(node);
      }
    } else if (k == "flex-grow") {
      YGNodeStyleSetFlexGrow(node, number(k, v));
    } else if (k == "flex-shrink") {
      YGNodeStyleSetFlexShrink(node, number(k, v));
    } else if (k == "flex") {
      const auto parts = words(v);
      float grow = 0;
      float shrink = 0;
      Length basis{Length::Unit::Auto, 0};
      if (v == "auto") {
        grow = shrink = 1;
      } else if (parts.size() == 3) {
        grow = number(k, parts[0]);
        shrink = number(k, parts[1]);
        basis = length(k, parts[2]);
      } else if (parts.size() == 1 && v != "none") {
        grow = number(k, parts[0]);
        shrink = 1;
        basis = {Length::Unit::Percent, 0};
      } else if (v != "none") {
        unsupported(k + ":" + v);
      }
      YGNodeStyleSetFlexGrow(node, grow);
      YGNodeStyleSetFlexShrink(node, shrink);
      if (basis.unit == Length::Unit::Points) {
        YGNodeStyleSetFlexBasis(node, basis.value);
      } else if (basis.unit == Length::Unit::Percent) {
        YGNodeStyleSetFlexBasisPercent(node, basis.value);
      } else {
        YGNodeStyleSetFlexBasisAuto(node);
      }
    } else if (k == "flex-direction") {
      YGNodeStyleSetFlexDirection(
          node,
          v == "row"               ? YGFlexDirectionRow
              : v == "column"      ? YGFlexDirectionColumn
              : v == "row-reverse" ? YGFlexDirectionRowReverse
                                   : YGFlexDirectionColumnReverse);
    } else if (k == "flex-wrap") {
      if (v != "nowrap" && v != "wrap" && v != "wrap-reverse") {
        unsupported("flex-wrap:" + v);
      }
      YGNodeStyleSetFlexWrap(
          node,
          v == "wrap"         ? YGWrapWrap
              : v == "nowrap" ? YGWrapNoWrap
                              : YGWrapWrapReverse);
    } else if (k == "align-items") {
      YGNodeStyleSetAlignItems(node, align(k, v));
    } else if (k == "align-self") {
      YGNodeStyleSetAlignSelf(node, align(k, v));
    } else if (k == "align-content") {
      YGNodeStyleSetAlignContent(node, align(k, v));
    } else if (k == "justify-content") {
      YGNodeStyleSetJustifyContent(node, justify(k, v));
    } else if (k == "justify-items") {
      YGNodeStyleSetJustifyItems(node, justify(k, v));
    } else if (k == "justify-self") {
      YGNodeStyleSetJustifySelf(node, justify(k, v));
    } else if (k == "order") {
      YGNodeStyleSetOrder(node, static_cast<int>(number(k, v)));
    } else if (k == "margin") {
      forFour(v, setMargin, node, k);
    } else if (k.rfind("margin-", 0) == 0 && edge(k.substr(7)) != YGEdgeAll) {
      setMargin(node, edge(k.substr(7)), k, v);
    } else if (k == "padding") {
      forFour(v, setPadding, node, k);
    } else if (k.rfind("padding-", 0) == 0 && edge(k.substr(8)) != YGEdgeAll) {
      setPadding(node, edge(k.substr(8)), k, v);
    } else if (
        k == "border" && (v.rfind("0 ", 0) == 0 || v.rfind("0px ", 0) == 0)) {
      // Only ever `0 solid`: the widths follow
    } else if (k == "border-width") {
      forFour(v, setBorder, node, k);
    } else if (
        k.rfind("border-", 0) == 0 && k.size() > 13 &&
        k.compare(k.size() - 6, 6, "-width") == 0) {
      setBorder(node, edge(k.substr(7, k.size() - 13)), k, v);
    } else if (k == "gap" || k == "row-gap" || k == "column-gap") {
      const auto parts = words(v);
      const auto set = [&](YGGutter gutter, const std::string& text) {
        const Length l = length(k, text);
        if (l.unit == Length::Unit::Points) {
          YGNodeStyleSetGap(node, gutter, l.value);
        } else if (l.unit == Length::Unit::Percent) {
          YGNodeStyleSetGapPercent(node, gutter, l.value);
        } else {
          unsupported(k + ":" + v);
        }
      };
      if (k != "column-gap") {
        set(YGGutterRow, parts[0]);
      }
      if (k != "row-gap") {
        set(YGGutterColumn, parts.back());
      }
    } else if (k == "aspect-ratio") {
      std::string_view text = v;
      if (text.rfind("auto", 0) == 0) {
        text = trim(text.substr(4));
      }
      if (!text.empty()) {
        const std::size_t slash = text.find('/');
        YGNodeStyleSetAspectRatio(
            node,
            slash == std::string_view::npos
                ? number(k, text)
                : number(k, trim(text.substr(0, slash))) /
                    number(k, trim(text.substr(slash + 1))));
      }
    } else if (k == "overflow") {
      const auto parts = words(v);
      overflowX = parts[0];
      overflowY = parts.back();
    } else if (k == "overflow-x") {
      overflowX = v;
    } else if (k == "overflow-y") {
      overflowY = v;
    } else if (k == "scrollbar-width") {
      scrollbar = v == "none" ? 0 : number(k, v);
    } else if (k == "left" || k == "right" || k == "top" || k == "bottom") {
      const Length l = length(k, v);
      if (l.unit == Length::Unit::Points) {
        YGNodeStyleSetPosition(node, edge(k), l.value);
      } else if (l.unit == Length::Unit::Percent) {
        YGNodeStyleSetPositionPercent(node, edge(k), l.value);
      } else if (l.unit == Length::Unit::Auto) {
        YGNodeStyleSetPositionAuto(node, edge(k));
      } else {
        unsupported(k + ":" + v);
      }
    } else if (k == "grid-template-columns") {
      setTracks(node, templateColumns, k, v);
    } else if (k == "grid-template-rows") {
      setTracks(node, templateRows, k, v);
    } else if (k == "grid-auto-columns") {
      setTracks(node, autoColumns, k, v);
    } else if (k == "grid-auto-rows") {
      setTracks(node, autoRows, k, v);
    } else if (k == "grid-auto-flow") {
      const bool column = v.find("column") != std::string::npos;
      const bool dense = v.find("dense") != std::string::npos;
      YGNodeStyleSetGridAutoFlow(
          node,
          column ? (dense ? YGGridAutoFlowColumnDense : YGGridAutoFlowColumn)
                 : (dense ? YGGridAutoFlowRowDense : YGGridAutoFlowRow));
    } else if (k == "grid-row-start") {
      setLine(node, rowStart, k, v);
    } else if (k == "grid-row-end") {
      setLine(node, rowEnd, k, v);
    } else if (k == "grid-column-start") {
      setLine(node, columnStart, k, v);
    } else if (k == "grid-column-end") {
      setLine(node, columnEnd, k, v);
    } else if (k == "grid-row" || k == "grid-column") {
      const auto parts = split(v, '/');
      const bool row = k == "grid-row";
      setLine(
          node, row ? rowStart : columnStart, k, std::string(trim(parts[0])));
      if (parts.size() > 1) {
        setLine(node, row ? rowEnd : columnEnd, k, std::string(trim(parts[1])));
      }
    } else if (k == "grid-template-areas") {
      setAreas(node, v);
    } else if (k == "grid-area") {
      YGNodeStyleSetGridArea(node, v.c_str());
    } else if (k == "writing-mode" && element.measure) {
      // A property of the measured text
    } else if (k == "writing-mode" && v == "horizontal-tb") {
    } else if (!paintsOnly(k)) {
      unsupported(k);
    }
  }

  if (block && !element.children.empty()) {
    unsupported("display:block");
  }
  const auto overflow = [&](const std::string& text) {
    if (text == "visible") {
      return YGOverflowVisible;
    }
    if (text == "hidden") {
      return YGOverflowHidden;
    }
    if (text == "clip") {
      return YGOverflowClip;
    }
    if (text == "scroll" || text == "auto") {
      scrolls = true;
      return YGOverflowScroll;
    }
    unsupported("overflow:" + text);
  };
  const YGOverflow x = overflow(overflowX);
  if (x != overflow(overflowY)) {
    unsupported("overflow-per-axis");
  }
  if (scrolls && scrollbar != 0) {
    unsupported("scrollbar-width");
  }
  YGNodeStyleSetOverflow(node, x);
}

// ------------------------------------------------------------------- trees

struct Config {
  YGConfigRef yoga;
  // Errata -1 is that of a new configuration. A point scale of 0 turns
  // rounding off
  explicit Config(long errata, float pointScale = 0) : yoga(YGConfigNew()) {
    if (errata >= 0) {
      YGConfigSetErrata(yoga, static_cast<YGErrata>(errata));
    }
    YGConfigSetPointScaleFactor(yoga, pointScale);
    YGConfigSetExperimentalFeatureEnabled(
        yoga, YGExperimentalFeatureGridLanes, true);
  }
  ~Config() {
    YGConfigFree(yoga);
  }
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;
};

struct Freed {
  void operator()(YGNodeRef node) const {
    YGNodeFreeRecursive(node);
  }
};

struct Built {
  // Every node of the tree, by element
  std::vector<YGNodeRef> nodes;
  // The root that is laid out: the root element, or its viewport
  std::unique_ptr<YGNode, Freed> root;
};

inline YGNodeRef build(
    Case& tree,
    const Config& config,
    std::vector<YGNodeRef>& nodes,
    std::size_t element) {
  Element& e = tree.elements[element];
  YGNodeRef node = YGNodeNewWithConfig(config.yoga);
  nodes[element] = node;
  try {
    style(node, e);
    for (const std::size_t child : e.children) {
      YGNodeInsertChild(
          node, build(tree, config, nodes, child), YGNodeGetChildCount(node));
    }
  } catch (...) {
    YGNodeFreeRecursive(node);
    throw;
  }
  if (e.measure) {
    for (const auto& [k, v] : e.css) {
      if (k == "writing-mode") {
        e.measure->vertical = v.find("vertical") != std::string::npos;
      }
    }
    YGNodeSetContext(node, &*e.measure);
    YGNodeSetMeasureFunc(node, measureLeaf);
    if ((e.measure->kind == Measure::Kind::Ahem && !e.measure->vertical) ||
        e.measure->kind == Measure::Kind::Text) {
      YGNodeSetBaselineFunc(node, baselineLeaf);
    }
  }
  return node;
}

// Without a page box the root is a child of the viewport of Taffy's fixtures,
// a flex row, when that has a size
inline Built buildCase(Case& tree, const Config& config) {
  Built built;
  built.nodes.assign(tree.elements.size(), nullptr);
  YGConfigSetExperimentalFeatureEnabled(
      config.yoga, YGExperimentalFeatureWebFlexBasis, tree.webFlexBasis);
  YGNodeRef root = build(tree, config, built.nodes, 0);
  if (tree.page == Case::Page::Viewport &&
      (!std::isnan(tree.width) || !std::isnan(tree.height))) {
    YGNodeRef viewport = YGNodeNewWithConfig(config.yoga);
    YGNodeStyleSetFlexDirection(viewport, YGFlexDirectionRow);
    YGNodeStyleSetAlignItems(viewport, YGAlignFlexStart);
    if (!std::isnan(tree.width)) {
      YGNodeStyleSetWidth(viewport, tree.width);
    }
    if (!std::isnan(tree.height)) {
      YGNodeStyleSetHeight(viewport, tree.height);
    }
    YGNodeInsertChild(viewport, root, 0);
    root = viewport;
  }
  built.root.reset(root);
  return built;
}

// The sets' page box has no width of its own, so Chrome gives it the width of
// the root's margin box: what percentages of the root resolve against. Yoga has
// no block box, and gets that width as the owner's when the root states one.
inline float pageWidth(const Case& tree) {
  if (!std::isnan(tree.width)) {
    return tree.width;
  }
  float width = YGUndefined;
  float margins = 0;
  for (const auto& [k, v] : tree.elements[0].css) {
    const bool points = v.size() > 2 && v.compare(v.size() - 2, 2, "px") == 0;
    if (k == "width" && points) {
      width = std::strtof(v.c_str(), nullptr);
    } else if ((k == "margin-left" || k == "margin-right") && points) {
      margins += std::strtof(v.c_str(), nullptr);
    }
  }
  return width + margins;
}

inline void calculate(const Case& tree, const Built& built) {
  YGNodeCalculateLayout(
      built.root.get(),
      tree.page == Case::Page::Owner       ? tree.width
          : tree.page == Case::Page::Block ? pageWidth(tree)
                                           : YGUndefined,
      tree.page == Case::Page::Owner ? tree.height : YGUndefined,
      YGDirectionLTR);
}

// Math.round of JavaScript, which Chrome's answers were rounded with
inline float roundEdge(float v) {
  return std::floor(v + 0.5f);
}

using Boxes = std::vector<std::array<float, 4>>;

inline void read(
    const Case& tree,
    const Built& built,
    std::size_t element,
    std::array<float, 2> parent,
    std::array<float, 2> origin,
    bool fromRoot,
    Boxes& boxes) {
  const Element& e = tree.elements[element];
  const YGNodeConstRef node = built.nodes[element];
  const YGDisplay display = YGNodeStyleGetDisplay(node);
  if (display == YGDisplayNone) {
    return;
  }
  std::array<float, 2> at = parent;
  if (display != YGDisplayContents) {
    at = {
        parent[0] + YGNodeLayoutGetLeft(node),
        parent[1] + YGNodeLayoutGetTop(node)};
    if (e.index >= 0) {
      const std::array<float, 2> from =
          fromRoot ? std::array<float, 2>{0, 0} : origin;
      const float w = YGNodeLayoutGetWidth(node);
      const float h = YGNodeLayoutGetHeight(node);
      auto& box = boxes[static_cast<std::size_t>(e.index)];
      if (tree.round) {
        box = {
            roundEdge(at[0]) - roundEdge(from[0]),
            roundEdge(at[1]) - roundEdge(from[1]),
            roundEdge(at[0] + w) - roundEdge(at[0]),
            roundEdge(at[1] + h) - roundEdge(at[1])};
      } else {
        box = {at[0] - from[0], at[1] - from[1], w, h};
      }
    }
    if (e.kind == Kind::Node) {
      origin = at;
    }
  }
  for (const std::size_t child : e.children) {
    read(tree, built, child, at, origin, fromRoot, boxes);
  }
}

inline Boxes readBoxes(const Case& tree, const Built& built, bool fromRoot) {
  int count = 0;
  for (const Element& e : tree.elements) {
    count = std::max(count, e.index + 1);
  }
  Boxes boxes(static_cast<std::size_t>(count), {0, 0, 0, 0});
  read(tree, built, 0, {0, 0}, {0, 0}, fromRoot, boxes);
  // One row for each node, in the order of data-i: a box of class m has none
  std::vector<bool> answered(boxes.size(), false);
  for (const Element& e : tree.elements) {
    if (e.index >= 0) {
      answered[static_cast<std::size_t>(e.index)] = true;
    }
  }
  std::size_t kept = 0;
  for (std::size_t i = 0; i < boxes.size(); i++) {
    if (answered[i]) {
      boxes[kept++] = boxes[i];
    }
  }
  boxes.resize(kept);
  return boxes;
}

inline Boxes layOut(Case& tree, const Config& config, bool fromRoot) {
  const Built built = buildCase(tree, config);
  calculate(tree, built);
  return readBoxes(tree, built, fromRoot);
}

} // namespace nacar
