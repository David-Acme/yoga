# 0012. The library's build turns contraction off

Status: Accepted, 2026-12-21 (auditor). It replaces the first consequence of
[0004](0004-determinism-and-floating-point.md) ("the guarantee holds only for
builds that pass the flag") and how CI builds in its decision. The rest of 0004
stands.

## Context

The fork promises the same layout bits from every compiler. GCC contracts
`a * b + c` into FMA by default in C++, Clang does within one expression, and on
arm64 FMA is always available. Only CI and the developers' commands passed
`-ffp-contract=off`, so an app that built the library without it got other bits:
with GCC and `-march=x86-64-v3` the determinism hash changes.

## Decision

- Every build of the library in this repository turns contraction off for the
  library's own sources ([build](../reference/build.md#floating-point-contraction)).
- They turn fast math off too (`-fno-fast-math`). It assumes that no value is a
  NaN, and Yoga's undefined value is one.
- The options are private. Users of the public headers do not get them.
- CI passes no floating-point flag, so its arm64 builds test the library's own.

## Consequences

- A user flag cannot turn contraction or fast math on again in these builds.
  Before, GCC with `-ffast-math` built a library that gave NaN sizes.
- The layout may run a little slower than a contracted build on FMA hardware.
  Not measured.
- The Swift package carries an unsafe flag. SwiftPM refuses it in a dependency
  taken by version number; the fork has no such tags.
- A build system outside this repository must pass the flags itself.

## Options considered

- **Require the flag from each app.** Lost: the promise then depends on habit.
  Reopen: not expected.
- **A public (`INTERFACE`) option on `yogacore`.** Lost: it changes the code of
  the app that links the library, which the public headers do not need. Reopen:
  when a public header does layout arithmetic.
- **`#pragma STDC FP_CONTRACT OFF` in the sources.** Lost: GCC does not
  implement the pragma, and MSVC spells it differently. Reopen: when the
  compilers agree.
- **Make the engine give the same bits with contraction on.** Lost: each
  expression would have to be rewritten and kept that way. Reopen: when
  contraction is measured to be worth it.
- **Raise the Swift tools version to 6.2 for the unsafe flag.** Lost: it drops
  older toolchains and only matters for a dependency by version number. Reopen:
  when the fork tags version numbers.

## Confirmation

`ctest -L determinism` reads the compile commands and fails if a library source,
`javascript/` or `Package.swift` lacks the option. CI's determinism job fails if
an arm64 build prints another hash.

## Sources

- [GCC: `-ffp-contract`](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html)
- [Clang: floating-point semantic modes](https://clang.llvm.org/docs/UsersManual.html#controlling-floating-point-behavior)
- [MSVC: `/fp`](https://learn.microsoft.com/en-us/cpp/build/reference/fp-specify-floating-point-behavior)
- SwiftPM: `unsafeAllowedPackages` in
  [`Workspace+Manifests.swift`](https://github.com/swiftlang/swift-package-manager/blob/main/Sources/Workspace/Workspace%2BManifests.swift)
