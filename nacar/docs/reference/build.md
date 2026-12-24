# Build options and flags

## Fork options

| CMake option        | Default | Builds                                                                        |
| ------------------- | ------- | ----------------------------------------------------------------------------- |
| `NACAR_ORACLE`      | OFF     | The [history-independence oracle](../../oracle/README.md)                     |
| `NACAR_ORACLE_FUZZ` | OFF     | The oracle's libFuzzer target. Needs Clang                                    |
| `NACAR_DETERMINISM` | OFF     | The [determinism program](../../determinism/README.md)                        |
| `NACAR_BENCH`       | OFF     | The [benchmark and footprint tools](benchmark.md). Needs the Valgrind headers |

## Flags

- The language is C++20 (`cmake/project-defaults.cmake`).
- GCC and Clang build with `-Wall -Werror`. MSVC builds with `/W4 /WX`.
- A `Release` build is `-O2`. `project-defaults.cmake` adds `-O2` after CMake's
  `-O3`, and the last flag wins.

## Floating-point contraction

The library's build turns contraction off for its own sources, so that every
compiler gives [the same bits](../decisions/0004-determinism-and-floating-point.md).
No user flag is needed, and the library's options follow `CMAKE_CXX_FLAGS`.

It turns fast math off in the same places: `-ffast-math` assumes there is no NaN,
and Yoga's undefined value is one. With GCC and Clang the option is
`-fno-fast-math`, before the one in the table. An app may still use
`-ffast-math` for its own code, but then `YGFloatIsUndefined` is the way to test
a value, not a comparison compiled there.

| Build                                                  | Option of the library's sources                         |
| ------------------------------------------------------ | ------------------------------------------------------- |
| CMake (also `java/` and Android Gradle), GCC and Clang | `-ffp-contract=off` (`yoga/CMakeLists.txt`)             |
| CMake, MSVC 19.30 (Visual Studio 2022) and newer       | `/fp:precise`, which no longer contracts                |
| CMake, MSVC older than 19.30                           | `/fp:strict`                                            |
| CMake, clang-cl                                        | also `/clang:-ffp-contract=off`                         |
| `javascript/` (WebAssembly)                            | `-ffp-contract=off`                                     |
| Swift package                                          | `-ffp-contract=off` as an unsafe flag (`Package.swift`) |

Microsoft documents the change of `/fp:precise` in Visual Studio 2022 under
[/fp](https://learn.microsoft.com/en-us/cpp/build/reference/fp-specify-floating-point-behavior),
for every architecture. SwiftPM refuses unsafe flags only in a dependency taken
by version number (or from a registry). The fork's tags are not version numbers.

Code that only includes the public headers (`yoga/*.h`) needs no flag: they do
no layout arithmetic. Code that includes internal headers and calls the layout
functions defined there (`algorithm/FlexBasis.h`, `algorithm/MinContent.h`)
compiles its own copy of them, and must pass the flag itself.

`ctest -L determinism` fails if a library source loses either option.

## The generated tests

`tests/generated/` holds more than 200 small files, and almost all of the compile
time of each one is `gtest.h`. `tests/CMakeLists.txt` compiles them in 24 groups
with CMake's `UNITY_BUILD` in `GROUP` mode, which needs CMake 3.18. With an older
version they are compiled one by one, as upstream does. A file's name decides its
group, so a new test changes one group only. The tests written by hand stay
separate, because their local helpers may share names.

## A build for the fork's checks

```sh
cmake -S . -B build/check -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNACAR_ORACLE=ON -DNACAR_DETERMINISM=ON -DNACAR_BENCH=ON
cmake --build build/check
ctest --test-dir build/check/tests -j 2
ctest --test-dir build/check -L oracle -j 2
ctest --test-dir build/check -L determinism
```

The upstream instructions for tests, fixtures and formatting are in
[CONTRIBUTING.md](../../../CONTRIBUTING.md) and [README.md](../../../README.md).

## A clean verification build

Set `CCACHE_DISABLE=1` for a build whose result you will report, and use a new
build directory. See [lessons](../lessons.md).
