# Continuous integration

The fork's workflow is
[`nacar-ci.yml`](../../../.github/workflows/nacar-ci.yml). Upstream's workflows
are disabled in the fork.

It runs on pushes and pull requests to the `nacar` branch, and by hand. It does
not run on pushes to `integrate`. It skips changes that touch only JavaScript
package files or `website/`.

| Job           | What it checks                                                                                                                                                                                            |
| ------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `core`        | The upstream suite on 17 builds: Linux x64 and arm64 (GCC and Clang), macOS arm64 and x64, Windows x64 and arm64, Debug and Release, and one ASan and UBSan build. Each also runs the determinism program |
| `determinism` | All 17 builds printed the same total hash                                                                                                                                                                 |
| `oracle`      | `ctest -L oracle` in GCC and Clang Debug builds                                                                                                                                                           |
| `bench`       | The 45 scenarios give identical counts twice. On a pull request, they are also [compared with the base](benchmark.md#scenarios)                                                                           |

The `determinism` job compares the builds with each other. It does not compare
them with a recorded hash, so a change of results on every platform passes it.

Nothing in CI checks the documentation yet. `nacar/docs/check_docs.py` is ready
for it:

```sh
python3 -m unittest discover -s nacar/docs
python3 nacar/docs/check_docs.py
```
