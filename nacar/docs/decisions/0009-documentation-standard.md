# 0009. Documentation standard

Status: Proposed, 2026-12-21. The owner asked for recommended practice. This
record waits for the owner or the auditor.

## Context

The fork's documents were long studies written one per task. Current facts, old
counts and plans were mixed. The owner wants polished documentation that keeps
the first documents, so that old mistakes are not repeated. Every later change is
documented this way.

## Decision

All fork documents are under `nacar/`, with `NACAR.md` as the entry point, so
that upstream merges do not conflict. Each page has one kind and one purpose:

| Kind         | Holds                                          |
| ------------ | ---------------------------------------------- |
| `decisions/` | Why                                            |
| `reference/` | What is true today. Neutral, no opinions       |
| `guides/`    | How to do one task, for someone who knows C++  |
| `spikes/`    | Dated studies and experiments, failed ones too |
| `plans/`     | Work ahead                                     |

- One page owns each fact. Others link to it.
- Each change updates the pages it makes wrong, in the same commit.
- `nacar/CHANGELOG.md` follows Keep a Changelog, for people who use the engine.
  Dates are `YYYY-MM-DD`.
- Pages are in English, in short plain sentences, formatted with Prettier. They
  hold no local path, user name, session link or machine detail.
- Decision records follow [the index rules](README.md#rules).

One difference from the sources is on purpose. Google's guide says to delete
dead documents. The fork keeps the original studies, with a status header and out
of the current pages, because the owner wants past mistakes to stay visible.

## Consequences

- A change costs a page edit.
- A study's figures are never updated. The current value lives in one reference
  page or file.

## Options considered

- **Keep the long documents where they were.** Lost: a reader cannot tell current
  facts from old ones. Reopen: not expected.
- **Delete the studies once their content is in current pages.** Lost: see above.
  Reopen if the owner no longer needs the history.

## Confirmation

[`check_docs.py`](../check_docs.py) fails on a broken relative link, a record
missing from the index, or a local path. Nothing checks that a page is still
true: review does.

## Sources

- Owner request, 2026-12-21.
- [Diátaxis](https://diataxis.fr/)
- [Google documentation best practices](https://google.github.io/styleguide/docguide/best_practices.html)
- [Microsoft: architecture decision record](https://learn.microsoft.com/en-us/azure/well-architected/architect-role/architecture-decision-record)
- [MADR](https://adr.github.io/madr/)
- [Keep a Changelog 1.1.0](https://keepachangelog.com/en/1.1.0/)
- nacar's [decision records](https://github.com/David-Acme/nacar/tree/wave3/docs/decisions)
