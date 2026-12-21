# Changelog

## Unreleased

- Pixel rounding works from unrounded absolute edges, so touching boxes stay
  touching and cached layouts round like new ones; the pass can now call the
  clone callback, and `YGErrataPixelGridRoundingFeedsLayout` restores the old
  results ([react/yoga#2068](https://github.com/react/yoga/pull/2068)).
