# Changelog

What changes for people who use the engine. The format is
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Dates are
`YYYY-MM-DD`. No release has been tagged yet. The detail of each entry is in
[changes from upstream](docs/changes-from-upstream.md), which compares with
upstream `b38f9324`.

## [Unreleased]

### Added

- Tools to check the engine: a history-independence test, a cross-platform
  determinism hash, instruction and cycle benchmarks and allocation tests. They are off
  by default and add nothing to the library.
- An optional depth axis for C and C++, experimental: depth styles,
  `YGNodeCalculateLayout3D`, and the depth and z of each node
  ([depth](docs/reference/depth.md)). Trees that do not use it lay out as before.

### Changed

- In C++, the public C enums have the type `int`. The binary interface is the
  same.
- The library's build turns floating-point contraction off itself, so an app
  gets the same layout bits on arm64 and x86-64 without passing a flag.

### Fixed

- A child replaced by `YGNodeSwapChild` no longer points at its old parent, which
  used freed memory once that parent was gone. Its results are reset, as after
  `YGNodeRemoveChild`.
- A new child put in place with `YGNodeSwapChild` is laid out. Before, the parent
  could answer from its cache and leave the child without a size.
- A node changed under a `display: none` parent is laid out again when it is
  shown, and a child inserted there no longer gets a NaN size.
- An app built with `-ffast-math` gets the right layout. Before, GCC built a
  library that gave NaN sizes.
- Taking the complement of an errata flag is no longer undefined behaviour in
  C++.

### Performance

- A relayout no longer allocates for flex lines of up to 16 items.
- Flex layout runs fewer instructions. The library is a few kilobytes larger.
- Layout runs about 3% fewer instructions, because width, height and their limits
  are now resolved when a style is written. Each `Style` is 16 bytes larger;
  `Node` is unchanged.
- A node is 24 bytes smaller: 664 bytes on 64-bit with GCC and Clang. A node
  that sets a baseline, dirtied or min-content callback, or a min-content size,
  allocates a 32-byte block for them.
