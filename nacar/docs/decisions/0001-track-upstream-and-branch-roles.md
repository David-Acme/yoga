# 0001. Track upstream `main`, and what each branch is for

Status: Accepted, 2026-12-17 (recorded in `NACAR.md`, commit `fbcd93eb`).

## Context

nacar needs a layout engine with fixes and speed that upstream
[react/yoga](https://github.com/react/yoga) does not have yet. The work must
keep taking upstream's changes.

## Decision

- `main` mirrors upstream `main`. It moves only by fast-forward. It takes no
  commit of ours.
- `nacar` is the default branch and nacar's line. It started at upstream
  `b38f9324` (2026-12-10). Upstream is merged into it with a merge commit, after
  the checks pass on the merge result.
- `integrate` collects finished work before it reaches `nacar`. The auditor is
  the only one who merges and pushes.
- Releases that nacar consumes are signed tags
  `nacar-v<upstream base>-<n>` on `nacar`.
- Commits carry no `Signed-off-by`. Sending a change upstream is the owner's
  decision, case by case. Upstream requires the Meta CLA and that trailer.
- The fork's own tools and documents live under `nacar/`.

## Consequences

- Each edit to an upstream file can conflict on a merge. The list of them is in
  [changes from upstream](../changes-from-upstream.md).
- No release tag exists yet. nacar's build still takes upstream 3.2.0 with its
  own patches ([nacar's `conanfile.py`](https://github.com/David-Acme/nacar/blob/wave3/conanfile.py)),
  so no change of this fork reaches nacar through it.
- `NACAR.md` does not name `integrate`. CI does not run on it, see
  [continuous integration](../reference/ci.md).

## Options considered

- **Base the fork on a release tag, such as v3.2.2.** Why it lost is not
  recorded. A later measurement found v3.2.2 much more history-dependent than the
  base chosen ([findings](../spikes/2026-12-17-oracle-findings.md#v322)).
  Reopen: not recorded.
- **Keep patches on a release inside nacar's build.** This is what nacar does
  today. Why the fork replaces it is not recorded. Reopen: not recorded.

## Confirmation

No automated check. The auditor checks on each merge that `main` holds only
upstream commits: `git log upstream/main..main` is empty.

## Sources

- `NACAR.md`, "Branches" and "Upstreaming".
- Merge messages on `integrate`, such as `9eea99ce`.
