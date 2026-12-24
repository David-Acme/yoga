/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Random trees to compare with Chrome. against_upstream.py builds it with each
// engine.
//
//   chrome-trees <set 0-5> <errata, -1 for the default> <count> [html]
//
// Prints one line per seed 1..count: the seed, then left, top, width and
// height of each node. With `html`, prints the seed and the HTML of the tree
// instead, which chrome_answers.py gives to Chrome. The answers it keeps were
// drawn with these trees, so what this program draws must not change.
//
//   0 flex      sizes, flex factors and alignment, minimum sizes of 0
//   1 percent   the same with percentage paddings and margins, and the
//               automatic minimum sizes of CSS
//   2 baseline  items aligned to the baseline in rows, lines, columns and grids
//   3 features  one feature in each group of seeds, see Feature
//   4 content   the same with a root that is as wide as its content
//   5 alignment `start` and `end` in flex containers, in every flex flow and
//               writing direction, with absolute children at their static
//               position

#include <yoga/Yoga.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace {

using Random = std::mt19937;

int pick(Random& random, int n) {
  return static_cast<int>(random() % static_cast<unsigned>(n));
}

std::string number(float value) {
  char text[32];
  std::snprintf(text, sizeof(text), "%g", value);
  return text;
}

struct Node {
  int parent;
  std::string css;
  YGNodeRef yoga;
  bool isLeaf = true;
};

struct Tree {
  std::vector<Node> nodes;
  float availableWidth = YGUndefined;
  float availableHeight = YGUndefined;
};

constexpr const char* kDirections[] = {
    "column",
    "column-reverse",
    "row",
    "row-reverse"};
constexpr YGAlign kAligns[] = {
    YGAlignStretch,
    YGAlignFlexStart,
    YGAlignCenter,
    YGAlignFlexEnd};
constexpr const char* kAlignNames[] = {
    "stretch",
    "flex-start",
    "center",
    "flex-end"};
constexpr const char* kEdges[] = {"left", "top", "right", "bottom"};

// The style of a node below the root
void styleChild(Random& r, YGNodeRef y, std::string& css) {
  if (pick(r, 3) == 0) {
    const float w = static_cast<float>(5 + pick(r, 120));
    YGNodeStyleSetWidth(y, w);
    css += "width:" + number(w) + "px;";
  } else if (pick(r, 6) == 0) {
    const float w = static_cast<float>(10 + pick(r, 90));
    YGNodeStyleSetWidthPercent(y, w);
    css += "width:" + number(w) + "%;";
  }
  if (pick(r, 3) == 0) {
    const float h = static_cast<float>(5 + pick(r, 120));
    YGNodeStyleSetHeight(y, h);
    css += "height:" + number(h) + "px;";
  }
  switch (pick(r, 5)) {
    case 0: {
      const float basis = static_cast<float>(pick(r, 120));
      YGNodeStyleSetFlexBasis(y, basis);
      css += "flex-basis:" + number(basis) + "px;";
      break;
    }
    case 1: {
      const float basis = static_cast<float>(pick(r, 110));
      YGNodeStyleSetFlexBasisPercent(y, basis);
      css += "flex-basis:" + number(basis) + "%;";
      break;
    }
    case 2: {
      const float flex = static_cast<float>(1 + pick(r, 3));
      YGNodeStyleSetFlex(y, flex);
      css += "flex:" + number(flex) + " 1 0%;";
      break;
    }
    default:
      break;
  }
  if (css.find("flex:") == std::string::npos) {
    const float grow = static_cast<float>(pick(r, 3) ? 0 : 1 + pick(r, 2));
    const float shrink = static_cast<float>(pick(r, 2));
    YGNodeStyleSetFlexGrow(y, grow);
    YGNodeStyleSetFlexShrink(y, shrink);
    css += "flex-grow:" + number(grow) + ";flex-shrink:" + number(shrink) + ";";
  }
  if (pick(r, 6) == 0) {
    const float m = static_cast<float>(20 + pick(r, 100));
    YGNodeStyleSetMaxHeight(y, m);
    css += "max-height:" + number(m) + "px;";
  }
  if (pick(r, 8) == 0) {
    const float m = static_cast<float>(20 + pick(r, 100));
    YGNodeStyleSetMaxWidth(y, m);
    css += "max-width:" + number(m) + "px;";
  }
}

void percentages(Random& r, YGNodeRef y, std::string& css, bool isChild) {
  if (pick(r, 3) == 0) {
    const int edge = pick(r, 4);
    const float p = static_cast<float>(5 * (1 + pick(r, 6)));
    YGNodeStyleSetPaddingPercent(y, static_cast<YGEdge>(edge), p);
    css += std::string("padding-") + kEdges[edge] + ":" + number(p) + "%;";
  }
  if (isChild && pick(r, 4) == 0) {
    const int edge = pick(r, 4);
    const float p = static_cast<float>(5 * (1 + pick(r, 6)));
    YGNodeStyleSetMarginPercent(y, static_cast<YGEdge>(edge), p);
    css += std::string("margin-") + kEdges[edge] + ":" + number(p) + "%;";
  }
}

Tree drawFlex(int seed, YGConfigRef config, bool percent) {
  Random r(seed * 7919u + 13);
  Tree tree;
  const int size = 2 + pick(r, 6);
  const float width = static_cast<float>(80 + pick(r, 200));
  const float height =
      pick(r, 2) ? static_cast<float>(60 + pick(r, 200)) : YGUndefined;
  tree.availableWidth = width;
  tree.availableHeight = height;
  for (int i = 0; i < size; i++) {
    Node node{i != 0 ? pick(r, i) : -1, "", YGNodeNewWithConfig(config)};
    auto* y = node.yoga;
    std::string& css = node.css;
    if (!percent) {
      css = "min-width:0;min-height:0;";
      YGNodeStyleSetMinWidth(y, 0);
      YGNodeStyleSetMinHeight(y, 0);
    }
    const int direction = pick(r, 3) ? pick(r, 2) * 2 : pick(r, 4);
    YGNodeStyleSetFlexDirection(y, static_cast<YGFlexDirection>(direction));
    css += std::string("flex-direction:") + kDirections[direction] + ";";
    const int align = pick(r, 4);
    YGNodeStyleSetAlignItems(y, kAligns[align]);
    css += std::string("align-items:") + kAlignNames[align] + ";";
    if (i != 0) {
      styleChild(r, y, css);
    } else {
      css += "width:" + number(width) + "px;";
      if (!std::isnan(height)) {
        css += "height:" + number(height) + "px;";
      }
    }
    if (pick(r, 4) == 0) {
      const float p = static_cast<float>(1 + pick(r, 12));
      YGNodeStyleSetPadding(y, YGEdgeAll, p);
      css += "padding:" + number(p) + "px;";
    }
    if (percent) {
      percentages(r, y, css, i != 0);
    }
    if (i != 0) {
      auto* parent = tree.nodes[node.parent].yoga;
      YGNodeInsertChild(parent, y, YGNodeGetChildCount(parent));
    }
    tree.nodes.push_back(node);
  }
  return tree;
}

template <class Value>
struct Choice {
  Value value;
  const char* css;
};

constexpr Choice<YGAlign> kBaseline{YGAlignBaseline, "baseline"};
constexpr Choice<YGAlign> kAlignContents[] = {
    {YGAlignStretch, "stretch"},
    {YGAlignFlexStart, "flex-start"},
    {YGAlignCenter, "center"},
    {YGAlignFlexEnd, "flex-end"},
    {YGAlignSpaceBetween, "space-between"},
    {YGAlignSpaceAround, "space-around"},
    {YGAlignSpaceEvenly, "space-evenly"}};
constexpr Choice<YGJustify> kJustifyContents[] = {
    {YGJustifyFlexStart, "flex-start"},
    {YGJustifyCenter, "center"},
    {YGJustifyFlexEnd, "flex-end"},
    {YGJustifySpaceBetween, "space-between"},
    {YGJustifySpaceAround, "space-around"},
    {YGJustifySpaceEvenly, "space-evenly"}};
constexpr const char* kWraps[] = {"nowrap", "wrap", "wrap-reverse"};

// Sets a style in Yoga and in the CSS of the node
class Styler {
 public:
  Styler(Random& random, Node& node)
      : random_(random), y_(node.yoga), css_(node.css) {}

  void css(const std::string& property, const std::string& value) {
    css_ += property + ":" + value + ";";
  }

  void points(
      const char* property,
      void (*set)(YGNodeRef, float),
      int least,
      int range) {
    const float value = static_cast<float>(least + pick(random_, range));
    set(y_, value);
    css(property, number(value) + "px");
  }

  void edge(
      const std::string& prefix,
      const std::string& suffix,
      void (*set)(YGNodeRef, YGEdge, float),
      int edge,
      int least,
      int range) {
    const float value = static_cast<float>(least + pick(random_, range));
    set(y_, static_cast<YGEdge>(edge), value);
    css(prefix + kEdges[edge] + suffix, number(value) + "px");
  }

  void marginAuto(int edge) {
    YGNodeStyleSetMarginAuto(y_, static_cast<YGEdge>(edge));
    css(std::string("margin-") + kEdges[edge], "auto");
  }

  template <class Value>
  void choose(
      const char* property,
      void (*set)(YGNodeRef, Value),
      const Choice<Value>& choice) {
    set(y_, choice.value);
    css(property, choice.css);
  }

  void flexDirection(int direction) {
    YGNodeStyleSetFlexDirection(y_, static_cast<YGFlexDirection>(direction));
    css("flex-direction", kDirections[direction]);
  }

  void flexWrap(int wrap) {
    YGNodeStyleSetFlexWrap(y_, static_cast<YGWrap>(wrap));
    css("flex-wrap", kWraps[wrap]);
  }

  void direction(YGDirection direction) {
    YGNodeStyleSetDirection(y_, direction);
    css("direction", YGDirectionToString(direction));
  }

  void noMinimum() {
    YGNodeStyleSetMinWidth(y_, 0);
    YGNodeStyleSetMinHeight(y_, 0);
    css_ += "min-width:0;min-height:0;";
  }

 private:
  Random& random_;
  YGNodeRef y_;
  std::string& css_;
};

// Each node hangs from one of the nodes before it, often from a recent one
std::vector<Node> drawParents(Random& r, YGConfigRef config, int size) {
  std::vector<Node> nodes;
  for (int i = 0; i < size; i++) {
    int parent = -1;
    if (i != 0) {
      parent = pick(r, 2) ? i - 1 - pick(r, i < 3 ? i : 3) : pick(r, i);
      nodes[parent].isLeaf = false;
    }
    nodes.push_back({parent, "", YGNodeNewWithConfig(config)});
  }
  return nodes;
}

void insert(std::vector<Node>& nodes, int index) {
  if (index != 0) {
    const YGNodeRef parent = nodes[nodes[index].parent].yoga;
    YGNodeInsertChild(parent, nodes[index].yoga, YGNodeGetChildCount(parent));
  }
}

void gridColumns(Random& r, YGNodeRef y, Styler& style) {
  const int count = 1 + pick(r, 3);
  YGNodeStyleSetDisplay(y, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(y, count);
  std::string tracks;
  for (int i = 0; i < count; i++) {
    if (pick(r, 2)) {
      const float width = static_cast<float>(20 + pick(r, 60));
      YGNodeStyleSetGridTemplateColumn(y, i, YGGridTrackTypePoints, width);
      tracks += number(width) + "px ";
    } else {
      YGNodeStyleSetGridTemplateColumn(y, i, YGGridTrackTypeAuto, 0);
      tracks += "auto ";
    }
  }
  style.css("display", "grid");
  style.css("grid-template-columns", tracks);
}

const Choice<YGAlign>& pickAlignWithBaseline(Random& r) {
  const int align = pick(r, 5);
  return align == 0 ? kBaseline : kAlignContents[align - 1];
}

Tree drawBaseline(int seed, YGConfigRef config) {
  Random r(seed * 7919u + 29);
  Tree tree;
  const int size = 4 + pick(r, 8);
  tree.nodes = drawParents(r, config, size);
  for (int i = 0; i < size; i++) {
    Node& node = tree.nodes[i];
    const YGNodeRef y = node.yoga;
    Styler style(r, node);
    style.noMinimum();
    if (!node.isLeaf) {
      style.choose(
          "align-items",
          YGNodeStyleSetAlignItems,
          pick(r, 2) ? kBaseline : pickAlignWithBaseline(r));
      if (pick(r, 5) == 0) {
        gridColumns(r, y, style);
      } else {
        const int direction = pick(r, 3) ? 2 + (pick(r, 5) == 0) : pick(r, 2);
        style.flexDirection(direction);
        const int wrap = pick(r, 2) ? 0 : 1 + pick(r, 2);
        style.flexWrap(direction < 2 ? 0 : wrap);
        style.choose(
            "align-content",
            YGNodeStyleSetAlignContent,
            kAlignContents[pick(r, 4)]);
      }
    }
    if (i == 0) {
      style.points("width", YGNodeStyleSetWidth, 100, 200);
      if (pick(r, 3) == 0) {
        style.points("height", YGNodeStyleSetHeight, 60, 150);
      }
    } else {
      YGNodeStyleSetFlexShrink(y, 0);
      style.css("flex-shrink", "0");
      if (node.isLeaf || pick(r, 4) == 0) {
        style.points("width", YGNodeStyleSetWidth, 5, 45);
      }
      if (node.isLeaf ? pick(r, 6) != 0 : pick(r, 4) == 0) {
        style.points("height", YGNodeStyleSetHeight, 3, 50);
      }
      if (pick(r, 5) == 0) {
        style.choose(
            "align-self", YGNodeStyleSetAlignSelf, pickAlignWithBaseline(r));
      }
      if (pick(r, 3) == 0) {
        const int edge = pick(r, 4);
        if (pick(r, 6) == 0) {
          style.marginAuto(edge);
        } else {
          style.edge("margin-", "", YGNodeStyleSetMargin, edge, -6, 30);
        }
      }
      if (pick(r, 8) == 0) {
        style.edge("", "", YGNodeStyleSetPosition, YGEdgeTop, -10, 20);
      }
    }
    if (pick(r, 4) == 0) {
      const int edge = pick(r, 4);
      style.edge("padding-", "", YGNodeStyleSetPadding, edge, 1, 14);
    }
    insert(tree.nodes, i);
  }
  return tree;
}

// The feature that a tree of the sets 3 and 4 adds is its seed modulo 16.
// against_upstream.py names them in its report
enum class Feature {
  None,
  Wrap,
  Gap,
  AutoMargins,
  Borders,
  RightToLeft,
  Absolute,
  Order,
  Limits,
  AspectRatio,
  PercentSizes,
  RelativeOffsets,
  Margins,
  ContentBox,
  WrapAndGap,
  WrapAndMargins,
};

// Returns whether the container has a direction of its own
bool styleContainer(
    Random& r,
    YGNodeRef y,
    Styler& style,
    Feature feature,
    bool wraps) {
  style.choose(
      "align-items",
      YGNodeStyleSetAlignItems,
      kAlignContents[pick(r, 2) ? 0 : pick(r, 4)]);
  style.flexDirection(pick(r, 4) ? pick(r, 2) * 2 : 1 + 2 * pick(r, 2));
  style.choose(
      "justify-content",
      YGNodeStyleSetJustifyContent,
      kJustifyContents[pick(r, 2) ? 0 : pick(r, 6)]);
  if (wraps) {
    if (pick(r, 4)) {
      style.flexWrap(pick(r, 4) ? 1 : 2);
    }
    style.choose(
        "align-content",
        YGNodeStyleSetAlignContent,
        kAlignContents[pick(r, 7)]);
  }
  if ((feature == Feature::Gap || feature == Feature::WrapAndGap) &&
      pick(r, 3)) {
    const float column = static_cast<float>(pick(r, 25));
    const float row = static_cast<float>(pick(r, 25));
    YGNodeStyleSetGap(y, YGGutterColumn, column);
    YGNodeStyleSetGap(y, YGGutterRow, row);
    style.css("column-gap", number(column) + "px");
    style.css("row-gap", number(row) + "px");
  }
  if (feature == Feature::RightToLeft && pick(r, 3) == 0) {
    style.direction(pick(r, 2) ? YGDirectionRTL : YGDirectionLTR);
    return true;
  }
  return false;
}

void styleRoot(Random& r, Styler& style, bool fitsContent) {
  if (!fitsContent) {
    style.points("width", YGNodeStyleSetWidth, 100, 200);
  } else {
    if (pick(r, 3) == 0) {
      style.points("max-width", YGNodeStyleSetMaxWidth, 20, 150);
    }
    if (pick(r, 4) == 0) {
      style.points("min-width", YGNodeStyleSetMinWidth, 10, 150);
    }
    if (pick(r, 5) == 0) {
      style.points("max-height", YGNodeStyleSetMaxHeight, 20, 150);
    }
    if (pick(r, 3) == 0) {
      for (int edge = 0; edge < 4; edge++) {
        if (pick(r, 2)) {
          style.edge("margin-", "", YGNodeStyleSetMargin, edge, 1, 20);
        }
      }
    }
  }
  if (pick(r, 2)) {
    style.points("height", YGNodeStyleSetHeight, 60, 150);
  }
}

void styleItemSize(
    Random& r,
    YGNodeRef y,
    Styler& style,
    Feature feature,
    bool isLeaf) {
  const auto width = [&] {
    if (feature == Feature::PercentSizes && pick(r, 2)) {
      const float percent = static_cast<float>(10 + pick(r, 100));
      YGNodeStyleSetWidthPercent(y, percent);
      style.css("width", number(percent) + "%");
    } else {
      style.points("width", YGNodeStyleSetWidth, 5, 60);
    }
  };
  const auto height = [&] {
    if (feature == Feature::PercentSizes && pick(r, 2)) {
      const float percent = static_cast<float>(10 + pick(r, 100));
      YGNodeStyleSetHeightPercent(y, percent);
      style.css("height", number(percent) + "%");
    } else {
      style.points("height", YGNodeStyleSetHeight, 5, 60);
    }
  };
  if (feature == Feature::AspectRatio && pick(r, 2)) {
    const float ratio = static_cast<float>(1 + pick(r, 12)) / 4.0f;
    YGNodeStyleSetAspectRatio(y, ratio);
    style.css("aspect-ratio", number(ratio));
    switch (pick(r, 3)) {
      case 0:
        width();
        break;
      case 1:
        height();
        break;
      default:
        break;
    }
    return;
  }
  if (isLeaf ? pick(r, 5) != 0 : pick(r, 4) == 0) {
    width();
  }
  if (isLeaf ? pick(r, 4) != 0 : pick(r, 4) == 0) {
    height();
  }
}

void offsets(Random& r, Styler& style, int least, int range) {
  for (int edge = 0; edge < 4; edge++) {
    if (pick(r, 3) == 0) {
      style.edge("", "", YGNodeStyleSetPosition, edge, least, range);
    }
  }
}

void addFeature(Random& r, YGNodeRef y, Styler& style, Feature feature) {
  switch (feature) {
    case Feature::AutoMargins:
      if (pick(r, 2) == 0) {
        style.marginAuto(pick(r, 4));
      }
      break;
    case Feature::Margins:
    case Feature::WrapAndMargins:
      if (pick(r, 2) == 0) {
        const int edge = pick(r, 4);
        style.edge("margin-", "", YGNodeStyleSetMargin, edge, -6, 30);
      }
      break;
    case Feature::RightToLeft:
      if (pick(r, 3) == 0) {
        const float margin = static_cast<float>(pick(r, 20));
        YGNodeStyleSetMargin(y, YGEdgeStart, margin);
        style.css("margin-inline-start", number(margin) + "px");
      }
      break;
    case Feature::Absolute:
      if (pick(r, 2) == 0) {
        YGNodeStyleSetPositionType(y, YGPositionTypeAbsolute);
        style.css("position", "absolute");
        offsets(r, style, -5, 40);
      }
      break;
    case Feature::RelativeOffsets:
      if (pick(r, 2) == 0) {
        offsets(r, style, -8, 30);
      }
      break;
    case Feature::Order:
      if (pick(r, 2) == 0) {
        const int order = pick(r, 5) - 2;
        YGNodeStyleSetOrder(y, order);
        style.css("order", std::to_string(order));
      }
      break;
    case Feature::Limits:
      if (pick(r, 3) == 0) {
        style.points("min-width", YGNodeStyleSetMinWidth, 5, 60);
      }
      if (pick(r, 3) == 0) {
        style.points("min-height", YGNodeStyleSetMinHeight, 5, 60);
      }
      if (pick(r, 3) == 0) {
        style.points("max-width", YGNodeStyleSetMaxWidth, 5, 60);
      }
      if (pick(r, 3) == 0) {
        style.points("max-height", YGNodeStyleSetMaxHeight, 5, 60);
      }
      break;
    default:
      break;
  }
}

Tree drawFeatures(int seed, YGConfigRef config, bool rootFitsContent) {
  Random r(seed * 7919u + (rootFitsContent ? 57 : 31));
  const Feature feature = static_cast<Feature>(seed % 16);
  const bool wraps = feature == Feature::Wrap ||
      feature == Feature::WrapAndGap || feature == Feature::WrapAndMargins;
  Tree tree;
  const int size = 3 + pick(r, 6);
  tree.nodes = drawParents(r, config, size);
  for (int i = 0; i < size; i++) {
    Node& node = tree.nodes[i];
    const YGNodeRef y = node.yoga;
    Styler style(r, node);
    style.noMinimum();
    const bool hasDirection =
        !node.isLeaf && styleContainer(r, y, style, feature, wraps);
    if (i == 0) {
      styleRoot(r, style, rootFitsContent);
      if (feature == Feature::RightToLeft && !hasDirection) {
        style.direction(YGDirectionRTL);
      }
    } else {
      const float grow = static_cast<float>(pick(r, 3) ? 0 : 1 + pick(r, 3));
      const float shrink = static_cast<float>(pick(r, 2));
      YGNodeStyleSetFlexGrow(y, grow);
      YGNodeStyleSetFlexShrink(y, shrink);
      style.css("flex-grow", number(grow));
      style.css("flex-shrink", number(shrink));
      if (pick(r, 5) == 0) {
        style.points("flex-basis", YGNodeStyleSetFlexBasis, 0, 90);
      }
      styleItemSize(r, y, style, feature, node.isLeaf);
      if (pick(r, 6) == 0) {
        style.choose(
            "align-self", YGNodeStyleSetAlignSelf, kAlignContents[pick(r, 4)]);
      }
      addFeature(r, y, style, feature);
    }
    const bool contentBox = feature == Feature::ContentBox;
    if (contentBox && pick(r, 2)) {
      YGNodeStyleSetBoxSizing(y, YGBoxSizingContentBox);
      style.css("box-sizing", "content-box");
    }
    if (pick(r, contentBox ? 2 : 5) == 0) {
      const int edge = pick(r, 4);
      style.edge("padding-", "", YGNodeStyleSetPadding, edge, 1, 14);
    }
    if ((contentBox || feature == Feature::Borders) && pick(r, 2) == 0) {
      const int edge = pick(r, 4);
      style.css("border", "0 solid");
      style.edge("border-", "-width", YGNodeStyleSetBorder, edge, 1, 9);
    }
    insert(tree.nodes, i);
  }
  return tree;
}

// `start` or `end` half of the time, else one of `others`
template <class Value, size_t N>
Choice<Value> pickStartOrEnd(
    Random& r,
    const Choice<Value> (&others)[N],
    Choice<Value> start,
    Choice<Value> end) {
  if (pick(r, 2)) {
    return pick(r, 2) ? start : end;
  }
  return others[pick(r, static_cast<int>(N))];
}

Tree drawAlignment(int seed, YGConfigRef config) {
  constexpr Choice<YGAlign> kStart{YGAlignStart, "start"};
  constexpr Choice<YGAlign> kEnd{YGAlignEnd, "end"};
  Random r(seed * 7919u + 71);
  Tree tree;
  const int size = 3 + pick(r, 6);
  tree.nodes = drawParents(r, config, size);
  for (int i = 0; i < size; i++) {
    Node& node = tree.nodes[i];
    const YGNodeRef y = node.yoga;
    Styler style(r, node);
    style.noMinimum();
    if (pick(r, 6) == 0) {
      style.direction(pick(r, 3) ? YGDirectionRTL : YGDirectionLTR);
    }
    if (!node.isLeaf) {
      style.flexDirection(pick(r, 4));
      style.flexWrap(pick(r, 2) ? 0 : 1 + pick(r, 2));
      style.choose(
          "justify-content",
          YGNodeStyleSetJustifyContent,
          pickStartOrEnd(
              r,
              kJustifyContents,
              {YGJustifyStart, "start"},
              {YGJustifyEnd, "end"}));
      style.choose(
          "align-items",
          YGNodeStyleSetAlignItems,
          pick(r, 8) == 0 ? kBaseline
                          : pickStartOrEnd(
                                r,
                                {kAlignContents[0],
                                 kAlignContents[1],
                                 kAlignContents[2],
                                 kAlignContents[3]},
                                kStart,
                                kEnd));
      style.choose(
          "align-content",
          YGNodeStyleSetAlignContent,
          pickStartOrEnd(r, kAlignContents, kStart, kEnd));
    }
    if (i == 0) {
      style.points("width", YGNodeStyleSetWidth, 60, 160);
      if (pick(r, 3)) {
        style.points("height", YGNodeStyleSetHeight, 40, 140);
      }
    } else {
      const float grow = static_cast<float>(pick(r, 6) ? 0 : 1 + pick(r, 2));
      const float shrink = static_cast<float>(pick(r, 4) == 0);
      YGNodeStyleSetFlexGrow(y, grow);
      YGNodeStyleSetFlexShrink(y, shrink);
      style.css("flex-grow", number(grow));
      style.css("flex-shrink", number(shrink));
      if (node.isLeaf ? pick(r, 5) != 0 : pick(r, 3) == 0) {
        style.points("width", YGNodeStyleSetWidth, 5, 90);
      }
      if (node.isLeaf ? pick(r, 5) != 0 : pick(r, 3) == 0) {
        style.points("height", YGNodeStyleSetHeight, 5, 90);
      }
      if (pick(r, 3) == 0) {
        style.choose(
            "align-self",
            YGNodeStyleSetAlignSelf,
            pick(r, 8) == 0 ? kBaseline
                            : pickStartOrEnd(r, kAlignContents, kStart, kEnd));
      }
      if (pick(r, 10) == 0) {
        style.marginAuto(pick(r, 4));
      } else if (pick(r, 8) == 0) {
        style.edge("margin-", "", YGNodeStyleSetMargin, pick(r, 4), -6, 30);
      }
      if (pick(r, 6) == 0) {
        YGNodeStyleSetPositionType(y, YGPositionTypeAbsolute);
        style.css("position", "absolute");
      }
    }
    if (pick(r, 5) == 0) {
      style.edge("padding-", "", YGNodeStyleSetPadding, pick(r, 4), 1, 14);
    }
    insert(tree.nodes, i);
  }
  return tree;
}

Tree draw(int set, int seed, YGConfigRef config) {
  switch (set) {
    case 2:
      return drawBaseline(seed, config);
    case 3:
    case 4:
      return drawFeatures(seed, config, set == 4);
    case 5:
      return drawAlignment(seed, config);
    default:
      return drawFlex(seed, config, set == 1);
  }
}

void writeHtml(const std::vector<Node>& tree, int index, std::string& out) {
  out += "<div class=n data-i=" + std::to_string(index) + " style=\"" +
      tree[index].css + "\">";
  for (int j = 0; j < static_cast<int>(tree.size()); j++) {
    if (tree[j].parent == index) {
      writeHtml(tree, j, out);
    }
  }
  out += "</div>";
}

} // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(stderr, "usage: chrome-trees <set> <errata> <count> [html]\n");
    return 2;
  }
  const int set = std::atoi(argv[1]);
  const long errata = std::strtol(argv[2], nullptr, 0);
  const int count = std::atoi(argv[3]);
  const bool html = argc > 4;

  for (int seed = 1; seed <= count; seed++) {
    auto* config = YGConfigNew();
    if (errata >= 0) {
      YGConfigSetErrata(config, static_cast<YGErrata>(errata));
    }
    YGConfigSetPointScaleFactor(config, 0);

    const Tree tree = draw(set, seed, config);
    const auto& nodes = tree.nodes;
    if (html) {
      std::string out;
      writeHtml(nodes, 0, out);
      std::printf("%d\t%s\n", seed, out.c_str());
    } else {
      YGNodeCalculateLayout(
          nodes[0].yoga,
          tree.availableWidth,
          tree.availableHeight,
          YGDirectionLTR);
      std::printf("%d", seed);
      for (const auto& node : nodes) {
        std::printf(
            " %.4f %.4f %.4f %.4f",
            YGNodeLayoutGetLeft(node.yoga),
            YGNodeLayoutGetTop(node.yoga),
            YGNodeLayoutGetWidth(node.yoga),
            YGNodeLayoutGetHeight(node.yoga));
      }
      std::printf("\n");
    }
    YGNodeFreeRecursive(nodes[0].yoga);
    YGConfigFree(config);
  }
  return 0;
}
