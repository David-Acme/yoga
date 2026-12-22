# Grid items and the definiteness of their height

> **Dated study.** Date: 2026-12-22. Base commit: `38c85089`.
>
> **Still valid:** all of it.
>
> **Overtaken:** the two walks under "Not decided here" are fixed
> ([changes from upstream](../changes-from-upstream.md#a-grid-container-reads-no-flex-direction)).
>
> The reduced trees of the two walks below are not in the repository.

## Question

A grid item with its own height and a percentage flex basis was taken for an item
of a column, because the grid's `flex-direction` is `column` by default. Its
height then counted as indefinite, and a live tree could give a child of the item
0 where a new tree gave 40. What do browsers do, for grid and grid lanes, and
what else reads a grid container's `flex-direction`?

## Verdict

A grid container's items have their own height, or that of their area, whatever
the container's `flex-direction`. That holds for `grid`, and for `grid-lanes`
with `ExperimentalFeature::GridLanes`. Without the feature, `grid-lanes` is laid
out as a flex container and keeps the column rule.

Under the default errata no random tree now changes with a grid container's
`flex-direction`. Without errata two other walks still read it; neither is
changed here.

## Grid lanes in Chrome

A child with a percentage basis of 50% in a lanes item. Chrome 159 with
`CSSGridLanesLayout`, the engine with the experimental feature on. Each value is
the item's height and the child's.

| Lanes                  | Item, container           | Chrome 159 | Before  | Now     |
| ---------------------- | ------------------------- | ---------- | ------- | ------- |
| columns                | auto, no height or 200    | 20, 20     | 20, 20  | 20, 20  |
| columns                | height 80                 | 80, 40     | 80, 40  | 80, 40  |
| columns                | height 80 and basis 50%   | 80, 40     | 80, 20  | 80, 40  |
| rows, 60px row         | auto, stretched           | 60, 30     | 60, 30  | 60, 30  |
| rows, auto row         | auto, stretched           | 20, 10     | 20, 10  | 20, 10  |
| rows, 1fr in 100       | auto, stretched           | 100, 50    | 100, 50 | 100, 50 |
| rows, 60px or auto row | height 80 and basis 50%   | 80, 40     | 80, 40  | 80, 40  |
| rows, 60px row         | auto, `align-self: start` | 20, 20     | 20, 20  | 20, 20  |

The first run of this table did not turn the experimental feature on. It
measured flex containers and led to the opposite rule for columns. Turn the
feature on in every program that draws `grid-lanes`.

## Readers of a grid container's `flex-direction`

Random trees of up to seven nodes, each laid out at nine pairs of sizes with the
four values of `flex-direction` on every grid and grid lanes node, the feature
on.

| Errata  | Base          | Now           |
| ------- | ------------- | ------------- |
| default | 22 of 30,000  | 0 of 30,000   |
| none    | 142 of 30,000 | 106 of 30,000 |

Without the feature 16% of the trees change, because `grid-lanes` is then a flex
container.

The 106 trees come from two places. Neutralising both for grid containers leaves
none; either one alone leaves the trees of the other.

| Where                                  | Trees | Effect                                                                                                                                                                                                   |
| -------------------------------------- | ----- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `MinContent.h`, `childrenAddUp`        | 95    | The min-content width of a grid with `row` adds its items. A grid with two 30 wide items in one column, shrunk in a 10 wide row, is 30 wide with `column` and in Chrome, and 60 with `row`.              |
| `FlexBasis.h`, `isRowThatShrinksToFit` | 11    | A grid that is an item of a row is measured without the row's width only with `row`. A grid holding a 60 wide text, in a row in a 40 wide column, is 60 wide with `row` and in Chrome, 40 with `column`. |

The other readers of `flex-direction` either exclude grid containers
(`isColumnStretchEdge`, the zero-height column test, `resolveChildAlignment`,
absolute layout), run only for flex containers (the flex algorithm and its basis
and max-content paths, `isBaselineLayout`), give the same result for every value
(`Node::setPosition`, checked with insets on both sides), or only mark a cached
result to be compared (`markColumnOfReader`).

## Not decided here

Both walks change the layout of new trees when fixed, and only without the
errata that keep the old minimum size and the old fit-content rows. They need
their own change.
