/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <yoga/Yoga.h>

#define BASE_TREE_COUNT 240
#define EXTENDED_TREE_COUNT 240
#define TREE_COUNT (BASE_TREE_COUNT + EXTENDED_TREE_COUNT)
#define MAX_NODES 48
#define MIN_GRID_NODES 8
#define REPORTED_NON_FINITE 20
#define SEED UINT64_C(0x6e61636172)
#define DEPTH_TREE_COUNT 240
#define DEPTH_SEED UINT64_C(0x6465707468)

#define FEATURE_LIST(X)                                               \
  X(DIRECTION, "direction")                                           \
  X(FLEX_DIRECTION, "flex-direction")                                 \
  X(FLEX_WRAP, "flex-wrap")                                           \
  X(JUSTIFY_CONTENT, "justify-content")                               \
  X(ALIGN_ITEMS, "align-items")                                       \
  X(ALIGN_SELF, "align-self")                                         \
  X(ALIGN_CONTENT, "align-content")                                   \
  X(ALIGN_BASELINE, "align-baseline")                                 \
  X(FLEX_GROW, "flex-grow")                                           \
  X(FLEX_SHRINK, "flex-shrink")                                       \
  X(FLEX_BASIS, "flex-basis")                                         \
  X(FLEX_BASIS_PERCENT, "flex-basis-percent")                         \
  X(SIZE, "size")                                                     \
  X(SIZE_PERCENT, "size-percent")                                     \
  X(MIN_SIZE, "min-size")                                             \
  X(MIN_PERCENT, "min-percent")                                       \
  X(MAX_SIZE, "max-size")                                             \
  X(MAX_PERCENT, "max-percent")                                       \
  X(MIN_MAX_KEYWORD, "min-max-keyword")                               \
  X(ASPECT_RATIO, "aspect-ratio")                                     \
  X(BOX_SIZING, "box-sizing")                                         \
  X(OVERFLOW, "overflow")                                             \
  X(POSITION_ABSOLUTE, "position-absolute")                           \
  X(POSITION_STATIC, "position-static")                               \
  X(POSITION_RELATIVE_INSETS, "position-relative-insets")             \
  X(INSET_PHYSICAL, "inset-left-top-right-bottom")                    \
  X(INSET_START_END, "inset-start-end")                               \
  X(INSET_COMPOUND, "inset-horizontal-vertical-all")                  \
  X(MARGIN, "margin")                                                 \
  X(MARGIN_AUTO, "margin-auto")                                       \
  X(PADDING, "padding")                                               \
  X(BORDER, "border")                                                 \
  X(GAP, "gap")                                                       \
  X(GAP_PERCENT, "gap-percent")                                       \
  X(DISPLAY_NONE, "display-none")                                     \
  X(DISPLAY_CONTENTS, "display-contents")                             \
  X(DISPLAY_GRID_LANES, "display-grid-lanes")                         \
  X(BASELINE_FUNC, "baseline-func")                                   \
  X(MEASURE, "measure")                                               \
  X(GRID_CONTAINER, "grid-container")                                 \
  X(GRID_TRACKS, "grid-tracks")                                       \
  X(GRID_TRACK_MINMAX, "grid-track-minmax")                           \
  X(GRID_AUTO_TRACKS, "grid-auto-tracks")                             \
  X(GRID_AUTO_REPEAT, "grid-auto-repeat")                             \
  X(GRID_AUTO_FLOW, "grid-auto-flow")                                 \
  X(GRID_TEMPLATE_AREAS, "grid-template-areas")                       \
  X(GRID_AREA, "grid-area")                                           \
  X(GRID_LINE, "grid-line")                                           \
  X(GRID_SPAN, "grid-span")                                           \
  X(GRID_AUTO_PLACEMENT, "grid-auto-placement")                       \
  X(WEB_DEFAULTS, "web-defaults")                                     \
  X(POINT_SCALE, "point-scale")                                       \
  X(ERRATA, "errata")                                                 \
  X(EXP_WEB_FLEX_BASIS, "exp-web-flex-basis")                         \
  X(EXP_FIX_FLEX_BASIS_FIT_CONTENT, "exp-fix-flex-basis-fit-content") \
  X(EXP_GRID_LANES, "exp-grid-lanes")

#define FEATURE_ENUM(id, name) F_##id,
#define FEATURE_NAME(id, name) name,

enum Feature { FEATURE_LIST(FEATURE_ENUM) F_COUNT };

typedef char FEATURES_FIT_IN_MASK[F_COUNT <= 64 ? 1 : -1];

static const char* const FEATURE_NAMES[F_COUNT] = {FEATURE_LIST(FEATURE_NAME)};

static const float POINT_SCALES[5] = {1.0f, 1.5f, 2.0f, 2.625f, 3.0f};

typedef struct {
  uint32_t state[8];
  uint8_t block[64];
  size_t used;
  uint64_t bits;
} Sha256;

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

static uint32_t rotr(uint32_t x, unsigned n) {
  return (x >> n) | (x << (32 - n));
}

static void sha256_init(Sha256* s) {
  static const uint32_t H0[8] = {
      0x6a09e667,
      0xbb67ae85,
      0x3c6ef372,
      0xa54ff53a,
      0x510e527f,
      0x9b05688c,
      0x1f83d9ab,
      0x5be0cd19};
  memcpy(s->state, H0, sizeof H0);
  s->used = 0;
  s->bits = 0;
}

static void sha256_block(Sha256* s, const uint8_t* p) {
  uint32_t w[64];
  uint32_t a, b, c, d, e, f, g, h;
  unsigned i;

  for (i = 0; i < 16; i++) {
    w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 |
        (uint32_t)p[4 * i + 2] << 8 | (uint32_t)p[4 * i + 3];
  }
  for (i = 16; i < 64; i++) {
    uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }

  a = s->state[0];
  b = s->state[1];
  c = s->state[2];
  d = s->state[3];
  e = s->state[4];
  f = s->state[5];
  g = s->state[6];
  h = s->state[7];
  for (i = 0; i < 64; i++) {
    uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) +
        ((e & f) ^ (~e & g)) + K[i] + w[i];
    uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) +
        ((a & b) ^ (a & c) ^ (b & c));
    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }

  s->state[0] += a;
  s->state[1] += b;
  s->state[2] += c;
  s->state[3] += d;
  s->state[4] += e;
  s->state[5] += f;
  s->state[6] += g;
  s->state[7] += h;
}

static void sha256_update(Sha256* s, const void* data, size_t len) {
  const uint8_t* p = data;
  while (len--) {
    s->block[s->used++] = *p++;
    if (s->used == 64) {
      sha256_block(s, s->block);
      s->bits += 512;
      s->used = 0;
    }
  }
}

static void sha256_final(Sha256* s, uint8_t out[32]) {
  uint64_t bits = s->bits + 8 * (uint64_t)s->used;
  size_t i;

  s->block[s->used++] = 0x80;
  if (s->used > 56) {
    memset(s->block + s->used, 0, 64 - s->used);
    sha256_block(s, s->block);
    s->used = 0;
  }
  memset(s->block + s->used, 0, 56 - s->used);
  for (i = 0; i < 8; i++) {
    s->block[56 + i] = (uint8_t)(bits >> (56 - 8 * i));
  }
  sha256_block(s, s->block);
  for (i = 0; i < 8; i++) {
    out[4 * i] = (uint8_t)(s->state[i] >> 24);
    out[4 * i + 1] = (uint8_t)(s->state[i] >> 16);
    out[4 * i + 2] = (uint8_t)(s->state[i] >> 8);
    out[4 * i + 3] = (uint8_t)s->state[i];
  }
}

static void sha256_float(Sha256* s, float value) {
  uint32_t bits;
  uint8_t b[4];
  memcpy(&bits, &value, sizeof bits);
  if (isnan(value)) {
    bits = UINT32_C(0x7fc00000);
  }
  b[0] = (uint8_t)bits;
  b[1] = (uint8_t)(bits >> 8);
  b[2] = (uint8_t)(bits >> 16);
  b[3] = (uint8_t)(bits >> 24);
  sha256_update(s, b, sizeof b);
}

static void to_hex(const uint8_t* digest, char* hex) {
  static const char DIGITS[] = "0123456789abcdef";
  unsigned i;
  for (i = 0; i < 32; i++) {
    hex[2 * i] = DIGITS[digest[i] >> 4];
    hex[2 * i + 1] = DIGITS[digest[i] & 15];
  }
  hex[64] = '\0';
}

static int sha256_selftest(void) {
  static const char* const MESSAGES[2] = {
      "abc", "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"};
  static const char* const DIGESTS[2] = {
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
      "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"};
  unsigned i;
  for (i = 0; i < 2; i++) {
    Sha256 s;
    uint8_t digest[32];
    char hex[65];
    sha256_init(&s);
    sha256_update(&s, MESSAGES[i], strlen(MESSAGES[i]));
    sha256_final(&s, digest);
    to_hex(digest, hex);
    if (strcmp(hex, DIGESTS[i]) != 0) {
      return 0;
    }
  }
  return 1;
}

static uint64_t next_random(uint64_t* state) {
  uint64_t z = (*state += UINT64_C(0x9e3779b97f4a7c15));
  z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
  z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
  return z ^ (z >> 31);
}

static unsigned pick(uint64_t* state, unsigned n) {
  return (unsigned)(next_random(state) % n);
}

static float whole(uint64_t* state, unsigned n) {
  return (float)pick(state, n);
}

static float quarter(uint64_t* state, unsigned n) {
  return (float)pick(state, n) / 4.0f;
}

static uint64_t bit(int on, unsigned feature) {
  return on ? UINT64_C(1) << feature : 0;
}

static bool differs_float(float a, float b) {
  return a != b && !(isnan(a) && isnan(b));
}

static bool differs_value(YGValue a, YGValue b) {
  return a.unit != b.unit || differs_float(a.value, b.value);
}

typedef struct {
  unsigned chars;
  float charWidth;
  float lineHeight;
} Leaf;

typedef struct {
  YGNodeRef nodes[MAX_NODES];
  Leaf leaves[MAX_NODES];
  unsigned parent[MAX_NODES];
  int areas[MAX_NODES];
  uint64_t marks[MAX_NODES];
} Tree;

typedef struct {
  bool grid;
  bool baseline;
  bool gridLanes;
} Plan;

static YGSize measure(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  const Leaf* leaf = YGNodeGetContext(node);
  float natural = (float)leaf->chars * leaf->charWidth;
  float fit;
  unsigned perLine;
  unsigned lines;
  YGSize size;

  size.width = natural;
  if (widthMode == YGMeasureModeExactly ||
      (widthMode == YGMeasureModeAtMost && natural > width)) {
    size.width = width;
  }
  fit = size.width / leaf->charWidth;
  perLine = fit >= 1.0f ? (unsigned)fit : 1u;
  lines = (leaf->chars + perLine - 1) / perLine;
  size.height = heightMode == YGMeasureModeExactly
      ? height
      : (float)lines * leaf->lineHeight;
  return size;
}

static float baseline_ascent(YGNodeConstRef node, float width, float height) {
  (void)node;
  (void)width;
  return height > 0.0f ? height * 0.75f : 0.0f;
}

struct Axis {
  void (*size)(YGNodeRef, float);
  void (*sizePercent)(YGNodeRef, float);
  void (*sizeAuto)(YGNodeRef);
  void (*minSize)(YGNodeRef, float);
  void (*minPercent)(YGNodeRef, float);
  void (*maxSize)(YGNodeRef, float);
  void (*maxPercent)(YGNodeRef, float);
};

static const struct Axis WIDTH = {
    YGNodeStyleSetWidth,
    YGNodeStyleSetWidthPercent,
    YGNodeStyleSetWidthAuto,
    YGNodeStyleSetMinWidth,
    YGNodeStyleSetMinWidthPercent,
    YGNodeStyleSetMaxWidth,
    YGNodeStyleSetMaxWidthPercent};

static const struct Axis HEIGHT = {
    YGNodeStyleSetHeight,
    YGNodeStyleSetHeightPercent,
    YGNodeStyleSetHeightAuto,
    YGNodeStyleSetMinHeight,
    YGNodeStyleSetMinHeightPercent,
    YGNodeStyleSetMaxHeight,
    YGNodeStyleSetMaxHeightPercent};

static void axis_style(YGNodeRef node, uint64_t* rng, const struct Axis* axis) {
  unsigned kind = pick(rng, 8);
  if (kind < 4) {
    axis->size(node, whole(rng, 300));
  } else if (kind == 4) {
    axis->sizePercent(node, whole(rng, 100));
  } else if (kind == 5) {
    axis->sizeAuto(node);
  }
  if (pick(rng, 3) == 0) {
    axis->minSize(node, whole(rng, 120));
  }
  if (pick(rng, 4) == 0) {
    axis->minPercent(node, whole(rng, 100));
  }
  if (pick(rng, 3) == 0) {
    axis->maxSize(node, whole(rng, 300));
  }
  if (pick(rng, 4) == 0) {
    axis->maxPercent(node, whole(rng, 100));
  }
}

static const YGEdge EDGES[4] = {
    YGEdgeLeft,
    YGEdgeTop,
    YGEdgeRight,
    YGEdgeBottom};

static const YGEdge EDGES9[9] = {
    YGEdgeLeft,
    YGEdgeTop,
    YGEdgeRight,
    YGEdgeBottom,
    YGEdgeStart,
    YGEdgeEnd,
    YGEdgeHorizontal,
    YGEdgeVertical,
    YGEdgeAll};

static void style(YGNodeRef node, uint64_t* rng) {
  static const YGFlexDirection DIRECTIONS[4] = {
      YGFlexDirectionRow,
      YGFlexDirectionRowReverse,
      YGFlexDirectionColumn,
      YGFlexDirectionColumnReverse};
  static const YGJustify JUSTIFY[6] = {
      YGJustifyFlexStart,
      YGJustifyCenter,
      YGJustifyFlexEnd,
      YGJustifySpaceBetween,
      YGJustifySpaceAround,
      YGJustifySpaceEvenly};
  static const YGAlign ALIGN[6] = {
      YGAlignFlexStart,
      YGAlignCenter,
      YGAlignFlexEnd,
      YGAlignStretch,
      YGAlignSpaceBetween,
      YGAlignBaseline};
  unsigned i;

  YGNodeStyleSetDirection(
      node, pick(rng, 4) == 0 ? YGDirectionRTL : YGDirectionInherit);
  YGNodeStyleSetFlexDirection(node, DIRECTIONS[pick(rng, 4)]);
  YGNodeStyleSetFlexWrap(node, pick(rng, 3) == 0 ? YGWrapWrap : YGWrapNoWrap);
  YGNodeStyleSetJustifyContent(node, JUSTIFY[pick(rng, 6)]);
  YGNodeStyleSetAlignItems(node, ALIGN[pick(rng, 6)]);
  YGNodeStyleSetAlignSelf(node, ALIGN[pick(rng, 6)]);
  YGNodeStyleSetAlignContent(node, ALIGN[pick(rng, 6)]);
  YGNodeStyleSetFlexGrow(node, whole(rng, 3));
  YGNodeStyleSetFlexShrink(node, whole(rng, 3));
  if (pick(rng, 3) == 0) {
    YGNodeStyleSetFlexBasis(node, whole(rng, 200));
  } else if (pick(rng, 4) == 0) {
    YGNodeStyleSetFlexBasisPercent(node, whole(rng, 100));
  }
  axis_style(node, rng, &WIDTH);
  axis_style(node, rng, &HEIGHT);
  if (pick(rng, 4) == 0) {
    YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
  }
  for (i = 0; i < 4; i++) {
    if (pick(rng, 4) == 0) {
      YGNodeStyleSetPosition(node, EDGES[i], quarter(rng, 400));
    }
    if (pick(rng, 3) == 0) {
      YGNodeStyleSetMargin(node, EDGES[i], quarter(rng, 80));
    }
    if (pick(rng, 4) == 0) {
      YGNodeStyleSetPadding(node, EDGES[i], quarter(rng, 40));
    }
    if (pick(rng, 5) == 0) {
      YGNodeStyleSetBorder(node, EDGES[i], whole(rng, 4));
    }
  }
  if (pick(rng, 3) == 0) {
    YGNodeStyleSetGap(node, YGGutterRow, quarter(rng, 40));
  }
  if (pick(rng, 3) == 0) {
    YGNodeStyleSetGap(node, YGGutterColumn, quarter(rng, 40));
  }
  if (pick(rng, 6) == 0) {
    YGNodeStyleSetGapPercent(node, YGGutterAll, whole(rng, 30));
  }
  if (pick(rng, 3) == 0) {
    float numerator = 1.0f + whole(rng, 4);
    float denominator = 1.0f + whole(rng, 3);
    YGNodeStyleSetAspectRatio(node, numerator / denominator);
  }
}

static unsigned
build(uint64_t* rng, YGConfigRef config, Tree* tree, unsigned minCount) {
  unsigned count = minCount + pick(rng, MAX_NODES - minCount + 1);
  unsigned inner[MAX_NODES];
  unsigned innerCount = 0;
  unsigned i;

  for (i = 0; i < count; i++) {
    YGNodeRef node = YGNodeNewWithConfig(config);
    int leaf = i > 0 && pick(rng, 4) == 0;
    tree->nodes[i] = node;
    tree->areas[i] = -1;
    tree->marks[i] = 0;
    style(node, rng);
    if (leaf) {
      Leaf* data = &tree->leaves[i];
      data->chars = 1 + pick(rng, 60);
      data->charWidth = (1.0f + whole(rng, 40)) / 4.0f;
      data->lineHeight = (1.0f + whole(rng, 40)) / 2.0f;
      YGNodeSetContext(node, data);
      YGNodeSetMeasureFunc(node, measure);
    }
    if (i > 0) {
      unsigned parent = inner[pick(rng, innerCount)];
      tree->parent[i] = parent;
      YGNodeInsertChild(
          tree->nodes[parent], node, YGNodeGetChildCount(tree->nodes[parent]));
    }
    if (!leaf) {
      inner[innerCount++] = i;
    }
  }
  return count;
}

static YGErrata g_errataOr = YGErrataNone;

static Plan plan_extended(uint64_t* rng, YGConfigRef config) {
  static const YGErrata ERRATA[16] = {
      YGErrataNone,
      YGErrataClassic,
      YGErrataAll,
      YGErrataStretchFlexBasis,
      YGErrataAbsolutePositionWithoutInsetsExcludesPadding,
      YGErrataAbsolutePercentAgainstInnerSize,
      YGErrataMinSizeUndefinedInsteadOfAuto,
      YGErrataFlexFirstPassUsesRunningTotals,
      YGErrataFitContentRowKeepsMaxContentWidth,
      YGErrataPercentHeightAgainstIndefiniteOwner,
      YGErrataFlexItemPercentMinMaxAgainstContainerOwner,
      YGErrataFlexFromClampedFlexBasis,
      YGErrataContentSizedPercentWidthUnresolved,
      YGErrataFlexAspectRatioUsesBorderBox,
      YGErrataFlexAspectRatioOverridesCrossSize,
      YGErrataFlexFactorSumBelowOneIgnored};
  Plan plan;

  plan.grid = pick(rng, 2) == 0;
  plan.baseline = pick(rng, 2) == 0;
  plan.gridLanes = pick(rng, 3) == 0;
  YGConfigSetErrata(config, ERRATA[pick(rng, 16)] | g_errataOr);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureWebFlexBasis, pick(rng, 3) == 0);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureFixFlexBasisFitContent, pick(rng, 3) == 0);
  YGConfigSetExperimentalFeatureEnabled(
      config, YGExperimentalFeatureGridLanes, plan.gridLanes);
  return plan;
}

typedef void (*KeywordSetter)(YGNodeRef);

static const KeywordSetter KEYWORDS[12] = {
    YGNodeStyleSetMinWidthMaxContent,
    YGNodeStyleSetMinWidthFitContent,
    YGNodeStyleSetMinWidthStretch,
    YGNodeStyleSetMinHeightMaxContent,
    YGNodeStyleSetMinHeightFitContent,
    YGNodeStyleSetMinHeightStretch,
    YGNodeStyleSetMaxWidthMaxContent,
    YGNodeStyleSetMaxWidthFitContent,
    YGNodeStyleSetMaxWidthStretch,
    YGNodeStyleSetMaxHeightMaxContent,
    YGNodeStyleSetMaxHeightFitContent,
    YGNodeStyleSetMaxHeightStretch};

static const YGOverflow OVERFLOWS[3] = {
    YGOverflowHidden,
    YGOverflowScroll,
    YGOverflowClip};

static void
extend(uint64_t* rng, Tree* tree, unsigned count, const Plan* plan) {
  unsigned i;
  unsigned k;

  for (i = 0; i < count; i++) {
    YGNodeRef node = tree->nodes[i];
    unsigned d;

    if (i > 0) {
      d = pick(rng, 8);
      if (d == 0) {
        YGNodeStyleSetDisplay(node, YGDisplayNone);
      } else if (d == 1) {
        YGNodeStyleSetDisplay(node, YGDisplayContents);
      }
      if (pick(rng, 4) == 0) {
        YGNodeStyleSetPositionType(node, YGPositionTypeStatic);
      }
    }
    if (pick(rng, 4) == 0) {
      YGNodeStyleSetMarginAuto(node, EDGES9[pick(rng, 9)]);
    }
    for (k = pick(rng, 3); k > 0; k--) {
      unsigned edge = pick(rng, 9);
      YGNodeStyleSetPosition(node, EDGES9[edge], quarter(rng, 400));
    }
    if (pick(rng, 3) == 0) {
      YGNodeStyleSetBoxSizing(node, YGBoxSizingContentBox);
    }
    if (pick(rng, 3) == 0) {
      YGNodeStyleSetOverflow(node, OVERFLOWS[pick(rng, 3)]);
    }
    if (pick(rng, 4) == 0) {
      KEYWORDS[pick(rng, 12)](node);
    }
    if (plan->baseline) {
      if (pick(rng, 2) == 0) {
        YGNodeSetBaselineFunc(node, baseline_ascent);
      }
      if (pick(rng, 2) == 0) {
        YGNodeStyleSetAlignSelf(node, YGAlignBaseline);
      }
      if (pick(rng, 2) == 0) {
        YGNodeStyleSetAlignItems(node, YGAlignBaseline);
      }
    }
    if (plan->gridLanes && YGNodeGetChildCount(node) > 0 &&
        YGNodeStyleGetDisplay(node) == YGDisplayFlex && pick(rng, 2) == 0) {
      YGNodeStyleSetDisplay(node, YGDisplayGridLanes);
    }
  }
}

struct GridAxis {
  void (*count)(YGNodeRef, size_t);
  void (*track)(YGNodeRef, size_t, YGGridTrackType, float);
  void (*trackMinMax)(
      YGNodeRef,
      size_t,
      YGGridTrackType,
      float,
      YGGridTrackType,
      float);
  void (*repeat)(YGNodeRef, YGGridAutoRepeat, size_t, size_t);
  void (*autoCount)(YGNodeRef, size_t);
  void (*autoTrack)(YGNodeRef, size_t, YGGridTrackType, float);
  void (*autoTrackMinMax)(
      YGNodeRef,
      size_t,
      YGGridTrackType,
      float,
      YGGridTrackType,
      float);
};

static const struct GridAxis GRID_COLUMNS = {
    YGNodeStyleSetGridTemplateColumnsCount,
    YGNodeStyleSetGridTemplateColumn,
    YGNodeStyleSetGridTemplateColumnMinMax,
    YGNodeStyleSetGridTemplateColumnsAutoRepeat,
    YGNodeStyleSetGridAutoColumnsCount,
    YGNodeStyleSetGridAutoColumn,
    YGNodeStyleSetGridAutoColumnMinMax};

static const struct GridAxis GRID_ROWS = {
    YGNodeStyleSetGridTemplateRowsCount,
    YGNodeStyleSetGridTemplateRow,
    YGNodeStyleSetGridTemplateRowMinMax,
    YGNodeStyleSetGridTemplateRowsAutoRepeat,
    YGNodeStyleSetGridAutoRowsCount,
    YGNodeStyleSetGridAutoRow,
    YGNodeStyleSetGridAutoRowMinMax};

struct GridLines {
  void (*start)(YGNodeRef, int);
  void (*startAuto)(YGNodeRef);
  void (*startSpan)(YGNodeRef, int);
  void (*end)(YGNodeRef, int);
  void (*endAuto)(YGNodeRef);
  void (*endSpan)(YGNodeRef, int);
};

static const struct GridLines GRID_COLUMN_LINES = {
    YGNodeStyleSetGridColumnStart,
    YGNodeStyleSetGridColumnStartAuto,
    YGNodeStyleSetGridColumnStartSpan,
    YGNodeStyleSetGridColumnEnd,
    YGNodeStyleSetGridColumnEndAuto,
    YGNodeStyleSetGridColumnEndSpan};

static const struct GridLines GRID_ROW_LINES = {
    YGNodeStyleSetGridRowStart,
    YGNodeStyleSetGridRowStartAuto,
    YGNodeStyleSetGridRowStartSpan,
    YGNodeStyleSetGridRowEnd,
    YGNodeStyleSetGridRowEndAuto,
    YGNodeStyleSetGridRowEndSpan};

struct GridArea {
  const char* name;
  int rowStart;
  int rowEnd;
  int columnStart;
  int columnEnd;
};

struct GridTemplate {
  unsigned rows;
  unsigned columns;
  unsigned areaCount;
  struct GridArea areas[3];
};

static const struct GridTemplate TEMPLATES[3] = {
    {1, 2, 2, {{"a", 1, 2, 1, 2}, {"b", 1, 2, 2, 3}}},
    {2, 3, 3, {{"h", 1, 2, 1, 4}, {"s", 2, 3, 1, 2}, {"m", 2, 3, 2, 4}}},
    {2, 2, 3, {{"a", 1, 2, 1, 3}, {"b", 2, 3, 1, 2}, {"c", 2, 3, 2, 3}}}};

static const YGGridTrackType TRACK_TYPES[6] = {
    YGGridTrackTypePoints,
    YGGridTrackTypePercent,
    YGGridTrackTypeFr,
    YGGridTrackTypeAuto,
    YGGridTrackTypeMaxContent,
    YGGridTrackTypeFitContent};

static const YGGridTrackType MIN_TYPES[4] = {
    YGGridTrackTypePoints,
    YGGridTrackTypePercent,
    YGGridTrackTypeAuto,
    YGGridTrackTypeMaxContent};

static const YGGridTrackType MAX_TYPES[5] = {
    YGGridTrackTypePoints,
    YGGridTrackTypePercent,
    YGGridTrackTypeFr,
    YGGridTrackTypeAuto,
    YGGridTrackTypeMaxContent};

static float track_value(uint64_t* rng, YGGridTrackType type) {
  switch (type) {
    case YGGridTrackTypePoints:
      return (float)(20 + pick(rng, 180));
    case YGGridTrackTypePercent:
      return (float)(10 + pick(rng, 50));
    case YGGridTrackTypeFr:
      return (float)(1 + pick(rng, 3));
    case YGGridTrackTypeFitContent:
      return (float)(20 + pick(rng, 180));
    default:
      return 0.0f;
  }
}

static uint64_t grid_track(
    uint64_t* rng,
    YGNodeRef node,
    const struct GridAxis* axis,
    bool autoTrack,
    size_t index,
    bool points) {
  if (!points && pick(rng, 3) == 0) {
    YGGridTrackType min = MIN_TYPES[pick(rng, 4)];
    YGGridTrackType max = MAX_TYPES[pick(rng, 5)];
    float minValue = track_value(rng, min);
    float maxValue = track_value(rng, max);
    if (autoTrack) {
      axis->autoTrackMinMax(node, index, min, minValue, max, maxValue);
    } else {
      axis->trackMinMax(node, index, min, minValue, max, maxValue);
    }
    return bit(1, F_GRID_TRACK_MINMAX);
  }
  {
    YGGridTrackType type =
        points ? YGGridTrackTypePoints : TRACK_TYPES[pick(rng, 6)];
    float value = track_value(rng, type);
    if (autoTrack) {
      axis->autoTrack(node, index, type, value);
    } else {
      axis->track(node, index, type, value);
    }
  }
  return 0;
}

static uint64_t grid_tracks(
    uint64_t* rng,
    YGNodeRef node,
    const struct GridAxis* axis,
    unsigned count,
    bool autoTracks) {
  uint64_t marks =
      bit(!autoTracks, F_GRID_TRACKS) | bit(autoTracks, F_GRID_AUTO_TRACKS);
  unsigned repeatStart = count;
  unsigned repeatCount = 0;
  unsigned k;

  if (autoTracks) {
    axis->autoCount(node, count);
  } else {
    axis->count(node, count);
    if (pick(rng, 4) == 0) {
      repeatStart = pick(rng, count);
      repeatCount = 1 + pick(rng, count - repeatStart);
    }
  }
  for (k = 0; k < count; k++) {
    bool points = k >= repeatStart && k < repeatStart + repeatCount;
    marks |= grid_track(rng, node, axis, autoTracks, k, points);
  }
  if (repeatCount > 0) {
    axis->repeat(
        node,
        pick(rng, 2) == 0 ? YGGridAutoRepeatAutoFill : YGGridAutoRepeatAutoFit,
        repeatStart,
        repeatCount);
    marks |= bit(1, F_GRID_AUTO_REPEAT);
  }
  return marks;
}

static uint64_t grid_container(uint64_t* rng, YGNodeRef node, int* area) {
  uint64_t marks =
      grid_tracks(rng, node, &GRID_COLUMNS, 1 + pick(rng, 4), false);
  unsigned rows = 1 + pick(rng, 3);
  unsigned templateIndex = pick(rng, 4);
  static const YGGridAutoFlow FLOWS[4] = {
      YGGridAutoFlowRow,
      YGGridAutoFlowRowDense,
      YGGridAutoFlowColumn,
      YGGridAutoFlowColumnDense};

  marks |= grid_tracks(rng, node, &GRID_ROWS, rows, false);
  if (pick(rng, 3) == 0) {
    marks |= grid_tracks(rng, node, &GRID_COLUMNS, 1 + pick(rng, 2), true);
  }
  if (pick(rng, 3) == 0) {
    marks |= grid_tracks(rng, node, &GRID_ROWS, 1 + pick(rng, 2), true);
  }
  YGNodeStyleSetGridAutoFlow(node, FLOWS[pick(rng, 4)]);
  *area = -1;
  if (templateIndex < 3) {
    const struct GridTemplate* t = &TEMPLATES[templateIndex];
    unsigned k;
    YGNodeStyleSetGridTemplateAreasCount(
        node, t->rows, t->columns, t->areaCount);
    for (k = 0; k < t->areaCount; k++) {
      YGNodeStyleSetGridTemplateArea(
          node,
          k,
          t->areas[k].name,
          t->areas[k].rowStart,
          t->areas[k].rowEnd,
          t->areas[k].columnStart,
          t->areas[k].columnEnd);
    }
    *area = (int)templateIndex;
    marks |= bit(1, F_GRID_TEMPLATE_AREAS);
  }
  return marks;
}

static unsigned axis_kind(uint64_t* rng) {
  unsigned kind = pick(rng, 10);
  return kind < 4 ? 0 : kind - 3;
}

static uint64_t place_axis(
    uint64_t* rng,
    YGNodeRef node,
    const struct GridLines* lines,
    unsigned kind) {
  int start;
  int span;
  int end;
  switch (kind) {
    case 1:
      start = 1 + (int)pick(rng, 4);
      lines->start(node, start);
      lines->endAuto(node);
      return bit(1, F_GRID_LINE);
    case 2:
      span = 1 + (int)pick(rng, 3);
      lines->startAuto(node);
      lines->endSpan(node, span);
      return bit(1, F_GRID_SPAN);
    case 3:
      span = 1 + (int)pick(rng, 3);
      lines->startSpan(node, span);
      lines->endAuto(node);
      return bit(1, F_GRID_SPAN);
    case 4:
      start = 1 + (int)pick(rng, 4);
      end = start + 1 + (int)pick(rng, 3);
      lines->start(node, start);
      lines->end(node, end);
      return bit(1, F_GRID_LINE);
    case 5:
      start = 1 + (int)pick(rng, 3);
      span = 1 + (int)pick(rng, 3);
      lines->start(node, start);
      lines->endSpan(node, span);
      return bit(1, F_GRID_LINE) | bit(1, F_GRID_SPAN);
    case 6:
      lines->start(node, -1);
      lines->endAuto(node);
      return bit(1, F_GRID_LINE);
    default:
      return 0;
  }
}

static uint64_t grid_item(uint64_t* rng, YGNodeRef node, int area) {
  uint64_t marks = 0;
  unsigned column;
  unsigned row;

  if (area >= 0 && pick(rng, 3) == 0) {
    const struct GridTemplate* t = &TEMPLATES[area];
    unsigned k = pick(rng, t->areaCount + 1);
    YGNodeStyleSetGridArea(
        node, k == t->areaCount ? "missing" : t->areas[k].name);
    return bit(1, F_GRID_AREA);
  }
  column = axis_kind(rng);
  row = axis_kind(rng);
  marks |= place_axis(rng, node, &GRID_COLUMN_LINES, column);
  marks |= place_axis(rng, node, &GRID_ROW_LINES, row);
  marks |= bit(column == 0 && row == 0, F_GRID_AUTO_PLACEMENT);
  return marks;
}

static void grid_pass(uint64_t* rng, Tree* tree, unsigned count) {
  unsigned i;
  unsigned j;

  for (i = 0; i < count; i++) {
    YGNodeRef node = tree->nodes[i];
    int area = -1;

    if (YGNodeGetChildCount(node) == 0 ||
        YGNodeStyleGetDisplay(node) != YGDisplayFlex) {
      continue;
    }
    if (i > 0 && pick(rng, 2) == 0) {
      continue;
    }
    YGNodeStyleSetDisplay(node, YGDisplayGrid);
    tree->marks[i] |= grid_container(rng, node, &area);
    tree->areas[i] = area;
    for (j = 1; j < count; j++) {
      if (tree->parent[j] == i) {
        tree->marks[j] |= grid_item(rng, tree->nodes[j], area);
      }
    }
  }
}

static void
extend_tree(uint64_t* rng, Tree* tree, unsigned count, const Plan* plan) {
  extend(rng, tree, count, plan);
  if (plan->grid) {
    grid_pass(rng, tree, count);
  }
}

static uint64_t length_marks(
    YGValue value,
    YGValue initial,
    unsigned points,
    unsigned percent,
    int keyword) {
  if (!differs_value(value, initial)) {
    return 0;
  }
  switch (value.unit) {
    case YGUnitPoint:
      return bit(1, points);
    case YGUnitPercent:
      return bit(1, percent);
    case YGUnitMaxContent:
    case YGUnitFitContent:
    case YGUnitStretch:
      return bit(keyword, F_MIN_MAX_KEYWORD);
    default:
      return 0;
  }
}

static uint64_t node_marks(YGNodeConstRef node, YGNodeConstRef fresh) {
  static const YGGutter GUTTERS[3] = {YGGutterColumn, YGGutterRow, YGGutterAll};
  uint64_t marks = 0;
  bool insets = false;
  YGPositionType positionType = YGNodeStyleGetPositionType(node);
  YGDisplay display = YGNodeStyleGetDisplay(node);
  unsigned i;
  unsigned g;

  marks |=
      bit(YGNodeStyleGetDirection(node) != YGNodeStyleGetDirection(fresh),
          F_DIRECTION);
  marks |= bit(
      YGNodeStyleGetFlexDirection(node) != YGNodeStyleGetFlexDirection(fresh),
      F_FLEX_DIRECTION);
  marks |=
      bit(YGNodeStyleGetFlexWrap(node) != YGNodeStyleGetFlexWrap(fresh),
          F_FLEX_WRAP);
  marks |= bit(
      YGNodeStyleGetJustifyContent(node) != YGNodeStyleGetJustifyContent(fresh),
      F_JUSTIFY_CONTENT);
  marks |=
      bit(YGNodeStyleGetAlignItems(node) != YGNodeStyleGetAlignItems(fresh),
          F_ALIGN_ITEMS);
  marks |=
      bit(YGNodeStyleGetAlignSelf(node) != YGNodeStyleGetAlignSelf(fresh),
          F_ALIGN_SELF);
  marks |=
      bit(YGNodeStyleGetAlignContent(node) != YGNodeStyleGetAlignContent(fresh),
          F_ALIGN_CONTENT);
  marks |=
      bit(YGNodeStyleGetAlignItems(node) == YGAlignBaseline ||
              YGNodeStyleGetAlignSelf(node) == YGAlignBaseline ||
              YGNodeStyleGetAlignContent(node) == YGAlignBaseline,
          F_ALIGN_BASELINE);
  marks |=
      bit(differs_float(
              YGNodeStyleGetFlexGrow(node), YGNodeStyleGetFlexGrow(fresh)),
          F_FLEX_GROW);
  marks |=
      bit(differs_float(
              YGNodeStyleGetFlexShrink(node), YGNodeStyleGetFlexShrink(fresh)),
          F_FLEX_SHRINK);
  marks |= length_marks(
      YGNodeStyleGetFlexBasis(node),
      YGNodeStyleGetFlexBasis(fresh),
      F_FLEX_BASIS,
      F_FLEX_BASIS_PERCENT,
      0);
  marks |= length_marks(
      YGNodeStyleGetWidth(node),
      YGNodeStyleGetWidth(fresh),
      F_SIZE,
      F_SIZE_PERCENT,
      0);
  marks |= length_marks(
      YGNodeStyleGetHeight(node),
      YGNodeStyleGetHeight(fresh),
      F_SIZE,
      F_SIZE_PERCENT,
      0);
  marks |= length_marks(
      YGNodeStyleGetMinWidth(node),
      YGNodeStyleGetMinWidth(fresh),
      F_MIN_SIZE,
      F_MIN_PERCENT,
      1);
  marks |= length_marks(
      YGNodeStyleGetMinHeight(node),
      YGNodeStyleGetMinHeight(fresh),
      F_MIN_SIZE,
      F_MIN_PERCENT,
      1);
  marks |= length_marks(
      YGNodeStyleGetMaxWidth(node),
      YGNodeStyleGetMaxWidth(fresh),
      F_MAX_SIZE,
      F_MAX_PERCENT,
      1);
  marks |= length_marks(
      YGNodeStyleGetMaxHeight(node),
      YGNodeStyleGetMaxHeight(fresh),
      F_MAX_SIZE,
      F_MAX_PERCENT,
      1);
  marks |= bit(
      differs_float(
          YGNodeStyleGetAspectRatio(node), YGNodeStyleGetAspectRatio(fresh)),
      F_ASPECT_RATIO);
  marks |=
      bit(YGNodeStyleGetBoxSizing(node) != YGNodeStyleGetBoxSizing(fresh),
          F_BOX_SIZING);
  marks |=
      bit(YGNodeStyleGetOverflow(node) != YGNodeStyleGetOverflow(fresh),
          F_OVERFLOW);
  for (i = 0; i < 9; i++) {
    YGValue margin = YGNodeStyleGetMargin(node, EDGES9[i]);
    YGValue position = YGNodeStyleGetPosition(node, EDGES9[i]);
    YGValue padding = YGNodeStyleGetPadding(node, EDGES9[i]);
    marks |= bit(margin.unit == YGUnitAuto, F_MARGIN_AUTO);
    marks |=
        bit(margin.unit != YGUnitAuto &&
                differs_value(margin, YGNodeStyleGetMargin(fresh, EDGES9[i])),
            F_MARGIN);
    marks |=
        bit(differs_value(padding, YGNodeStyleGetPadding(fresh, EDGES9[i])),
            F_PADDING);
    marks |=
        bit(differs_float(
                YGNodeStyleGetBorder(node, EDGES9[i]),
                YGNodeStyleGetBorder(fresh, EDGES9[i])),
            F_BORDER);
    if (position.unit != YGUnitUndefined) {
      insets = true;
      marks |= bit(i < 4, F_INSET_PHYSICAL);
      marks |= bit(i >= 4 && i < 6, F_INSET_START_END);
      marks |= bit(i >= 6, F_INSET_COMPOUND);
    }
  }
  for (g = 0; g < 3; g++) {
    YGValue gap = YGNodeStyleGetGap(node, GUTTERS[g]);
    marks |=
        bit(gap.unit == YGUnitPercent &&
                differs_value(gap, YGNodeStyleGetGap(fresh, GUTTERS[g])),
            F_GAP_PERCENT);
    marks |=
        bit(gap.unit == YGUnitPoint &&
                differs_value(gap, YGNodeStyleGetGap(fresh, GUTTERS[g])),
            F_GAP);
  }
  marks |= bit(positionType == YGPositionTypeAbsolute, F_POSITION_ABSOLUTE);
  marks |= bit(positionType == YGPositionTypeStatic, F_POSITION_STATIC);
  marks |=
      bit(positionType == YGPositionTypeRelative && insets,
          F_POSITION_RELATIVE_INSETS);
  marks |= bit(display == YGDisplayNone, F_DISPLAY_NONE);
  marks |= bit(display == YGDisplayContents, F_DISPLAY_CONTENTS);
  marks |= bit(display == YGDisplayGridLanes, F_DISPLAY_GRID_LANES);
  marks |= bit(display == YGDisplayGrid, F_GRID_CONTAINER);
  marks |=
      bit(YGNodeStyleGetGridAutoFlow(node) != YGNodeStyleGetGridAutoFlow(fresh),
          F_GRID_AUTO_FLOW);
  marks |= bit(YGNodeHasMeasureFunc(node), F_MEASURE);
  marks |= bit(YGNodeHasBaselineFunc(node), F_BASELINE_FUNC);
  return marks;
}

static uint64_t config_marks(YGConfigRef config, YGErrata initialErrata) {
  return bit(YGConfigGetUseWebDefaults(config), F_WEB_DEFAULTS) |
      bit(YGConfigGetPointScaleFactor(config) != 1.0f, F_POINT_SCALE) |
      bit(YGConfigGetErrata(config) != initialErrata, F_ERRATA) |
      bit(YGConfigIsExperimentalFeatureEnabled(
              config, YGExperimentalFeatureWebFlexBasis),
          F_EXP_WEB_FLEX_BASIS) |
      bit(YGConfigIsExperimentalFeatureEnabled(
              config, YGExperimentalFeatureFixFlexBasisFitContent),
          F_EXP_FIX_FLEX_BASIS_FIT_CONTENT) |
      bit(YGConfigIsExperimentalFeatureEnabled(
              config, YGExperimentalFeatureGridLanes),
          F_EXP_GRID_LANES);
}

static unsigned g_nonFinite;

static void feed_value(
    Sha256* treeHash,
    Sha256* total,
    float value,
    unsigned tree,
    unsigned node,
    const char* field) {
  if (!isfinite(value)) {
    if (g_nonFinite < REPORTED_NON_FINITE) {
      fprintf(
          stderr,
          "nan-or-inf tree %u node %u field %s value %g\n",
          tree,
          node,
          field,
          (double)value);
    }
    g_nonFinite++;
  }
  sha256_float(treeHash, value);
  sha256_float(total, value);
}

static const char* const MARGIN_FIELDS[4] = {
    "margin.left",
    "margin.top",
    "margin.right",
    "margin.bottom"};

static const char* const PADDING_FIELDS[4] = {
    "padding.left",
    "padding.top",
    "padding.right",
    "padding.bottom"};

static const char* const BORDER_FIELDS[4] = {
    "border.left",
    "border.top",
    "border.right",
    "border.bottom"};

static void feed_node(
    Sha256* treeHash,
    Sha256* total,
    YGNodeRef node,
    unsigned tree,
    unsigned index) {
  YGEdge edge;
  feed_value(treeHash, total, YGNodeLayoutGetLeft(node), tree, index, "left");
  feed_value(treeHash, total, YGNodeLayoutGetTop(node), tree, index, "top");
  feed_value(treeHash, total, YGNodeLayoutGetRight(node), tree, index, "right");
  feed_value(
      treeHash, total, YGNodeLayoutGetBottom(node), tree, index, "bottom");
  feed_value(treeHash, total, YGNodeLayoutGetWidth(node), tree, index, "width");
  feed_value(
      treeHash, total, YGNodeLayoutGetHeight(node), tree, index, "height");
  feed_value(
      treeHash, total, YGNodeLayoutGetRawWidth(node), tree, index, "rawWidth");
  feed_value(
      treeHash,
      total,
      YGNodeLayoutGetRawHeight(node),
      tree,
      index,
      "rawHeight");
  for (edge = YGEdgeLeft; edge <= YGEdgeBottom; edge++) {
    feed_value(
        treeHash,
        total,
        YGNodeLayoutGetMargin(node, edge),
        tree,
        index,
        MARGIN_FIELDS[edge]);
    feed_value(
        treeHash,
        total,
        YGNodeLayoutGetPadding(node, edge),
        tree,
        index,
        PADDING_FIELDS[edge]);
    feed_value(
        treeHash,
        total,
        YGNodeLayoutGetBorder(node, edge),
        tree,
        index,
        BORDER_FIELDS[edge]);
  }
}

static unsigned count_unlaid(const Tree* tree, unsigned count) {
  unsigned i;
  unsigned n = 0;
  for (i = 0; i < count; i++) {
    YGNodeConstRef node = tree->nodes[i];
    if (isnan(YGNodeLayoutGetWidth(node)) &&
        isnan(YGNodeLayoutGetHeight(node))) {
      n++;
    }
  }
  return n;
}

// Quarters from -8 to 71.75, so that some lengths are negative
static float depth_length(uint64_t* rng) {
  return quarter(rng, 320) - 8.0f;
}

static void depth_style(YGNodeRef node, uint64_t* rng) {
  unsigned i;

  for (i = pick(rng, 7); i > 0; i--) {
    YGDepthEdge edge = pick(rng, 2) == 0 ? YGDepthEdgeBack : YGDepthEdgeFront;
    YGDepthAlign align = (YGDepthAlign)pick(rng, 5);
    float length = depth_length(rng);

    switch (pick(rng, 13)) {
      case 0:
        YGNodeStyleSetDepth(node, length);
        break;
      case 1:
        YGNodeStyleSetDepthPercent(node, length);
        break;
      case 2:
        YGNodeStyleSetMinDepth(node, length);
        break;
      case 3:
        YGNodeStyleSetMinDepthPercent(node, length);
        break;
      case 4:
        YGNodeStyleSetMaxDepth(node, length);
        break;
      case 5:
        YGNodeStyleSetMaxDepthPercent(node, length);
        break;
      case 6:
        YGNodeStyleSetDepthPadding(node, edge, length / 8.0f);
        break;
      case 7:
        YGNodeStyleSetDepthPaddingPercent(node, edge, length / 8.0f);
        break;
      case 8:
        YGNodeStyleSetDepthPosition(node, edge, length);
        break;
      case 9:
        YGNodeStyleSetDepthPositionPercent(node, edge, length);
        break;
      case 10:
        YGNodeStyleSetDepthAlignItems(node, align);
        break;
      case 11:
        YGNodeStyleSetDepthAlignSelf(node, align);
        break;
      default:
        YGNodeStyleSetPositionType(node, (YGPositionType)pick(rng, 3));
        break;
    }
  }
  if (pick(rng, 16) == 0) {
    YGNodeStyleSetDisplay(
        node, pick(rng, 2) == 0 ? YGDisplayNone : YGDisplayContents);
  }
  if (pick(rng, 16) == 0) {
    YGNodeSetAlwaysFormsContainingBlock(node, true);
  }
}

// The depth and z of trees from a stream of their own, so that the depth axis
// changes no line and no hash of the 2D corpus
static void depth_corpus(void) {
  uint64_t rng = DEPTH_SEED;
  Sha256 total;
  uint8_t digest[32];
  char hex[65];
  unsigned t;

  sha256_init(&total);
  printf("depth-trees %u\n", DEPTH_TREE_COUNT);
  for (t = 0; t < DEPTH_TREE_COUNT; t++) {
    YGNodeRef nodes[MAX_NODES];
    Sha256 treeHash;
    unsigned count = 1 + pick(&rng, MAX_NODES);
    unsigned i;

    for (i = 0; i < count; i++) {
      nodes[i] = YGNodeNew();
      depth_style(nodes[i], &rng);
      if (i > 0) {
        YGNodeRef parent = nodes[pick(&rng, i)];
        YGNodeInsertChild(parent, nodes[i], YGNodeGetChildCount(parent));
      }
    }
    float availableDepth =
        pick(&rng, 3) == 0 ? YGUndefined : quarter(&rng, 800);
    YGNodeCalculateLayout3D(
        nodes[0], 400.0f, 300.0f, availableDepth, YGDirectionLTR);

    sha256_init(&treeHash);
    for (i = 0; i < count; i++) {
      feed_value(
          &treeHash, &total, YGNodeLayoutGetDepth(nodes[i]), t, i, "depth");
      feed_value(&treeHash, &total, YGNodeLayoutGetZ(nodes[i]), t, i, "z");
    }
    sha256_final(&treeHash, digest);
    to_hex(digest, hex);
    printf("depth-tree %u nodes %u sha256 %s\n", t, count, hex);
    YGNodeFreeRecursive(nodes[0]);
  }
  sha256_final(&total, digest);
  to_hex(digest, hex);
  printf("depth sha256 %s\n", hex);
}

int main(int argc, char** argv) {
  if (argc == 3 && strcmp(argv[1], "--errata-or") == 0) {
    g_errataOr = (YGErrata)strtoul(argv[2], NULL, 0);
  } else if (argc != 1) {
    fprintf(stderr, "usage: %s [--errata-or <mask>]\n", argv[0]);
    return 2;
  }
  uint64_t rng = SEED;
  Sha256 total;
  uint8_t digest[32];
  char hex[65];
  unsigned featureTrees[F_COUNT];
  unsigned featureNodes[F_COUNT];
  unsigned unlaid = 0;
  unsigned f;
  unsigned t;

  if (!sha256_selftest()) {
    fprintf(stderr, "sha256 self-test failed\n");
    return 1;
  }

  memset(featureTrees, 0, sizeof featureTrees);
  memset(featureNodes, 0, sizeof featureNodes);
  sha256_init(&total);
  printf("trees %u\n", TREE_COUNT);
  for (t = 0; t < TREE_COUNT; t++) {
    bool extended = t >= BASE_TREE_COUNT;
    float scale = POINT_SCALES[t % 5];
    YGConfigRef config = YGConfigNew();
    if (g_errataOr != YGErrataNone) {
      YGConfigSetErrata(config, YGConfigGetErrata(config) | g_errataOr);
    }
    YGErrata initialErrata = YGConfigGetErrata(config);
    Plan plan = {false, false, false};
    Tree tree;
    Sha256 treeHash;
    YGNodeRef fresh;
    uint64_t configBits;
    uint64_t treeMarks = 0;
    unsigned count;
    unsigned i;

    YGConfigSetPointScaleFactor(config, scale);
    YGConfigSetUseWebDefaults(config, pick(&rng, 4) == 0);
    if (extended) {
      plan = plan_extended(&rng, config);
    }
    count = build(&rng, config, &tree, plan.grid ? MIN_GRID_NODES : 1);
    if (extended) {
      extend_tree(&rng, &tree, count, &plan);
    }
    fresh = YGNodeNewWithConfig(config);
    configBits = config_marks(config, initialErrata);
    for (i = 0; i < count; i++) {
      tree.marks[i] |= node_marks(tree.nodes[i], fresh) | configBits;
    }
    YGNodeFree(fresh);

    float availableWidth =
        pick(&rng, 3) == 0 ? YGUndefined : 1.0f + whole(&rng, 400);
    float availableHeight =
        pick(&rng, 3) == 0 ? YGUndefined : 1.0f + whole(&rng, 400);
    YGDirection ownerDirection =
        pick(&rng, 2) == 0 ? YGDirectionLTR : YGDirectionRTL;
    YGNodeCalculateLayout(
        tree.nodes[0], availableWidth, availableHeight, ownerDirection);
    unlaid += count_unlaid(&tree, count);

    sha256_init(&treeHash);
    for (i = 0; i < count; i++) {
      feed_node(&treeHash, &total, tree.nodes[i], t, i);
      treeMarks |= tree.marks[i];
      for (f = 0; f < F_COUNT; f++) {
        featureNodes[f] += (unsigned)((tree.marks[i] >> f) & 1);
      }
    }
    for (f = 0; f < F_COUNT; f++) {
      featureTrees[f] += (unsigned)((treeMarks >> f) & 1);
    }
    sha256_final(&treeHash, digest);
    to_hex(digest, hex);
    printf(
        "tree %u scale %g nodes %u sha256 %s\n", t, (double)scale, count, hex);

    YGNodeFreeRecursive(tree.nodes[0]);
    YGConfigFree(config);
  }

  for (f = 0; f < F_COUNT; f++) {
    printf(
        "feature %s trees %u nodes %u\n",
        FEATURE_NAMES[f],
        featureTrees[f],
        featureNodes[f]);
  }
  depth_corpus();
  printf("unlaid-nodes %u\n", unlaid);
  printf("nan-or-inf %u\n", g_nonFinite);
  sha256_final(&total, digest);
  to_hex(digest, hex);
  printf("total sha256 %s\n", hex);
  return unlaid == 0 ? 0 : 1;
}
