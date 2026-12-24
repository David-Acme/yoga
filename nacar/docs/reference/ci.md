# Continuous integration

The fork's workflow is
[`nacar-ci.yml`](../../../.github/workflows/nacar-ci.yml). Upstream's workflows
are disabled in the fork.

It runs on pushes and pull requests to the `nacar` branch, and by hand. It does
not run on pushes to `integrate`. It skips changes that touch only JavaScript
package files or `website/`.

| Job           | What it checks                                                                                                                                                                                           |
| ------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `docs`        | [`check_docs.py`](../check_docs.py): links, the decision index and private data. The checker's own tests                                                                                                 |
| `core`        | The upstream suite on 17 builds: Linux x64 and arm64 (GCC and Clang), macOS arm64 and x64, Windows x64 and arm64, Debug and Release, and one ASan and UBSan build. Each also runs `ctest -L determinism` |
| `tsan`        | `yogathreadtests`, the tests with threads, in a Clang Debug build under ThreadSanitizer, which stops at the first data race ([what may run at once](threads.md))                                         |
| `android`     | The Android binding compiles for its four ABIs                                                                                                                                                           |
| `javascript`  | The JavaScript binding builds, its tests and types pass, every package passes the linter, and the generated tests belong to their fixtures                                                               |
| `determinism` | All 17 builds printed the [recorded hashes](../../determinism/README.md#recorded-hashes)                                                                                                                 |
| `oracle`      | `ctest -L oracle` in GCC and Clang Debug builds                                                                                                                                                          |
| `bench`       | Every scenario gives identical counts twice. On a pull request, they are also [compared with the base](benchmark.md#scenarios)                                                                           |

The Windows builds use the Visual Studio generator, which compiles the files of a
target one at a time unless MSBuild's Multi-ToolTask is on. The workflow turns it
on with `CMAKE_VS_GLOBALS`. The generated tests are compiled
[in groups](build.md#the-generated-tests) in every job.

The macOS arm64 builds run on `macos-26`. On 2026-12-22 GitHub gave no machine to
most arm64 jobs, on `macos-15` or `macos-26`, and ended them after 15 minutes in
the queue. The run then counts as failed, and `determinism` compares the hashes
of the builds that did run.

No job passes a floating-point flag, so the builds test the library's
[own](build.md#floating-point-contraction).
