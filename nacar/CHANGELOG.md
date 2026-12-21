# Changelog

What changes for people who use the engine.

## [Unreleased]

### Performance

- Layout runs about 3% fewer instructions, because processed dimensions are now
  computed when a style is written. Each `Style` is 16 bytes larger; `Node` is
  unchanged.
