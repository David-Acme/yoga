# 3D content and the layout engine

> **Dated study.** Date: 2026-12-21. Base commit: `9aa20044`.
>
> **Still valid:** all of it, except the way depth data hangs from a node
> (section 6.2): the [plan](../plans/2026-12-21-depth-axis.md#data) chooses a
> pointer, because a shared table would tie together trees on different threads.
>
> **Overtaken:** nothing yet.

Engine read at `integrate` `9aa20044`, nacar at `wave3` `a9dc5b5`. No product code was changed.
Labels: **[S]** a source says it, **[M]** I measured it, **[I]** I infer it. Section 7 lists what I could not confirm.

## 1. Summary

**A full third layout axis can be offered without cost to 2D trees, and it is worth offering.** The earlier draft said
that depth on visionOS is only stacking and alignment. That is wrong. visionOS proposes a depth to each view, stacks
depths in `ZStack`, and scales a model to the depth that is left. Compose XR measures with minimum and maximum depth.

**The design leaves the 2D core as it is.** Two facts allow this:

1. In a row, a column or a grid, every child gets the same depth limit as its container, less padding. So depth limits
   can be computed from the root down _before_ the 2D layout. Depth sizes and z positions are computed _after_ it.
2. Only a container that lays its children out along z needs a real three-axis measurement. The 2D core can see that
   container as a leaf with a measure function.

3D gets its own entry point, `YGNodeCalculateLayout3D`. `YGNodeCalculateLayout` keeps its present code.

**A scratch prototype supports fact 1** [M]. It uses only the public C API on the unmodified engine:

- 10,000 random layouts, no NaN or infinite value. In 3,045 of them, depth changed a width.
- On 2,049 nodes the depth passes take 0.02 µs with no depth, 7 µs with depth on 1% of the leaves, and 110 µs with
  depth on all. A one-leaf 2D relayout of the same tree takes about 200 µs. The passes allocate nothing.
- Live and fresh trees still differ in some layouts. The engine alone does that too, but coupling depth raises the count
  (8,468 against 6,377 node differences). With pixel rounding off, the two are alike (129 and 145). See section 3.4.

Fact 2, the z container, is a design only. I did not prototype it.

**Transforms, projection, hit testing and paint order belong to nacar's scene, not to the engine.** Chromium builds them
after layout, in separate trees. The engine should supply width, height, depth, z and tree order. nacar's scene has no
transform of any kind today, 2D included, so that is the larger gap for 3D.

**Results can be the same bits everywhere and never NaN** if the code clips at a fixed positive `w`, avoids `sin` and
`cos` from the system library, and is built with contraction off [M]. A projection prototype gave one digest on six GCC
and Clang builds with contraction off. With contraction on, GCC and Clang each gave a different one.

### Proposed parts, in order

Sizes are rough estimates of code lines without tests.

| #   | Part                                          | User benefit                                                                              | Size | Cost when unused                           | Smallest prototype                                               |
| --- | --------------------------------------------- | ----------------------------------------------------------------------------------------- | ---- | ------------------------------------------ | ---------------------------------------------------------------- |
| 1   | Depth record: storage, style setters, getters | Base for 2 to 5                                                                           | 400  | 0 bytes per node, 0 instructions in layout | `sizeof(Node)` stays 688 and the core's object code is identical |
| 2   | Depth size, padding, insets and alignment     | A label in front of a model, models lined up by their backs, content kept inside a volume | 300  | None                                       | Done in scratch; repeat inside the engine                        |
| 3   | Depth limits and a 3D measure function        | A model shrinks to fit a shallow window, and the row around it adapts                     | 200  | None                                       | Done in scratch; add the case to the oracle                      |
| 4   | Container along z: grow, shrink, gap          | Layers with even spacing, a scene that fills the remaining depth                          | 600  | None                                       | One z container in a row, against a brute-force solver           |
| 5   | Rotated box that changes layout               | A rotated card or model does not overlap its neighbours. Quarter turns also help 2D       | 250  | None                                       | Quarter turns only, against swapped constraints                  |
| 6   | Transform and projection helpers, in nacar    | Needed by every 3D effect: culling, damage, clicks, accessibility                         | 500  | None if in cold tables                     | Done in scratch; add arm64 and MSVC                              |
| 7   | Curved row, in nacar                          | Panels around the user                                                                    | 60   | None                                       | Place children on an arc after layout                            |

**Would bring nothing to the engine:** a z axis for CSS Grid (no framework I read has one), z-index (it is paint
order), plane splitting (a renderer job), and depth fields in every node (cost without a gain over a side record).

## 2. What users use, and what needs layout

| Framework                     | Enters layout                                                                                                                                                  | Only a transform or placement                                    |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| CSS                           | Nothing. Transforms do not affect flow, but they extend the scrollable overflow area [S1]                                                                      | `transform`, `perspective`, `preserve-3d`, `backface-visibility` |
| visionOS                      | Depth proposal, `frame(depth:)`, min/ideal/max depth, `padding3D`, depth alignment, `ZStack`, `SpatialContainer`, `scaledToFit3D`, `rotation3DLayout` [S2, S3] | `offset(z:)`, `rotation3DEffect`, `perspectiveRotationEffect`    |
| Compose XR                    | `VolumeConstraints` with depth, `depth`, `depthIn`, `fillMaxDepth`, front and back padding, depth alignment [S4]                                               | `offset`, `rotate`, `scale`, and the curve of `SpatialCurvedRow` |
| Qt Quick 3D                   | `View3D` is an ordinary 2D item in the outer layout. 2D items under a 3D node keep 2D layout [S5]                                                              | The transform of the 3D node, applied to the whole 2D subtree    |
| Unity UI Toolkit, world space | A 2D size for the document, from the root's layout or fixed (`Vector2`) [S6]                                                                                   | Placement in the world, 3D rotation, curvature                   |
| Flutter                       | `RotatedBox`: quarter turns, applied before layout [S7]                                                                                                        | `Transform`, applied just before painting                        |
| React Native                  | Nothing in Yoga                                                                                                                                                | `transform`, applied to layout metrics afterwards [S8]           |

Details that matter for the design:

- **visionOS** [S2]. "The layout system has the same behaviors, now just applied to three dimensions instead of two."
  Text, images and colours have zero depth. Windows get a fixed root depth proposal; volumes can be resized in depth.
  `HStack` passes the proposal on and takes the depth that fits its content. The default alignment is back.
- **`rotation3DLayout`** (visionOS 26) gives the parent a box, aligned to its axes, that contains the rotated view [S3].
- **Compose XR**. A row passes `minDepth` and `maxDepth` to children and takes the largest child depth. A panel's depth
  is its minimum depth, so normally 0. A glTF model scales by the smallest of its width, height and depth ratios, so
  **depth can change width and height**. `rotate` "does not alter a Composable's measured size". The curve is applied
  when children are placed, after they are measured. I found no container there that distributes space along z.
- **Prior art on Yoga** [S9]. pmndrs/uikit uses Yoga for 3D interfaces and applies translate, rotate and scale as a
  matrix after layout. The react/yoga tracker has no issue or pull request with "3D" or "z-index" in its title.

[I] Most 3D use is 2D layout plus a transform. Depth in layout matters when real volumes (models, scenes) sit among 2D
content, which is what nacar's optional 3D part is about.

## 3. A third axis at no cost to 2D

### 3.1 What a pass after layout can and cannot do

| Case                                               | Depth and alignment after layout | With depth limits first (part 3) | With a z container (part 4) |
| -------------------------------------------------- | -------------------------------- | -------------------------------- | --------------------------- |
| Label in front of a model in a column              | Yes                              | Yes                              | Yes                         |
| Row takes the depth of its deepest child           | Yes                              | Yes                              | Yes                         |
| Model scaled to a shallow window, neighbours adapt | **Lost**                         | Yes                              | Yes                         |
| Scene that fills the remaining depth of a stack    | **Lost**                         | **Lost**                         | Yes                         |
| Layers with gaps along z                           | By hand, with insets             | By hand                          | Yes                         |
| Rotated model that pushes its neighbours           | **Lost**                         | **Lost**                         | Needs part 5                |

### 3.2 Ways to add the axis

| Option                                                                   | Exact                   | Cost to 2D trees                                                                                                 | Verdict                                          |
| ------------------------------------------------------------------------ | ----------------------- | ---------------------------------------------------------------------------------------------------------------- | ------------------------------------------------ |
| Third size in every node and cache entry                                 | Yes                     | At least 60 bytes per node [I]: 9 cache entries, each with a depth limit, a mode and a result, plus the sizes    | Rejected: breaks the zero-cost rule              |
| Template the core on the number of axes                                  | Yes                     | No instructions, but up to 244 KB more code when linked (15 core files are 243,857 bytes of text at Release [M]) | Rejected: size, and two instances to audit       |
| Repeat 2D layout until depth settles                                     | No                      | None                                                                                                             | Rejected: needs a pass limit, and may not settle |
| **Limits first, 2D core unchanged, sizes after, z containers as leaves** | Yes for the rules below | None                                                                                                             | **Recommended**                                  |

### 3.3 The recommended algorithm

1. **Limits down.** From the root, visit only nodes that have depth in their subtree. Each node's limit is its
   container's limit less padding, bounded by its own depth, minimum and maximum. If the limit of a leaf with a 3D
   measure function changed, mark that leaf dirty. The 2D engine then lays out what depends on it.
2. **2D layout.** The present core, unchanged. A 3D leaf reads its depth limit from its record when it is measured.
3. **Sizes up, positions down.** A leaf's depth comes from its final width and height. A row, column or grid takes the
   largest child depth plus padding. Then each child gets its z from the alignment.

**Z container (part 4).** The core sees a leaf. Its internal measure function is a flex solver whose main axis is z:

1. Measure each child's base depth with the available width and height.
2. If the container's depth is definite, grow or shrink the children along z (css-flexbox-1 §9.7).
3. Measure each child again with its final depth. Width and height are the largest child width and height.

If stretching a child in x or y then changes the depth it wants, the depth is not revisited. CSS flexbox treats its main
axis the same way. Nested z containers need a measurement cache in the depth record; without it the number of
measurements grows exponentially with nesting [I].

**Rotated box (part 5).** The same leaf mechanism. A quarter turn swaps the limits, which is exact. For another angle,
measure the child, then take the box `|R| * size`, where `|R|` holds the absolute values of the rotation matrix.

### 3.4 Prototype results [M]

GCC, `-O2 -ffp-contract=off`, x86-64, one machine. Random trees of 3 to 32 nodes, 25 edits each, 400 seeds. Every layout
is compared bit by bit with a fresh tree.

| Run                                                  | 2D node differences | Layouts with one |
| ---------------------------------------------------- | ------------------- | ---------------- |
| Depth limits active                                  | 8,468               | 2,533            |
| Same trees, depth not used by the measure function   | 6,377               | 1,894            |
| Mutant: leaf not marked dirty when its limit changes | 41,374              | 4,646            |
| Depth limits active, pixel rounding off              | 129                 | 77               |
| Depth not used, pixel rounding off                   | 145                 | 93               |

The mutant shows that the test detects a missing invalidation. The remaining differences are of the kind the engine
already has. The likely cause of the increase is that the cache compares rounded sizes, which is RC-3 in the roadmap,
but **I did not trace it**. RC-3 should be fixed before part 3 is declared done.

| Tree of 2,049 nodes     | Nodes visited | Depth passes | One-leaf 2D relayout |
| ----------------------- | ------------- | ------------ | -------------------- |
| No depth                | 0             | 0.02 µs      | about 200 µs         |
| 1% of leaves with depth | 44            | 7.5 µs       | about 210 µs         |
| 10%                     | 325           | 43 µs        | about 200 µs         |
| 100%                    | 2,049         | 109 µs       | about 200 µs         |

The functions of the passes are about 830 bytes of code at `-Os`. The time excludes updating the "has depth below" bit.

The prototype also showed a real trap: a node that stops having depth must have its old depth and z cleared. My first
version kept them, and the comparison reported it.

## 4. Where the geometry helpers belong

| Helper                                  | Owner                           | Reason                                                     |
| --------------------------------------- | ------------------------------- | ---------------------------------------------------------- |
| Depth size, z, box of a rotated child   | Engine                          | They change layout                                         |
| Accumulated transforms                  | Scene                           | An animated transform must not touch layout                |
| Projected bounds, culling, damage       | Scene                           | nacar already keeps subtree bounds and damage there        |
| Hit testing                             | Scene                           | It must use the matrices that were drawn                   |
| Accessibility rectangles                | Scene, with the same projection | The focus box then matches the click area                  |
| Stacking order                          | Scene                           | The engine supplies tree order for ties                    |
| Splitting of crossing planes            | Renderer                        | It depends on drawing only                                 |
| Scrollable content size with transforms | Scene                           | CSS counts transformed boxes as overflow, not as flow [S1] |

**What Blink does** [S10]:

- A pre-paint step after layout walks the layout tree and builds the property trees.
- `GeometryMapper` maps between two nodes with `flatten(destination_to_screen)^-1 * flatten(source_to_screen)`.
- Each transform node has a cache. It stores a plain 2D offset, and allocates matrices only when a real transform needs
  them. The cache also records a "plane root": nodes joined by flat, invertible transforms share a plane.
- Hit testing carries a transform state down the tree. Under `preserve-3d` it compares z at the hit point and replaces
  the candidate only if z is strictly greater, so the first one visited keeps a tie.
- The compositor sorts planes with a BSP tree. A plane is 0.05 units thick, and coplanar items use the draw order.

**Two examples of what goes wrong when projection is done in several places:**

- React Native's `Rect * Transform` computes `w` and does not divide by it, so perspective is ignored in those bounds
  [S8].
- Flutter's `MatrixUtils.transformPoint` documents that it can return `(NaN, NaN)` [S7].

**Unity** keeps 3D bounds in a store outside the element, to avoid "inflating every VisualElement", with a flag that
says whether an element needs it [S6]. That is the same pattern as the depth record. Unity's code is published for
reference only and Chromium's is BSD: use the ideas, not the code.

## 5. Same bits everywhere, and never NaN

### 5.1 Sources of difference

- **Contraction.** GCC's manual: the default is `-ffp-contract=fast`, except for C in standard mode. So a C++ build
  contracts unless told otherwise. Clang's default is `on`. MSVC from Visual Studio 2022 does not contract under
  `/fp:precise`; earlier versions could [S11]. The draft left this open.
- **`sin` and `cos`.** glibc says it does not aim for correctly rounded results, except for functions such as `sqrt`
  [S12]. So angles can give different bits on each system. CORE-MATH has correctly rounded versions, and its `sinf` is
  under the MIT licence [S13]. Quarter turns should skip the functions and use exact 0, 1 and -1.

### 5.2 Rules

1. **Compose in `double`, in one fixed order.** After each product, check that all entries are finite. If not, the node
   is not drawn and cannot be hit.
2. **Use the 3x3 homography of the plane.** A flat box has z = 0, so only nine matrix entries matter. The adjugate gives
   the inverse mapping without dividing by the determinant.
3. **Clip at `w >= 2^-10` before dividing.** CSS says boxes with `w < 0` at every corner are not drawn, and other boxes
   lose the part with `w < 0`. For `w = 0` it leaves the value to the implementation [S1]. Chromium clips at `w <= 0` and
   limits coordinates to 1,000,000 [S10]. A fixed positive limit makes every division safe.
4. **Edge-on or singular: no hit, not an error.** CSS does not display an element with a non-invertible matrix [S1].
   Flutter returns no hit [S7].
5. **Back face: the sign of the homography's determinant.** The CSS rule looks at `m33`, and the specification itself
   notes that this is not enough [S1]. For `w > 0` the determinant's sign gives the orientation of the drawn box [I].
6. **Ties: decide by structure, then compare exactly.** Nodes with the same plane root are coplanar by construction, so
   tree order decides. Others compare z exactly, then tree order. Do not sort with a tolerance: "nearly equal" is not
   transitive, so the order could depend on the input order [I].
7. **Snap depth lengths to a fixed fraction, such as 1/256 of a point.** Sums of z are then exact, so equal planes get
   equal bits [I]. Do not use the pixel grid: z has no device pixels.

### 5.3 Prototype results [M]

One million random chains of one to four rotations, translations, scales and perspectives, including exact edge-on turns
and zero scales:

| Build                                                                | Digest                       |
| -------------------------------------------------------------------- | ---------------------------- |
| GCC and Clang, `-O0`, `-O2`, `-O3 -march=x86-64-v3`, contraction off | `3ad3453c996a31b0` (all six) |
| GCC, `-O3 -march=x86-64-v3`, default or `fast`                       | `13c585172442c5ba`           |
| Clang, the same flags                                                | `51c7d44a3b0e7d65`           |

There were no non-finite values. Of the boxes, 8,907 were not drawn and 1,163 were clipped to another shape. All 750,652
hits mapped back to the starting point within 0.00004 units. The code is about 1.2 KB at `-Os`. Rules 6 and 7 and the
finite check of rule 1 are not in the prototype. I did not run arm64 or MSVC.

## 6. Proposal for the engine

### 6.1 API

A new header, `YGNodeDepth.h`, in the style of the C API. The main names:

```c
typedef struct YGSize3D { float width, height, depth; } YGSize3D;
typedef YGSize3D (*YGMeasureFunc3D)(YGNodeConstRef node,
    float width, YGMeasureMode widthMode, float height, YGMeasureMode heightMode,
    float depth, YGMeasureMode depthMode);

void YGNodeSetMeasureFunc3D(YGNodeRef node, YGMeasureFunc3D measure);
void YGNodeStyleSetDepth(YGNodeRef node, float depth);          /* also Percent, Auto, Min, Max */
void YGNodeStyleSetDepthPadding(YGNodeRef node, YGDepthEdge edge, float value);
void YGNodeStyleSetDepthPosition(YGNodeRef node, YGDepthEdge edge, float value);
void YGNodeStyleSetDepthAlignItems(YGNodeRef node, YGDepthAlign align);
void YGNodeStyleSetDepthAlignSelf(YGNodeRef node, YGDepthAlign align);
void YGNodeStyleSetDepthFlow(YGNodeRef node, bool alongDepth);  /* part 4 */
void YGNodeStyleSetDepthGap(YGNodeRef node, float gap);         /* part 4 */
void YGNodeStyleSetLayoutRotation(YGNodeRef node, const float matrix[9]); /* part 5 */

void YGNodeCalculateLayout3D(YGNodeRef root, float width, float height, float depth,
    YGDirection direction);
float YGNodeLayoutGetDepth(YGNodeConstRef node);
float YGNodeLayoutGetZ(YGNodeConstRef node);  /* from the parent's back plane, towards the viewer */
bool YGNodeGetHasNewDepthLayout(YGNodeConstRef node);
```

- Alignment is back, centre or front, plus stretch for a node with automatic depth. The default is back, as on visionOS,
  so flat content stays at z = 0. Compose XR defaults to centre.
- `flexGrow`, `flexShrink` and `flexBasis` already apply to the main axis, so a z container reuses them.
- `YGNodeCalculateLayout` on a tree with depth lays out x and y as today and leaves depth alone.
- nacar has no `margin`, so there is no depth margin.

### 6.2 Data layout

`Node` is 688 bytes, and the fields that depth would touch are full [M]. Two ways to add a record at no cost:

- **Now:** a 32-bit index into a side table. `Node` has 7 unused bytes after its first byte, so the size does not change.
  The "has depth in the subtree" bit fits in that first byte, which has 3 free bits.
- **Better:** the roadmap moves rarely used callbacks out of the node. Give that block a depth pointer too. The node gets
  smaller, and `GridStyleStorage` already shows the pattern of allocating on first use.

The roadmap also plans to pack `Node`, which would use the same free bytes. **Decide both together.**

The record holds the depth style, the 3D measure function, the limit, the result and a small cache: about 100 to 150
bytes [I]. Style calls and insertion allocate it, never a layout. A flat child in a row needs no record: its depth is 0,
so `YGNodeLayoutGetZ` can compute z from its parent's record.

### 6.3 Relayout and the measurement cache

- **Change of depth only** (inset, alignment, padding of a flat container): the 2D tree stays clean. Only the depth
  passes run.
- **Change of a limit:** only leaves with a 3D measure function become dirty. The 2D cache entries need no depth field,
  because a leaf's entries are dropped when its limit changes.
- **Depth of a leaf:** cached in the record with the width, height and limit it was computed from.
- **Which width to use:** the unrounded one. The rounded one depends on the absolute position, so the same model could
  get two depths in two places [I].
- **Subtree bit:** set when depth is added and recomputed in the pass. A stale bit costs time, never a different result.
- **Clone and copy style:** they must copy the record. This adds one null check outside layout.

### 6.4 Risks to settle in part 4

- `YGNodeInsertChild` refuses children on a node with a measure function, so a z container needs an internal path.
- Pixel rounding walks all children, including those of a z container the core treats as a leaf. Its children must be
  rounded once, with the right absolute offset.

### 6.5 Tests without a browser

1. **Nothing changed in 2D:** the object code of the core files is identical, `sizeof(Node)` is 688, the determinism
   digest is unchanged, and the bench gate shows no added instruction.
2. **History:** the oracle, with depth edits and a comparison of depth and z.
3. **A second solver:** a slow and direct three-axis solver, in the tests only, compared on small random trees.
4. **Axis swap:** a z container must give the same numbers as a row with x and z exchanged. The row is already checked
   against browsers, so this gives an indirect browser reference for grow, shrink and gap.
5. **Properties:** a child without overflow stays inside its container; zero depth everywhere equals the 2D layout; no
   NaN for zero, negative, infinite or undefined limits.
6. **Published examples:** the depth podium and the label card of WWDC25 session 273, as fixtures written by hand.
7. **Projection, in nacar:** the digest on every platform, a hit test of projected points, and CSS examples with `w < 0`,
   which a browser can check through `getBoundingClientRect`.

### 6.6 What stays out of the engine

Matrices of drawn transforms, perspective, projection, hit testing, z-index, plane splitting, accessibility, the curved
row, CSS Grid along z, and rounding of z to pixels.

## 7. Not confirmed

- What size visionOS proposes to a child of `rotation3DLayout` at an angle that is not a quarter turn.
- Whether a custom SwiftUI `Layout` can place a child in z. The pages I read show only `depthAlignment` on a layout.
- How `ZStack` divides depth among flexible children. Apple says only that it may propose different depths.
- How often each feature is used. I found what frameworks offer, not usage data.
- arm64 and MSVC results for both prototypes, and the cause of the added history differences in section 3.4.
- Part 4, part 5 and the size estimates. They come from reading the code, not from an implementation.
- WebKit and Firefox. I read only Chromium.
- From the draft and not checked again: `accessibilityFrame`, MSDF text and the Meta SDKs. This report does not use them.

## 8. Corrections to the draft

| Draft                                                                  | Correction                                                  |
| ---------------------------------------------------------------------- | ----------------------------------------------------------- |
| Depth on visionOS is a rule for stacking and alignment after 2D sizing | It is a layout axis with proposals [S2]                     |
| No source supports flexible space along z                              | `ZStack` with a `RealityView` or a `Spacer` does it [S2]    |
| "Transforms do not affect layout" not found in the specification       | It is in css-transforms-1, with the overflow exception [S1] |
| Chromium's plane sorting not found                                     | `bsp_tree.cc` and `draw_polygon.cc` [S10]                   |
| Compiler defaults for contraction are disputed                         | Settled from the three manuals [S11]                        |

## 9. Sources

- **S1** csswg-drafts `81d3b843`:
  [css-transforms-1](https://github.com/w3c/csswg-drafts/blob/81d3b843cb3167e15851f8208cadb96358041759/css-transforms-1/Overview.bs)
  lines 252, 317 (flow and overflow), 992 (non-invertible);
  [css-transforms-2](https://github.com/w3c/csswg-drafts/blob/81d3b843cb3167e15851f8208cadb96358041759/css-transforms-2/Overview.bs)
  lines 336 to 338 (Newell, coplanar), 543 to 551 (`w`), and the `backface-visibility` section (`m33` issue).
- **S2** Apple, [WWDC25 session 273, Meet SwiftUI spatial layout](https://developer.apple.com/videos/play/wwdc2025/273/),
  transcript from 2:47 to 19:22. Not versioned; read 2026-12-21.
- **S3** Apple documentation: [rotation3DLayout](<https://developer.apple.com/documentation/swiftui/view/rotation3dlayout(_:)>),
  [frame(minDepth:idealDepth:maxDepth:alignment:)](<https://developer.apple.com/documentation/swiftui/view/frame(mindepth:idealdepth:maxdepth:alignment:)>),
  [SpatialContainer](https://developer.apple.com/documentation/swiftui/spatialcontainer),
  [offset(z:)](<https://developer.apple.com/documentation/swiftui/view/offset(z:)>),
  [Layout adjustments](https://developer.apple.com/documentation/swiftui/layout-adjustments). Not versioned.
- **S4** androidx `0eafd9ec`,
  [xr/compose/.../subspace](https://github.com/androidx/androidx/tree/0eafd9ecd4fe71bcd3a3e89500a45b57a3a3ac4c/xr/compose/compose/src/main/kotlin/androidx/xr/compose/subspace):
  `SpatialRowColumnMeasurePolicy.kt` 266 and 344, `SpatialRow.kt` 242 and 309, `SpatialPanel.kt` 392,
  `SpatialGltfModel.kt` 404, `layout/Rotate.kt` 31, `layout/Size.kt`, `layout/Padding.kt`.
- **S5** qtquick3d `796e5e85`,
  [qtquick3d-2d.qdoc](https://github.com/qt/qtquick3d/blob/796e5e8556f77d71048a94c9df3f3e7b404e3e7f/src/quick3d/doc/src/qtquick3d-2d.qdoc).
- **S6** UnityCsReference `0b5e4793`:
  [WorldSpaceData.cs](https://github.com/Unity-Technologies/UnityCsReference/blob/0b5e4793185fd48e2c5971e0975df8005981fd96/Modules/UIElements/Core/WorldSpaceData.cs),
  `VisualElementTransformData.cs`, `GameObjects/UIDocument.cs` 31 to 44 and 399.
- **S7** Flutter `eca4cad8`, `packages/flutter/lib/src`:
  [widgets/basic.dart](https://github.com/flutter/flutter/blob/eca4cad8bc74a6ff0b262ac7acd5b255775567dc/packages/flutter/lib/src/widgets/basic.dart)
  1562 and 2236, `rendering/rotated_box.dart` 88, `painting/matrix_utils.dart` 200, `rendering/box.dart` 810.
- **S8** React Native `1a3b0f45`, `ReactCommon/react/renderer`:
  [graphics/Transform.cpp](https://github.com/facebook/react-native/blob/1a3b0f4568d61de5c62f9e5384fd200cdc50ac57/packages/react-native/ReactCommon/react/renderer/graphics/Transform.cpp)
  501 to 534, `core/LayoutableShadowNode.cpp` 48 to 72 and 306.
- **S9** pmndrs/uikit `36635854`,
  [packages/uikit/src/transform.ts](https://github.com/pmndrs/uikit/blob/3663585411ab409161c010046f58e8385e0ef27f/packages/uikit/src/transform.ts).
  react/yoga title search through the GitHub API, 2026-12-21.
- **S10** Chromium `bd9a986c`:
  [paint/README.md](https://github.com/chromium/chromium/blob/bd9a986cf0af8d45d87871dfc469b0bf42164157/third_party/blink/renderer/core/paint/README.md)
  212 to 222; `platform/graphics/paint/geometry_mapper.h` 36 and `geometry_mapper_transform_cache.h` 166 to 230;
  `core/paint/paint_layer.cc` 1216 to 1275;
  [bsp_tree.cc](https://github.com/chromium/chromium/blob/bd9a986cf0af8d45d87871dfc469b0bf42164157/components/viz/service/display/bsp_tree.cc),
  `draw_polygon.cc` 23 and 218 to 225; `cc/base/math_util.cc` 34 to 66 and `math_util.h` 55.
- **S11** [GCC 16.1 optimisation options](https://gcc.gnu.org/onlinedocs/gcc-16.1.0/gcc/Optimize-Options.html),
  [Clang 21.1 user's manual](https://releases.llvm.org/21.1.0/tools/clang/docs/UsersManual.html),
  [MSVC /fp](https://learn.microsoft.com/en-us/cpp/build/reference/fp-specify-floating-point-behavior?view=msvc-170).
- **S12** [glibc manual, Errors in Math Functions](https://sourceware.org/glibc/manual/latest/html_node/Errors-in-Math-Functions.html).
- **S13** [CORE-MATH](https://core-math.gitlabpages.inria.fr/), licence text in `src/binary32/sin/sinf.c`. I checked that
  file only.
- **Engine**: `yoga/node/Node.h`, `yoga/style/GridStyle.h`, `yoga/YGNode.cpp`, `yoga/algorithm/PixelGrid.cpp`,
  `nacar/docs/plans/2026-12-21-roadmap.md`, `nacar/docs/reference/measurement-cache.md`.
- **nacar**: `docs/reference/scene/scene.md`, `docs/reference/layout.md`, ADR 0020 and 0039.
