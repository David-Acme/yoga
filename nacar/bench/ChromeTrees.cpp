/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Random flex trees to compare with Chrome. against_upstream.py builds it with
// each engine.
//
//   chrome-trees <percent 0|1> <errata, -1 for the default> <count> [html]
//
// Prints one line per seed 1..count: the seed, then left, top, width and
// height of each node. With `html`, prints the seed and the HTML of the tree
// instead, which chrome_answers.py gives to Chrome. The answers it keeps were
// drawn with these trees, so what this program draws must not change. The set
// with percent 1 adds percentage paddings and margins and keeps the automatic
// minimum sizes of CSS.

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
    std::fprintf(
        stderr, "usage: chrome-trees <percent> <errata> <count> [html]\n");
    return 2;
  }
  const bool percent = std::atoi(argv[1]) != 0;
  const long errata = std::strtol(argv[2], nullptr, 0);
  const int count = std::atoi(argv[3]);
  const bool html = argc > 4;

  for (int seed = 1; seed <= count; seed++) {
    Random r(seed * 7919u + 13);
    auto* config = YGConfigNew();
    if (errata >= 0) {
      YGConfigSetErrata(config, static_cast<YGErrata>(errata));
    }
    YGConfigSetPointScaleFactor(config, 0);

    std::vector<Node> tree;
    const int size = 2 + pick(r, 6);
    const float width = static_cast<float>(80 + pick(r, 200));
    const float height =
        pick(r, 2) ? static_cast<float>(60 + pick(r, 200)) : NAN;
    for (int i = 0; i < size; i++) {
      Node node;
      node.parent = i != 0 ? pick(r, i) : -1;
      node.yoga = YGNodeNewWithConfig(config);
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
        auto* parent = tree[node.parent].yoga;
        YGNodeInsertChild(parent, y, YGNodeGetChildCount(parent));
      }
      tree.push_back(node);
    }

    if (html) {
      std::string out;
      writeHtml(tree, 0, out);
      std::printf("%d\t%s\n", seed, out.c_str());
    } else {
      YGNodeCalculateLayout(tree[0].yoga, width, height, YGDirectionLTR);
      std::printf("%d", seed);
      for (const auto& node : tree) {
        std::printf(
            " %.4f %.4f %.4f %.4f",
            YGNodeLayoutGetLeft(node.yoga),
            YGNodeLayoutGetTop(node.yoga),
            YGNodeLayoutGetWidth(node.yoga),
            YGNodeLayoutGetHeight(node.yoga));
      }
      std::printf("\n");
    }
    YGNodeFreeRecursive(tree[0].yoga);
    YGConfigFree(config);
  }
  return 0;
}
