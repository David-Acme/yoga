# Lay out depth

Use this to give a tree a third axis, so that 3D content and flat content share
a layout. The API is experimental; the rules are in the
[reference](../reference/depth.md).

## 1. Give depth to the content that has it

Set a depth only where there is 3D content, or a box that must have a depth.
Everything else stays flat at no cost.

The example is a model above a flat name card, with the card in front of the
model. The column takes the whole depth of the window, and the model may use at
most half of it.

```c
#include <stdio.h>
#include <yoga/Yoga.h>

static void print(const char* name, YGNodeConstRef node) {
  printf(
      "%-7s depth %3g  z %3g\n",
      name,
      YGNodeLayoutGetDepth(node),
      YGNodeLayoutGetZ(node));
}

int main(void) {
  YGNodeRef window = YGNodeNew();
  YGNodeStyleSetAlignItems(window, YGAlignFlexStart);

  YGNodeRef profile = YGNodeNew();
  YGNodeStyleSetWidth(profile, 120);
  YGNodeStyleSetDepthPercent(profile, 100);
  YGNodeStyleSetDepthAlignItems(profile, YGDepthAlignFront);
  YGNodeInsertChild(window, profile, 0);

  YGNodeRef model = YGNodeNew();
  YGNodeStyleSetHeight(model, 60);
  YGNodeStyleSetDepth(model, 80);
  YGNodeStyleSetMaxDepthPercent(model, 50);
  YGNodeInsertChild(profile, model, 0);

  YGNodeRef card = YGNodeNew();
  YGNodeStyleSetHeight(card, 20);
  YGNodeInsertChild(profile, card, 1);

  const float depths[] = {100, YGUndefined};
  for (int i = 0; i < 2; i++) {
    YGNodeCalculateLayout3D(window, 400, 300, depths[i], YGDirectionLTR);
    printf("availableDepth %g\n", depths[i]);
    print("window", window);
    print("profile", profile);
    print("model", model);
    print("card", card);
  }

  YGNodeFreeRecursive(window);
  return 0;
}
```

## 2. Say how much depth there is

Pass `YGNodeCalculateLayout3D` the depth of the box around the root, or
`YGUndefined` when there is none. The example prints:

```text
availableDepth 100
window  depth 100  z   0
profile depth 100  z   0
model   depth  50  z  50
card    depth   0  z 100
availableDepth nan
window  depth  80  z   0
profile depth  80  z   0
model   depth  80  z   0
card    depth   0  z  80
```

With 100 of depth, the window and the column are 100 deep, so the model's 50%
maximum holds it to 50. Without it, the column is only as deep as its content, a
percentage has nothing to resolve against, and both percentages do nothing.

## 3. Let a model shrink to the window

A model that scales as a whole needs a
[3D measure function](../reference/depth.md#depth-limits-and-3d-leaves). It is
offered the depth around it with the width and height, so a shallow window
makes the model smaller and the row around it adapts.

```c
#include <stdio.h>
#include <yoga/Yoga.h>

// A model 200 wide, 150 high and 200 deep, which shrinks as a whole to what it
// is offered
static YGSize3D measureModel(
    YGNodeConstRef node,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  (void)node;
  float scale = 1;
  if (widthMode != YGMeasureModeUndefined && width / 200 < scale) {
    scale = width / 200;
  }
  if (heightMode != YGMeasureModeUndefined && height / 150 < scale) {
    scale = height / 150;
  }
  if (depthMode != YGMeasureModeUndefined && depth / 200 < scale) {
    scale = depth / 200;
  }
  YGSize3D size = {
      widthMode == YGMeasureModeExactly ? width : 200 * scale,
      heightMode == YGMeasureModeExactly ? height : 150 * scale,
      200 * scale};
  return size;
}

static void print(const char* name, YGNodeConstRef node) {
  printf(
      "%-6s left %3g  width %3g  height %3g  depth %3g\n",
      name,
      YGNodeLayoutGetLeft(node),
      YGNodeLayoutGetWidth(node),
      YGNodeLayoutGetHeight(node),
      YGNodeLayoutGetDepth(node));
}

int main(void) {
  YGNodeRef window = YGNodeNew();
  YGNodeStyleSetFlexDirection(window, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(window, YGAlignFlexStart);

  YGNodeRef model = YGNodeNew();
  YGNodeSetMeasureFunc3D(model, measureModel);
  YGNodeInsertChild(window, model, 0);

  YGNodeRef label = YGNodeNew();
  YGNodeStyleSetWidth(label, 80);
  YGNodeStyleSetHeight(label, 20);
  YGNodeInsertChild(window, label, 1);

  const float depths[] = {YGUndefined, 100};
  for (int i = 0; i < 2; i++) {
    YGNodeCalculateLayout3D(window, 600, 300, depths[i], YGDirectionLTR);
    printf("availableDepth %g\n", depths[i]);
    print("window", window);
    print("model", model);
    print("label", label);
  }

  YGNodeFreeRecursive(window);
  return 0;
}
```

With no depth around it, the model takes its natural size. In a window 100 deep
it is offered at most 100, so it halves in all three axes and the label moves
left:

```text
availableDepth nan
window left   0  width 600  height 300  depth 200
model  left   0  width 200  height 150  depth 200
label  left 200  width  80  height  20  depth   0
availableDepth 100
window left   0  width 600  height 300  depth 100
model  left   0  width 100  height  75  depth 100
label  left 100  width  80  height  20  depth   0
```

## 4. Draw with z

`YGNodeLayoutGetZ` is measured from the parent's back face, towards the viewer.
Add it up from the root, as you do with left and top.

## 5. Lay out again after a change

A change of a depth style does not make the tree dirty. Call
`YGNodeCalculateLayout3D` after any change, including one that only moves things
in depth. When what a model measures changes, call `YGNodeMarkDirty` on it, as
for text.
