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
- The library's CMake files do **not** set `-ffp-contract=off`. CI and the fork's
  build commands pass it in `CMAKE_C_FLAGS` and `CMAKE_CXX_FLAGS`. A consumer
  that wants [the same bits](../decisions/0004-determinism-and-floating-point.md)
  must pass it too.

## A build for the fork's checks

```sh
cmake -S . -B build/check -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-ffp-contract=off -DCMAKE_CXX_FLAGS=-ffp-contract=off \
  -DNACAR_ORACLE=ON -DNACAR_DETERMINISM=ON -DNACAR_BENCH=ON
cmake --build build/check
ctest --test-dir build/check/tests -j 2
ctest --test-dir build/check -L oracle -j 2
```

The upstream instructions for tests, fixtures and formatting are in
[CONTRIBUTING.md](../../../CONTRIBUTING.md) and [README.md](../../../README.md).

## A clean verification build

Set `CCACHE_DISABLE=1` for a build whose result you will report, and use a new
build directory. See [lessons](../lessons.md).
