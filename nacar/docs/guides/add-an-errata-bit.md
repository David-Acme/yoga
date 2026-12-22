# Add an errata bit

Use this when a fix changes the layout of a fresh tree. The policy is
[decision 0003](../decisions/0003-errata-policy.md). The current bits are in the
[registry](../reference/errata.md).

A fix that changes only the result after edits (history), or turns a NaN into a
number, gets no bit.

## 1. Take a bit

Bits 0 to 13, 16 to 18, 21, 22, 24, 27 and 29 are used. Agree the next number with the
auditor before you write code, because other open work may hold it. Never reuse a
number.

## 2. Write the failing test

Add a test under `tests/` that shows the wrong fresh layout, or a fixture under
`gentest/fixtures/` with `data-errata`. Run it, see it fail, and commit it.

## 3. Add the enum

In `enums.py`, add an entry to `ENUMS["Errata"]` before `All`. Write a comment
that says what the old behaviour is and what the specification says, with its
section.

```python
("MyOldBehavior", 1 << 13),
```

Then regenerate every language:

```sh
python3 enums.py
```

It writes `yoga/YGEnums.h`, `yoga/YGEnums.cpp`, `yoga/enums/`, the Java and
Kotlin files under `java/com/facebook/yoga/`, and
`javascript/src/generated/YGEnums.ts`. Commit all of them.

## 4. Keep the old code behind the bit

```cpp
if (node->hasErrata(Errata::MyOldBehavior)) {
  // old behaviour
}
```

Do **not** add the bit to the default set in `yoga/config/Config.h`. `Classic`
and `All` include it without any edit.

## 5. Test both sides

- A default configuration, and one with `YGErrataNone`, give the new layout.
- A configuration with the bit, and one with `YGErrataClassic`, give the old
  layout.

In C++, set it with `YGConfigSetErrata(config, YGErrataMyOldBehavior)`. In a
fixture, use `data-errata="MyOldBehavior"`.

## 6. Check the fork's tools

- The extended oracle pass [draws every flag](../../oracle/README.md#errata-drawn)
  of the enum, so a new bit needs no edit there. The exception is a bit that
  restores a behaviour that depends on earlier layouts, as bit 24 does: a live
  tree then differs from a fresh one by design. Add it to `HISTORY_ERRATA` in
  `nacar/oracle/src/Model.h`.
- Run the [oracle](../../oracle/README.md). Counts must not rise.
- Run the [determinism program](../../determinism/README.md). A spec fix may
  change its hash. Name every tree that changes and say why.
- [Measure the cost](measure-a-performance-change.md).

## 7. Document it

Add the bit to the [registry](../reference/errata.md), the change to
[changes from upstream](../changes-from-upstream.md), and one line to the
[changelog](../../CHANGELOG.md).
