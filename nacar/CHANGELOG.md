# Changelog

## Unreleased

- `width`, `height` and `flex-basis` honour `max-content`
  ([react/yoga#2228](https://github.com/react/yoga/pull/2228)).
- Without the `ContentSizedPercentWidthUnresolved` erratum, percentage flex
  bases follow the current size of the container
  ([react/yoga#2188](https://github.com/react/yoga/pull/2188)).
- Grid lanes items align in the stacking axis
  ([react/yoga#2136](https://github.com/react/yoga/pull/2136)).
- Measured text nodes no longer grow by a pixel on relayout
  ([react/yoga#2054](https://github.com/react/yoga/pull/2054)).
- Flex lines no longer report overflow caused by float rounding
  ([react/yoga#2200](https://github.com/react/yoga/pull/2200)).
- An out-of-range child or grid track index is a fatal error
  ([react/yoga#1971](https://github.com/react/yoga/pull/1971),
  [react/yoga#1973](https://github.com/react/yoga/pull/1973)).
