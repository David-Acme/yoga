# Merge upstream

The branch roles are [decision 0001](../decisions/0001-track-upstream-and-branch-roles.md).
No upstream merge has been made yet: the fork still starts at `b38f9324`. Check
these steps on the first one and correct this page.

## 1. Update `main`

```sh
git fetch upstream
git switch main
git merge --ff-only upstream/main
```

`main` takes no commits of ours.

## 2. Merge into a work branch

Start a branch from `integrate` and merge `main` with a merge commit. Do not
rebase.

```sh
git switch -c merge-upstream integrate
git merge --no-ff main
```

## 3. Resolve

Everything under `nacar/` and `NACAR.md` is ours and cannot conflict. Conflicts
can happen in the upstream files the fork edits, listed in
[changes from upstream](../changes-from-upstream.md). If `enums.py` changed, run
`python3 enums.py` and check that no errata number collides with ours.

If upstream now fixes something the fork also fixes, keep one implementation and
update [changes from upstream](../changes-from-upstream.md).

## 4. Run the checks on the merge result

- The upstream suite, GCC and Clang, Debug and Release, and with ASan and UBSan.
- The [oracle](../../oracle/README.md). A count that moves needs an explanation,
  and the baseline changes in the same commit.
- The [determinism program](../../determinism/README.md).
- The [benchmark](measure-a-performance-change.md) against the commit before the
  merge. An upstream change can cost instructions: report it.
- [Browser parity](../../browser-parity/README.md), if fixtures changed.

## 5. Land it

The auditor merges it. `NACAR.md` asks that upstream reaches `nacar` only after
these checks pass on the merge result.
