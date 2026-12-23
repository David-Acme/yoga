/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// How the engine's cost grows with the number of items in one container.
//
// growth list                    the scenarios
// growth <scenario> <n>          user instructions and cycles of each step
//
// A layout scenario prints three steps: a new layout, a relayout after one leaf
// changes, and a new root width. An operation scenario prints one.
// Build with -DUPSTREAM against original Yoga, which has no depth axis.
#include <yoga/Yoga.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace {

struct Counter {
  int fd;
  explicit Counter(uint64_t config) {
    perf_event_attr attr{};
    attr.type = PERF_TYPE_HARDWARE;
    attr.size = sizeof(attr);
    attr.config = config;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    fd = static_cast<int>(syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0));
    if (fd < 0) {
      std::perror("perf_event_open");
      std::exit(2);
    }
  }
  long read() const {
    long value = 0;
    if (::read(fd, &value, sizeof(value)) != sizeof(value)) {
      std::exit(2);
    }
    return value;
  }
};

Counter* instructions;
Counter* cycles;

void measure(const char* step, int n, const std::function<void()>& work) {
  const long i = instructions->read();
  const long c = cycles->read();
  work();
  const long c2 = cycles->read();
  const long i2 = instructions->read();
  std::printf("%s %d %ld %ld\n", step, n, i2 - i, c2 - c);
  // Not lost if a later step aborts
  std::fflush(stdout);
}

YGConfigRef config;

YGNodeRef node() {
  return YGNodeNewWithConfig(config);
}

YGNodeRef add(YGNodeRef parent) {
  const YGNodeRef child = node();
  YGNodeInsertChild(parent, child, YGNodeGetChildCount(parent));
  return child;
}

YGNodeRef box(YGNodeRef parent, float width, float height) {
  const YGNodeRef child = add(parent);
  YGNodeStyleSetWidth(child, width);
  YGNodeStyleSetHeight(child, height);
  return child;
}

// A word of text: 30 by 10, two lines where it has no room
YGSize text(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  if (widthMode != YGMeasureModeUndefined && width < 30) {
    return {width, 20};
  }
  return {30, 10};
}

struct Tree {
  YGNodeRef root;
  // The leaf that changes, and its height before the change
  YGNodeRef leaf = nullptr;
  bool depth = false;
};

using Build = std::function<Tree(int)>;

Tree flexRoot(YGFlexDirection direction, YGWrap wrap) {
  const YGNodeRef root = node();
  YGNodeStyleSetFlexDirection(root, direction);
  YGNodeStyleSetFlexWrap(root, wrap);
  YGNodeStyleSetWidth(root, 1000);
  return {root};
}

// n boxes of the given size in a flex container, each changed by `each`
Build flex(
    YGFlexDirection direction,
    YGWrap wrap,
    float width,
    float height,
    std::function<void(YGNodeRef, int, int)> each = {},
    std::function<void(YGNodeRef, int)> container = {}) {
  return [=](int n) {
    Tree tree = flexRoot(direction, wrap);
    if (container) {
      container(tree.root, n);
    }
    for (int i = 0; i < n; i++) {
      const YGNodeRef item = box(tree.root, width, height);
      if (each) {
        each(item, i, n);
      }
      if (i == n / 2) {
        tree.leaf = item;
      }
    }
    return tree;
  };
}

Tree gridRoot(YGDisplay display = YGDisplayGrid) {
  const YGNodeRef root = node();
  YGNodeStyleSetDisplay(root, display);
  YGNodeStyleSetWidth(root, 1000);
  return {root};
}

void columns(
    YGNodeRef root,
    size_t count,
    YGGridTrackType type,
    float value) {
  YGNodeStyleSetGridTemplateColumnsCount(root, count);
  for (size_t i = 0; i < count; i++) {
    YGNodeStyleSetGridTemplateColumn(root, i, type, value);
  }
}

void rows(YGNodeRef root, size_t count, YGGridTrackType type, float value) {
  YGNodeStyleSetGridTemplateRowsCount(root, count);
  for (size_t i = 0; i < count; i++) {
    YGNodeStyleSetGridTemplateRow(root, i, type, value);
  }
}

// n boxes in a grid or grid lanes container set up by `container`
Build grid(
    std::function<void(YGNodeRef, int)> container,
    std::function<void(YGNodeRef, int, int)> each = {},
    YGDisplay display = YGDisplayGrid) {
  return [=](int n) {
    Tree tree = gridRoot(display);
    container(tree.root, n);
    for (int i = 0; i < n; i++) {
      const YGNodeRef item = add(tree.root);
      YGNodeStyleSetHeight(item, 10);
      if (each) {
        each(item, i, n);
      }
      if (i == n / 2) {
        tree.leaf = item;
      }
    }
    return tree;
  };
}

void tenColumns(YGNodeRef root, int /*n*/) {
  columns(root, 10, YGGridTrackTypeFr, 1);
}

Build lanes(
    std::function<void(YGNodeRef, int)> container,
    std::function<void(YGNodeRef, int, int)> each = {}) {
  return grid(std::move(container), std::move(each), YGDisplayGridLanes);
}

// Each item below `levels` boxes of display: contents
Build contents(int levels) {
  return [=](int n) {
    Tree tree = flexRoot(YGFlexDirectionRow, YGWrapWrap);
    for (int i = 0; i < n; i++) {
      YGNodeRef parent = tree.root;
      for (int level = 0; level < levels; level++) {
        parent = add(parent);
        YGNodeStyleSetDisplay(parent, YGDisplayContents);
      }
      const YGNodeRef item = box(parent, 100, 10);
      if (i == n / 2) {
        tree.leaf = item;
      }
    }
    return tree;
  };
}

// One chain of display: contents boxes, each with one item and the next box
Tree contentsChain(int n) {
  Tree tree = flexRoot(YGFlexDirectionRow, YGWrapWrap);
  YGNodeRef parent = tree.root;
  for (int i = 0; i < n; i++) {
    const YGNodeRef item = box(parent, 100, 10);
    if (i == n / 2) {
      tree.leaf = item;
    }
    parent = add(parent);
    YGNodeStyleSetDisplay(parent, YGDisplayContents);
  }
  return tree;
}

std::string areaName(int i) {
  return "a" + std::to_string(i);
}

void namedAreas(YGNodeRef root, int n) {
  columns(root, static_cast<size_t>(n), YGGridTrackTypePoints, 10);
  YGNodeStyleSetGridTemplateAreasCount(
      root, 1, static_cast<size_t>(n), static_cast<size_t>(n));
  for (int i = 0; i < n; i++) {
    YGNodeStyleSetGridTemplateArea(
        root,
        static_cast<size_t>(i),
        areaName(i).c_str(),
        1,
        2,
        i + 1,
        i + 2);
  }
}

int shuffled(int i, int n) {
  return static_cast<int>((static_cast<long>(i) * 7919) % n);
}

std::map<std::string, Build> layouts() {
  std::map<std::string, Build> all;
  const auto row = YGFlexDirectionRow;
  const auto column = YGFlexDirectionColumn;
  const auto nowrap = YGWrapNoWrap;
  const auto wrap = YGWrapWrap;

  all["flex-row"] = flex(row, nowrap, 10, 10);
  all["flex-row-wrap-many"] = flex(row, wrap, 100, 10);
  all["flex-row-wrap-one"] = flex(row, wrap, 600, 10);
  all["flex-column"] = flex(column, nowrap, 10, 10);
  all["flex-column-wrap-many"] =
      flex(column, wrap, 10, 10, {}, [](YGNodeRef root, int) {
        YGNodeStyleSetHeight(root, 100);
      });
  all["flex-column-wrap-one"] =
      flex(column, wrap, 10, 10, {}, [](YGNodeRef root, int) {
        YGNodeStyleSetHeight(root, 15);
      });
  all["flex-row-reverse"] = flex(YGFlexDirectionRowReverse, wrap, 100, 10);
  all["flex-wrap-reverse"] = flex(row, YGWrapWrapReverse, 100, 10);
  all["flex-align-content-between"] =
      flex(row, wrap, 100, 10, {}, [](YGNodeRef root, int n) {
        YGNodeStyleSetHeight(root, static_cast<float>(n) * 2);
        YGNodeStyleSetAlignContent(root, YGAlignSpaceBetween);
        YGNodeStyleSetJustifyContent(root, YGJustifySpaceEvenly);
      });
  all["flex-stretch"] = [](int n) {
    Tree tree = flexRoot(YGFlexDirectionRow, YGWrapWrap);
    for (int i = 0; i < n; i++) {
      const YGNodeRef item = add(tree.root);
      YGNodeStyleSetWidth(item, 100);
      YGNodeStyleSetMinHeight(item, 10);
      if (i == n / 2) {
        tree.leaf = item;
      }
    }
    return tree;
  };
  all["flex-grow"] = flex(row, nowrap, 0, 10, [](YGNodeRef item, int, int) {
    YGNodeStyleSetFlexGrow(item, 1);
  });
  all["flex-shrink"] = flex(row, nowrap, 100, 10, [](YGNodeRef item, int, int) {
    YGNodeStyleSetFlexShrink(item, 1);
  });
  // Every item has another limit, so freezing them one by one is possible
  all["flex-shrink-min"] =
      flex(row, nowrap, 100, 10, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetFlexShrink(item, 1);
        YGNodeStyleSetMinWidth(
            item, 2000.0f / static_cast<float>(n) * static_cast<float>(i) /
                static_cast<float>(n));
      });
  all["flex-grow-max"] =
      flex(row, nowrap, 0, 10, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetFlexGrow(item, 1);
        YGNodeStyleSetMaxWidth(
            item, 2000.0f / static_cast<float>(n) * static_cast<float>(i) /
                static_cast<float>(n));
      });
  all["flex-order-reverse"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetOrder(item, n - i);
      });
  all["flex-order-shuffled"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetOrder(item, shuffled(i, n));
      });
  all["flex-baseline"] = flex(
      row,
      wrap,
      100,
      10,
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetHeight(item, static_cast<float>(10 + i % 3));
      },
      [](YGNodeRef root, int) {
        YGNodeStyleSetAlignItems(root, YGAlignBaseline);
      });
  all["flex-baseline-one-line"] = flex(
      row, nowrap, 10, 10, {}, [](YGNodeRef root, int) {
        YGNodeStyleSetAlignItems(root, YGAlignBaseline);
      });
  all["flex-absolute"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int i, int) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetPosition(item, YGEdgeLeft, static_cast<float>(i % 100));
      });
  all["flex-relative"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int i, int) {
        YGNodeStyleSetPosition(item, YGEdgeTop, static_cast<float>(i % 7));
      });
  all["flex-display-none-half"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int i, int) {
        if (i % 2 == 1) {
          YGNodeStyleSetDisplay(item, YGDisplayNone);
        }
      });
  all["flex-percent"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int, int) {
        YGNodeStyleSetWidthPercent(item, 10);
        YGNodeStyleSetMarginPercent(item, YGEdgeAll, 0.1f);
        YGNodeStyleSetPaddingPercent(item, YGEdgeAll, 0.1f);
      });
  all["flex-gap"] =
      flex(row, wrap, 100, 10, {}, [](YGNodeRef root, int) {
        YGNodeStyleSetGap(root, YGGutterAll, 5);
      });
  all["flex-auto-margin"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int, int) {
        YGNodeStyleSetMarginAuto(item, YGEdgeLeft);
        YGNodeStyleSetMarginAuto(item, YGEdgeTop);
      });
  all["flex-auto-margin-one-line"] =
      flex(row, nowrap, 10, 10, [](YGNodeRef item, int, int) {
        YGNodeStyleSetMarginAuto(item, YGEdgeLeft);
      });
  all["flex-aspect-ratio"] =
      flex(row, wrap, 100, 10, [](YGNodeRef item, int, int) {
        YGNodeStyleSetHeightAuto(item);
        YGNodeStyleSetAspectRatio(item, 10);
      });
  all["flex-text"] = [](int n) {
    Tree tree = flexRoot(YGFlexDirectionRow, YGWrapWrap);
    for (int i = 0; i < n; i++) {
      const YGNodeRef item = add(tree.root);
      YGNodeSetMeasureFunc(item, text);
      if (i == n / 2) {
        tree.leaf = item;
      }
    }
    return tree;
  };
  // A root without a width takes that of its content
  all["flex-auto-width-row"] =
      flex(row, nowrap, 10, 10, {}, [](YGNodeRef root, int) {
        YGNodeStyleSetWidthAuto(root);
      });
  all["flex-auto-width-wrap"] =
      flex(row, wrap, 100, 10, {}, [](YGNodeRef root, int) {
        YGNodeStyleSetWidthAuto(root);
        YGNodeStyleSetMaxWidth(root, 1000);
      });
  all["contents-flat"] = contents(1);
  all["contents-8"] = contents(8);
  all["contents-chain"] = contentsChain;

  all["grid-columns-points"] = grid([](YGNodeRef root, int n) {
    columns(root, static_cast<size_t>(n), YGGridTrackTypePoints, 10);
  });
  all["grid-columns-fr"] = grid([](YGNodeRef root, int n) {
    columns(root, static_cast<size_t>(n), YGGridTrackTypeFr, 1);
  });
  all["grid-columns-auto"] = grid([](YGNodeRef root, int n) {
    columns(root, static_cast<size_t>(n), YGGridTrackTypeAuto, 0);
  });
  all["grid-columns-percent"] = grid([](YGNodeRef root, int n) {
    columns(
        root,
        static_cast<size_t>(n),
        YGGridTrackTypePercent,
        100.0f / static_cast<float>(n));
  });
  all["grid-columns-max-content"] = grid(
      [](YGNodeRef root, int n) {
        columns(root, static_cast<size_t>(n), YGGridTrackTypeMaxContent, 0);
      },
      [](YGNodeRef item, int, int) {
        YGNodeStyleSetHeightAuto(item);
        YGNodeSetMeasureFunc(item, text);
      });
  // Each track has another minimum, above its share of the free space for more
  // and more of them as the share shrinks
  all["grid-fr-min"] = grid([](YGNodeRef root, int n) {
    YGNodeStyleSetGridTemplateColumnsCount(root, static_cast<size_t>(n));
    for (int i = 0; i < n; i++) {
      YGNodeStyleSetGridTemplateColumnMinMax(
          root,
          static_cast<size_t>(i),
          YGGridTrackTypePoints,
          2000.0f / static_cast<float>(n) * static_cast<float>(i) /
              static_cast<float>(n),
          YGGridTrackTypeFr,
          1);
    }
  });
  // Growth limits that freeze one track after another when space is shared out
  all["grid-minmax-limits"] = grid([](YGNodeRef root, int n) {
    YGNodeStyleSetGridTemplateColumnsCount(root, static_cast<size_t>(n));
    for (int i = 0; i < n; i++) {
      YGNodeStyleSetGridTemplateColumnMinMax(
          root,
          static_cast<size_t>(i),
          YGGridTrackTypePoints,
          0,
          YGGridTrackTypePoints,
          2000.0f / static_cast<float>(n) * static_cast<float>(i) /
              static_cast<float>(n));
    }
  });
  all["grid-rows-points"] = grid([](YGNodeRef root, int n) {
    rows(root, static_cast<size_t>(n), YGGridTrackTypePoints, 10);
  });
  all["grid-rows-auto"] = grid([](YGNodeRef root, int n) {
    rows(root, static_cast<size_t>(n), YGGridTrackTypeAuto, 0);
  });
  all["grid-rows-fr"] = grid([](YGNodeRef root, int n) {
    rows(root, static_cast<size_t>(n), YGGridTrackTypeFr, 1);
    YGNodeStyleSetHeight(root, static_cast<float>(n) * 20);
  });
  all["grid-rows-auto-stretched"] = grid([](YGNodeRef root, int n) {
    rows(root, static_cast<size_t>(n), YGGridTrackTypeAuto, 0);
    YGNodeStyleSetHeight(root, static_cast<float>(n) * 20);
  });
  all["grid-implicit-rows"] = grid(tenColumns);
  all["grid-implicit-columns"] = grid([](YGNodeRef root, int) {
    rows(root, 10, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridAutoFlow(root, YGGridAutoFlowColumn);
  });
  all["grid-diagonal"] = grid(
      [](YGNodeRef, int) {},
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetGridColumnStart(item, i + 1);
        YGNodeStyleSetGridRowStart(item, i + 1);
      });
  all["grid-one-cell"] = grid(
      [](YGNodeRef, int) {},
      [](YGNodeRef item, int, int) {
        YGNodeStyleSetGridColumnStart(item, 1);
        YGNodeStyleSetGridRowStart(item, 1);
      });
  all["grid-span-10-of-10"] =
      grid(tenColumns, [](YGNodeRef item, int, int) {
        YGNodeStyleSetGridColumnStartSpan(item, 10);
      });
  all["grid-span-16"] = grid(
      [](YGNodeRef root, int) {
        columns(root, 32, YGGridTrackTypeFr, 1);
      },
      [](YGNodeRef item, int, int) {
        YGNodeStyleSetGridColumnStartSpan(item, 16);
      });
  all["grid-span-intrinsic"] = grid(
      [](YGNodeRef root, int) {
        columns(root, 100, YGGridTrackTypeAuto, 0);
      },
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetHeightAuto(item);
        YGNodeSetMeasureFunc(item, text);
        YGNodeStyleSetGridColumnStartSpan(item, 1 + i % 8);
      });
  // Spans that grow with the grid: each item covers a quarter of the columns
  all["grid-span-quarter"] = grid(
      [](YGNodeRef root, int n) {
        columns(root, static_cast<size_t>(n / 10), YGGridTrackTypeAuto, 0);
      },
      [](YGNodeRef item, int, int n) {
        YGNodeStyleSetGridColumnStartSpan(item, n / 40);
      });
  all["grid-autofill"] = grid([](YGNodeRef root, int n) {
    YGNodeStyleSetWidth(root, static_cast<float>(n) * 10);
    columns(root, 1, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridTemplateColumnsAutoRepeat(
        root, YGGridAutoRepeatAutoFill, 0, 1);
  });
  all["grid-autofit"] = grid([](YGNodeRef root, int n) {
    YGNodeStyleSetWidth(root, static_cast<float>(n) * 10);
    columns(root, 1, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridTemplateColumnsAutoRepeat(
        root, YGGridAutoRepeatAutoFit, 0, 1);
  });
  // Few items in many repeated tracks: almost all of them collapse
  all["grid-autofit-empty"] = [](int n) {
    Tree tree = gridRoot();
    YGNodeStyleSetWidth(tree.root, static_cast<float>(n) * 10);
    columns(tree.root, 1, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridTemplateColumnsAutoRepeat(
        tree.root, YGGridAutoRepeatAutoFit, 0, 1);
    for (int i = 0; i < 10; i++) {
      tree.leaf = box(tree.root, 5, 10);
    }
    return tree;
  };
  all["grid-named-areas"] = grid(namedAreas, [](YGNodeRef item, int i, int) {
    YGNodeStyleSetGridArea(item, areaName(i).c_str());
  });
  all["grid-baseline-one-row"] = grid(
      [](YGNodeRef root, int n) {
        columns(root, static_cast<size_t>(n), YGGridTrackTypePoints, 10);
        YGNodeStyleSetAlignItems(root, YGAlignBaseline);
      });
  all["grid-baseline"] = grid(
      [](YGNodeRef root, int n) {
        tenColumns(root, n);
        YGNodeStyleSetAlignItems(root, YGAlignBaseline);
      },
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetHeight(item, static_cast<float>(10 + i % 3));
      });
  all["grid-dense"] = grid(
      [](YGNodeRef root, int n) {
        tenColumns(root, n);
        YGNodeStyleSetGridAutoFlow(root, YGGridAutoFlowRowDense);
      },
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetGridColumnStartSpan(item, 1 + i % 4);
      });
  all["grid-order-shuffled"] =
      grid(tenColumns, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetOrder(item, shuffled(i, n));
      });
  all["grid-gap"] = grid([](YGNodeRef root, int n) {
    tenColumns(root, n);
    YGNodeStyleSetGap(root, YGGutterAll, 5);
  });
  all["grid-absolute"] =
      grid(tenColumns, [](YGNodeRef item, int i, int) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetGridColumnStart(item, 1 + i % 10);
        YGNodeStyleSetGridRowStart(item, 1);
      });
  all["grid-display-none-half"] =
      grid(tenColumns, [](YGNodeRef item, int i, int) {
        if (i % 2 == 1) {
          YGNodeStyleSetDisplay(item, YGDisplayNone);
        }
      });
  all["grid-contents"] = [](int n) {
    Tree tree = gridRoot();
    tenColumns(tree.root, n);
    for (int i = 0; i < n; i++) {
      const YGNodeRef wrapper = add(tree.root);
      YGNodeStyleSetDisplay(wrapper, YGDisplayContents);
      const YGNodeRef item = box(wrapper, 50, 10);
      if (i == n / 2) {
        tree.leaf = item;
      }
    }
    return tree;
  };

  // Auto-placement has a path of its own for items locked to a row or a column
  all["grid-row-locked"] =
      grid([](YGNodeRef, int) {}, [](YGNodeRef item, int, int) {
        YGNodeStyleSetGridRowStart(item, 1);
      });
  all["grid-row-locked-span2"] =
      grid([](YGNodeRef, int) {}, [](YGNodeRef item, int, int) {
        YGNodeStyleSetGridRowStart(item, 1);
        YGNodeStyleSetGridRowEndSpan(item, 2);
      });
  // Half the items have their place, the other half is locked to their row
  all["grid-row-locked-after-placed"] =
      grid([](YGNodeRef, int) {}, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetGridRowStart(item, 1);
        if (i < n / 2) {
          YGNodeStyleSetGridColumnStart(item, i + 1);
        }
      });
  all["grid-column-locked"] =
      grid(tenColumns, [](YGNodeRef item, int i, int) {
        YGNodeStyleSetGridColumnStart(item, 1 + i % 10);
      });
  all["grid-column-locked-dense"] = grid(
      [](YGNodeRef root, int n) {
        tenColumns(root, n);
        YGNodeStyleSetGridAutoFlow(root, YGGridAutoFlowRowDense);
      },
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetGridColumnStart(item, 1 + i % 10);
      });
  all["grid-dense-columns"] = grid(
      [](YGNodeRef root, int n) {
        columns(root, static_cast<size_t>(n), YGGridTrackTypePoints, 10);
        YGNodeStyleSetGridAutoFlow(root, YGGridAutoFlowRowDense);
      });

  // The same grids with every item given its place, so that placement costs
  // nothing and what is left is track sizing and layout
  const auto placed = [](Build build) {
    return [=](int n) {
      Tree tree = build(n);
      for (int i = 0; i < n; i++) {
        const YGNodeRef item =
            YGNodeGetChild(tree.root, static_cast<size_t>(i));
        YGNodeStyleSetGridColumnStart(item, i + 1);
        YGNodeStyleSetGridRowStart(item, 1);
      }
      return tree;
    };
  };
  for (const char* name :
       {"grid-columns-points",
        "grid-columns-fr",
        "grid-columns-auto",
        "grid-columns-max-content",
        "grid-fr-min",
        "grid-minmax-limits",
        "grid-autofill",
        "grid-autofit",
        "grid-baseline-one-row"}) {
    all[std::string(name) + "-placed"] = placed(all[name]);
  }

  all["lanes-10"] = lanes(tenColumns);
  all["lanes-n-columns"] = lanes([](YGNodeRef root, int n) {
    columns(root, static_cast<size_t>(n), YGGridTrackTypePoints, 10);
  });
  all["lanes-n-columns-auto"] = lanes([](YGNodeRef root, int n) {
    columns(root, static_cast<size_t>(n), YGGridTrackTypeAuto, 0);
  });
  all["lanes-n-columns-span"] = lanes(
      [](YGNodeRef root, int n) {
        columns(root, static_cast<size_t>(n / 10), YGGridTrackTypeFr, 1);
      },
      [](YGNodeRef item, int, int n) {
        YGNodeStyleSetGridColumnStartSpan(item, n / 40);
      });
  all["lanes-span-intrinsic"] = lanes(
      [](YGNodeRef root, int) {
        columns(root, 100, YGGridTrackTypeAuto, 0);
      },
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetHeightAuto(item);
        YGNodeSetMeasureFunc(item, text);
        YGNodeStyleSetGridColumnStartSpan(item, 1 + i % 8);
      });
  all["lanes-autofill"] = lanes([](YGNodeRef root, int n) {
    YGNodeStyleSetWidth(root, static_cast<float>(n) * 10);
    columns(root, 1, YGGridTrackTypePoints, 10);
    YGNodeStyleSetGridTemplateColumnsAutoRepeat(
        root, YGGridAutoRepeatAutoFill, 0, 1);
  });
  all["lanes-named-areas"] =
      lanes(namedAreas, [](YGNodeRef item, int i, int) {
        YGNodeStyleSetGridArea(item, areaName(i).c_str());
      });
  all["lanes-order-shuffled"] =
      lanes(tenColumns, [](YGNodeRef item, int i, int n) {
        YGNodeStyleSetOrder(item, shuffled(i, n));
      });
  all["lanes-baseline"] = lanes(
      [](YGNodeRef root, int n) {
        tenColumns(root, n);
        YGNodeStyleSetAlignItems(root, YGAlignBaseline);
      },
      [](YGNodeRef item, int i, int) {
        YGNodeStyleSetHeight(item, static_cast<float>(10 + i % 3));
      });
  all["lanes-absolute"] =
      lanes(tenColumns, [](YGNodeRef item, int i, int) {
        YGNodeStyleSetPositionType(item, YGPositionTypeAbsolute);
        YGNodeStyleSetGridColumnStart(item, 1 + i % 10);
      });

#ifndef UPSTREAM
  const auto depth = [](Build build) {
    return [=](int n) {
      Tree tree = build(n);
      tree.depth = true;
      YGNodeStyleSetDepth(tree.root, 100);
      return tree;
    };
  };
  all["depth-row"] = depth(flex(row, wrap, 100, 10, [](YGNodeRef item, int, int) {
    YGNodeStyleSetDepth(item, 10);
  }));
  all["depth-absolute"] = depth(all["flex-absolute"]);
  all["depth-grid"] = depth(all["grid-implicit-rows"]);
#endif
  return all;
}

void calculate(const Tree& tree) {
#ifndef UPSTREAM
  if (tree.depth) {
    YGNodeCalculateLayout3D(
        tree.root, YGUndefined, YGUndefined, YGUndefined, YGDirectionLTR);
    return;
  }
#endif
  YGNodeCalculateLayout(tree.root, YGUndefined, YGUndefined, YGDirectionLTR);
}

void run(const Build& build, int n) {
  const Tree tree = build(n);
  measure("new", n, [&] { calculate(tree); });
  if (YGNodeHasMeasureFunc(tree.leaf)) {
    YGNodeMarkDirty(tree.leaf);
  } else {
    YGNodeStyleSetHeight(tree.leaf, 11);
  }
  measure("relayout", n, [&] { calculate(tree); });
  const YGValue width = YGNodeStyleGetWidth(tree.root);
  if (width.unit == YGUnitPoint) {
    YGNodeStyleSetWidth(tree.root, width.value * 0.9f);
  } else {
    YGNodeStyleSetMaxWidth(tree.root, 900);
    YGNodeStyleSetPadding(tree.root, YGEdgeLeft, 1);
  }
  measure("width", n, [&] { calculate(tree); });
  YGNodeFreeRecursive(tree.root);
}

// A laid out wrapping row of n boxes, for the operations
Tree wide(int n) {
  Tree tree = flex(YGFlexDirectionRow, YGWrapWrap, 100, 10)(n);
  calculate(tree);
  return tree;
}

std::vector<YGNodeRef> childrenOf(YGNodeRef root) {
  std::vector<YGNodeRef> children;
  for (size_t i = 0; i < YGNodeGetChildCount(root); i++) {
    children.push_back(YGNodeGetChild(root, i));
  }
  return children;
}

std::map<std::string, std::function<void(int)>> operations() {
  std::map<std::string, std::function<void(int)>> all;
  const auto insert = [](int n, bool front) {
    const Tree tree = flexRoot(YGFlexDirectionRow, YGWrapWrap);
    std::vector<YGNodeRef> children;
    for (int i = 0; i < n; i++) {
      children.push_back(node());
    }
    measure(front ? "insert-front" : "insert-back", n, [&] {
      for (const YGNodeRef child : children) {
        YGNodeInsertChild(
            tree.root,
            child,
            front ? 0 : YGNodeGetChildCount(tree.root));
      }
    });
    YGNodeFreeRecursive(tree.root);
  };
  all["op-insert-back"] = [=](int n) { insert(n, false); };
  all["op-insert-front"] = [=](int n) { insert(n, true); };
  const auto remove = [](int n, bool front) {
    const Tree tree = wide(n);
    const std::vector<YGNodeRef> children = childrenOf(tree.root);
    measure(front ? "remove-front" : "remove-back", n, [&] {
      for (int i = 0; i < n; i++) {
        YGNodeRemoveChild(tree.root, children[front ? i : n - 1 - i]);
      }
    });
    for (const YGNodeRef child : children) {
      YGNodeFree(child);
    }
    YGNodeFree(tree.root);
  };
  all["op-remove-front"] = [=](int n) { remove(n, true); };
  all["op-remove-back"] = [=](int n) { remove(n, false); };
  all["op-remove-all"] = [](int n) {
    const Tree tree = wide(n);
    const std::vector<YGNodeRef> children = childrenOf(tree.root);
    measure("remove-all", n, [&] { YGNodeRemoveAllChildren(tree.root); });
    for (const YGNodeRef child : children) {
      YGNodeFree(child);
    }
    YGNodeFree(tree.root);
  };
  all["op-swap-each"] = [](int n) {
    const Tree tree = wide(n);
    const std::vector<YGNodeRef> children = childrenOf(tree.root);
    std::vector<YGNodeRef> clones;
    for (const YGNodeRef child : children) {
      clones.push_back(YGNodeClone(child));
    }
    measure("swap-each", n, [&] {
      for (int i = 0; i < n; i++) {
        YGNodeSwapChild(tree.root, clones[i], static_cast<size_t>(i));
      }
    });
    // The originals first: original Yoga leaves them pointing at the root
    for (const YGNodeRef child : children) {
      YGNodeFree(child);
    }
    YGNodeFreeRecursive(tree.root);
  };
  all["op-set-children-reversed"] = [](int n) {
    const Tree tree = wide(n);
    std::vector<YGNodeRef> children = childrenOf(tree.root);
    std::reverse(children.begin(), children.end());
    measure("set-children", n, [&] {
      YGNodeSetChildren(tree.root, children.data(), children.size());
    });
    YGNodeFreeRecursive(tree.root);
  };
  all["op-free-recursive"] = [](int n) {
    const Tree tree = wide(n);
    measure("free-recursive", n, [&] { YGNodeFreeRecursive(tree.root); });
  };
  all["op-clone-layout"] = [](int n) {
    const Tree tree = wide(n);
    YGNodeRef clone = nullptr;
    measure("clone", n, [&] { clone = YGNodeClone(tree.root); });
    YGNodeStyleSetWidth(clone, 900);
    measure("clone-new-width", n, [&] {
      YGNodeCalculateLayout(clone, YGUndefined, YGUndefined, YGDirectionLTR);
    });
    YGNodeFreeRecursive(clone);
    YGNodeFreeRecursive(tree.root);
  };
  // A list updated through clones: one item cloned and changed in a clone of
  // the list, as React does for each update
  all["op-clone-one-item"] = [](int n) {
    const Tree tree = wide(n);
    YGNodeRef clone = nullptr;
    measure("clone-one-item", n, [&] {
      clone = YGNodeClone(tree.root);
      const YGNodeRef item =
          YGNodeClone(YGNodeGetChild(clone, static_cast<size_t>(n / 2)));
      YGNodeStyleSetHeight(item, 11);
      YGNodeSwapChild(clone, item, static_cast<size_t>(n / 2));
      YGNodeCalculateLayout(clone, YGUndefined, YGUndefined, YGDirectionLTR);
    });
    YGNodeFreeRecursive(clone);
    YGNodeFreeRecursive(tree.root);
  };
  all["op-config-scale"] = [](int n) {
    const Tree tree = wide(n);
    YGConfigSetPointScaleFactor(config, 2);
    measure("config-scale", n, [&] { calculate(tree); });
    YGNodeFreeRecursive(tree.root);
  };
  all["op-config-errata"] = [](int n) {
    const Tree tree = wide(n);
    YGConfigSetErrata(config, YGErrataClassic);
    measure("config-errata", n, [&] { calculate(tree); });
    YGNodeFreeRecursive(tree.root);
  };
  all["op-reorder-one"] = [](int n) {
    const Tree tree = wide(n);
    const YGNodeRef last =
        YGNodeGetChild(tree.root, static_cast<size_t>(n - 1));
    YGNodeStyleSetOrder(last, -1);
    measure("order-new", n, [&] { calculate(tree); });
    YGNodeStyleSetOrder(last, -2);
    measure("order-again", n, [&] { calculate(tree); });
    YGNodeFreeRecursive(tree.root);
  };
  return all;
}

} // namespace

int main(int argc, char** argv) {
  config = YGConfigNew();
  YGConfigSetErrata(config, YGErrataNone);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, true);
  const auto builds = layouts();
  const auto ops = operations();
  if (argc < 3) {
    for (const auto& [name, build] : builds) {
      std::printf("%s\n", name.c_str());
    }
    for (const auto& [name, op] : ops) {
      std::printf("%s\n", name.c_str());
    }
    return 0;
  }
  Counter instructionCounter{PERF_COUNT_HW_INSTRUCTIONS};
  Counter cycleCounter{PERF_COUNT_HW_CPU_CYCLES};
  instructions = &instructionCounter;
  cycles = &cycleCounter;
  const int n = std::atoi(argv[2]);
  if (const auto build = builds.find(argv[1]); build != builds.end()) {
    run(build->second, n);
  } else if (const auto op = ops.find(argv[1]); op != ops.end()) {
    op->second(n);
  } else {
    std::fprintf(stderr, "no scenario %s\n", argv[1]);
    return 1;
  }
  return 0;
}
