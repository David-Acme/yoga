/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <yoga/Yoga.h>

#define TREE_COUNT 240
#define MAX_NODES 48
#define SEED UINT64_C(0x6e61636172)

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

typedef struct {
  unsigned chars;
  float charWidth;
  float lineHeight;
} Leaf;

typedef struct {
  YGNodeRef nodes[MAX_NODES];
  Leaf leaves[MAX_NODES];
} Tree;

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

static unsigned build(uint64_t* rng, YGConfigRef config, Tree* tree) {
  unsigned count = 1 + pick(rng, MAX_NODES);
  unsigned inner[MAX_NODES];
  unsigned innerCount = 0;
  unsigned i;

  for (i = 0; i < count; i++) {
    YGNodeRef node = YGNodeNewWithConfig(config);
    int leaf = i > 0 && pick(rng, 4) == 0;
    tree->nodes[i] = node;
    style(node, rng);
    if (leaf) {
      Leaf* data = &tree->leaves[i];
      data->chars = 1 + pick(rng, 60);
      data->charWidth = (1.0f + whole(rng, 40)) / 4.0f;
      data->lineHeight = (1.0f + whole(rng, 40)) / 2.0f;
      YGNodeSetContext(node, data);
      YGNodeSetMeasureFunc(node, measure);
    } else {
      inner[innerCount++] = i;
    }
    if (i > 0) {
      YGNodeRef parent = tree->nodes[inner[pick(rng, innerCount)]];
      YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
    }
  }
  return count;
}

static void feed_node(Sha256* s, YGNodeRef node) {
  YGEdge edge;
  sha256_float(s, YGNodeLayoutGetLeft(node));
  sha256_float(s, YGNodeLayoutGetTop(node));
  sha256_float(s, YGNodeLayoutGetRight(node));
  sha256_float(s, YGNodeLayoutGetBottom(node));
  sha256_float(s, YGNodeLayoutGetWidth(node));
  sha256_float(s, YGNodeLayoutGetHeight(node));
  sha256_float(s, YGNodeLayoutGetRawWidth(node));
  sha256_float(s, YGNodeLayoutGetRawHeight(node));
  for (edge = YGEdgeLeft; edge <= YGEdgeBottom; edge++) {
    sha256_float(s, YGNodeLayoutGetMargin(node, edge));
    sha256_float(s, YGNodeLayoutGetPadding(node, edge));
    sha256_float(s, YGNodeLayoutGetBorder(node, edge));
  }
}

int main(void) {
  uint64_t rng = SEED;
  Sha256 total;
  uint8_t digest[32];
  char hex[65];
  unsigned t;

  if (!sha256_selftest()) {
    fprintf(stderr, "sha256 self-test failed\n");
    return 1;
  }

  sha256_init(&total);
  printf("trees %u\n", TREE_COUNT);
  for (t = 0; t < TREE_COUNT; t++) {
    float scale = POINT_SCALES[t % 5];
    YGConfigRef config = YGConfigNew();
    Tree tree;
    Sha256 treeHash;
    unsigned count;
    unsigned i;

    YGConfigSetPointScaleFactor(config, scale);
    YGConfigSetUseWebDefaults(config, pick(&rng, 4) == 0);
    count = build(&rng, config, &tree);
    float availableWidth =
        pick(&rng, 3) == 0 ? YGUndefined : 1.0f + whole(&rng, 400);
    float availableHeight =
        pick(&rng, 3) == 0 ? YGUndefined : 1.0f + whole(&rng, 400);
    YGDirection ownerDirection =
        pick(&rng, 2) == 0 ? YGDirectionLTR : YGDirectionRTL;
    YGNodeCalculateLayout(
        tree.nodes[0], availableWidth, availableHeight, ownerDirection);

    sha256_init(&treeHash);
    for (i = 0; i < count; i++) {
      feed_node(&treeHash, tree.nodes[i]);
      feed_node(&total, tree.nodes[i]);
    }
    sha256_final(&treeHash, digest);
    to_hex(digest, hex);
    printf(
        "tree %u scale %g nodes %u sha256 %s\n", t, (double)scale, count, hex);

    YGNodeFreeRecursive(tree.nodes[0]);
    YGConfigFree(config);
  }

  sha256_final(&total, digest);
  to_hex(digest, hex);
  printf("total sha256 %s\n", hex);
  return 0;
}
