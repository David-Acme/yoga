/**
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import * as fs from 'node:fs/promises';
import {execFile} from 'node:child_process';
import {promisify} from 'node:util';
import {basename, dirname, join, resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import minimist from 'minimist';
import type {Box} from './fractional.ts';

const execFileAsync = promisify(execFile);

const repoDir = resolve(dirname(fileURLToPath(import.meta.url)), '../..');

interface Assertion {
  line: number;
  direction: string;
  node: string;
  property: string;
  expected: string;
}

interface TestCase {
  name: string;
  disabled: boolean;
  experiments: string[];
  errata: string | null;
  assertions: Assertion[];
}

interface Change {
  fixture: string;
  test: string;
  line: number;
  direction: string;
  node: string;
  property: string;
  old: string;
  new: string;
}

interface YogaValue {
  fixture: string;
  test: string;
  line: number;
  value: number;
}

export function parseGenerated(source: string): TestCase[] {
  const tests: TestCase[] = [];
  const parents = new Map<string, string>();
  let test: TestCase | null = null;
  let direction = '';
  const lines = source.split('\n');
  for (let i = 0; i < lines.length; i++) {
    const text = lines[i];
    const start = /^TEST\(YogaTest, (\w+)\) \{$/.exec(text);
    if (start) {
      test = {
        name: start[1],
        disabled: false,
        experiments: [],
        errata: null,
        assertions: [],
      };
      tests.push(test);
      parents.clear();
      continue;
    }
    if (test == null) {
      continue;
    }
    if (text.trim() === 'GTEST_SKIP();') {
      test.disabled = true;
    }
    const experiment =
      /YGConfigSetExperimentalFeatureEnabled\(config, YGExperimentalFeature(\w+), true\);/.exec(
        text,
      );
    if (experiment) {
      test.experiments.push(experiment[1]);
    }
    const errata = /YGConfigSetErrata\(config, YGErrata(\w+)\);/.exec(text);
    if (errata) {
      test.errata = errata[1];
    }
    const insert = /YGNodeInsertChild\((\w+), (\w+), \d+\);/.exec(text);
    if (insert) {
      parents.set(insert[2], insert[1]);
    }
    const calc =
      /YGNodeCalculateLayout\(\w+, [^;]*YGDirection(LTR|RTL)\);/.exec(text);
    if (calc) {
      direction = calc[1];
    }
    const assertion =
      /^\s*ASSERT_FLOAT_EQ\((.+), YGNodeLayoutGet(\w+)\((\w+)\)\);$/.exec(text);
    if (assertion) {
      test.assertions.push({
        line: i + 1,
        direction,
        node: nodePath(assertion[3], parents),
        property: assertion[2],
        expected: assertion[1],
      });
    }
  }
  return tests;
}

function nodePath(node: string, parents: Map<string, string>): string {
  const names = [node];
  let parent = parents.get(node);
  while (parent !== undefined) {
    names.unshift(parent);
    parent = parents.get(parent);
  }
  return names.join(' / ');
}

async function listCpp(dir: string): Promise<string[]> {
  return (await fs.readdir(dir)).filter(f => f.endsWith('.cpp')).sort();
}

async function loadTree(dir: string): Promise<Map<string, TestCase[]>> {
  const tree = new Map<string, TestCase[]>();
  for (const file of await listCpp(dir)) {
    const source = await fs.readFile(join(dir, file), 'utf8');
    tree.set(basename(file, '.cpp'), parseGenerated(source));
  }
  return tree;
}

async function compareTrees(oldDir: string, newDir: string) {
  const oldTree = await loadTree(oldDir);
  const newTree = await loadTree(newDir);
  const changes: Change[] = [];
  const problems: string[] = [];
  const disabled: Array<{fixture: string; test: string}> = [];
  let tests = 0;
  let expectations = 0;

  for (const fixture of oldTree.keys()) {
    if (!newTree.has(fixture)) {
      problems.push(`fixture ${fixture}: only in old`);
    }
  }
  for (const [fixture, newTests] of newTree) {
    const oldTests = oldTree.get(fixture);
    if (oldTests === undefined) {
      problems.push(`fixture ${fixture}: only in new`);
      continue;
    }
    const oldByName = new Map(oldTests.map(t => [t.name, t]));
    for (const t of newTests) {
      if (t.disabled) {
        disabled.push({fixture, test: t.name});
      }
      const o = oldByName.get(t.name);
      if (o === undefined) {
        problems.push(`${fixture} ${t.name}: test only in new`);
        continue;
      }
      tests++;
      expectations += t.assertions.length;
      if (
        o.disabled !== t.disabled ||
        o.errata !== t.errata ||
        o.experiments.join() !== t.experiments.join()
      ) {
        problems.push(`${fixture} ${t.name}: metadata differs`);
      }
      if (o.assertions.length !== t.assertions.length) {
        problems.push(`${fixture} ${t.name}: assertion count differs`);
        continue;
      }
      t.assertions.forEach((a, i) => {
        const b = o.assertions[i];
        if (
          a.direction !== b.direction ||
          a.node !== b.node ||
          a.property !== b.property
        ) {
          problems.push(`${fixture} ${t.name}: assertion ${i} key differs`);
          return;
        }
        if (a.expected !== b.expected) {
          changes.push({
            fixture,
            test: t.name,
            line: a.line,
            direction: a.direction,
            node: a.node,
            property: a.property,
            old: b.expected,
            new: a.expected,
          });
        }
      });
    }
    for (const o of oldTests) {
      if (!newTests.some(t => t.name === o.name)) {
        problems.push(`${fixture} ${o.name}: test only in old`);
      }
    }
  }
  return {changes, problems, disabled, tests, expectations, newTree};
}

function sameFloat(a: string, b: number): boolean {
  return Math.fround(Number(a)) === Math.fround(b);
}

function classify(
  change: Change,
  yoga: YogaValue | undefined,
  experimental: boolean,
  disabled: boolean,
): string {
  if (yoga === undefined) {
    return 'unverified';
  }
  if (disabled) {
    return 'c-disabled';
  }
  if (experimental) {
    return 'c-experimental';
  }
  if (sameFloat(change.old, yoga.value)) {
    return 'a-browser-drift';
  }
  if (sameFloat(change.new, yoga.value)) {
    return 'b-committed-wrong';
  }
  return 'c-yoga-matches-neither';
}

async function readJsonList(paths: string[]): Promise<YogaValue[]> {
  const all: YogaValue[] = [];
  for (const p of paths) {
    all.push(...JSON.parse(await fs.readFile(p, 'utf8')));
  }
  return all;
}

async function commandCompare(args: minimist.ParsedArgs): Promise<void> {
  const result = await compareTrees(
    resolve(args['old-dir']),
    resolve(args['new-dir']),
  );
  const summary = {
    tests: result.tests,
    expectations: result.expectations,
    changedExpectations: result.changes.length,
    disabledTests: result.disabled,
    problems: result.problems,
    changes: result.changes,
  };
  if (args.json) {
    await fs.writeFile(args.json, JSON.stringify(summary, null, 2) + '\n');
  }
  console.log(JSON.stringify(summary, null, 2));
}

async function commandYoga(args: minimist.ParsedArgs): Promise<void> {
  const newDir = resolve(args['new-dir']);
  const work = resolve(args.work);
  const build = resolve(args.build);
  const gtestInclude = resolve(
    args['gtest-include'] ??
      join(build, '_deps/googletest-src/googletest/include'),
  );
  const fixtures: string[] = String(args.fixtures).split(',').filter(Boolean);
  await fs.mkdir(work, {recursive: true});
  const records: YogaValue[] = [];

  for (const fixture of fixtures) {
    const source = await fs.readFile(join(newDir, fixture + '.cpp'), 'utf8');
    const lines = source.split('\n');
    const lastInclude = lines.reduce(
      (last, text, i) => (text.startsWith('#include') ? i : last),
      -1,
    );
    if (lines[lastInclude + 1] !== '') {
      throw new Error(`${fixture}: expected a blank line after includes`);
    }
    lines[lastInclude + 1] =
      '#define NACAR_YOGA_VALUE(line, actual) std::printf("NACAR_YOGA %s %d %.9g\\n", ' +
      '::testing::UnitTest::GetInstance()->current_test_info()->name(), ' +
      '(line), static_cast<double>(actual))';
    const pointScale =
      args['point-scale'] === undefined ? null : String(args['point-scale']);
    let configs = 0;
    const instrumented = lines.map((text, i) => {
      if (text.trim() === 'GTEST_SKIP();') {
        return '';
      }
      if (
        pointScale !== null &&
        text.trim() === 'YGConfigRef config = YGConfigNew();'
      ) {
        configs++;
        return `${text} YGConfigSetPointScaleFactor(config, ${pointScale});`;
      }
      const m =
        /^(\s*)ASSERT_FLOAT_EQ\(.+, (YGNodeLayoutGet\w+\(\w+\))\);$/.exec(text);
      return m ? `${m[1]}NACAR_YOGA_VALUE(${i + 1}, ${m[2]});` : text;
    });
    if (pointScale !== null) {
      const tests = lines.filter(text =>
        /^TEST\(YogaTest, \w+\) \{$/.test(text),
      ).length;
      if (configs !== tests) {
        throw new Error(
          `${fixture}: set the point scale in ${configs} of ${tests} tests`,
        );
      }
    }
    const src = join(work, fixture + '.cpp');
    const bin = join(work, fixture + '.bin');
    await fs.writeFile(src, instrumented.join('\n'));
    await execFileAsync('g++', [
      '-std=c++20',
      '-O0',
      '-g',
      `-I${repoDir}`,
      `-I${join(repoDir, 'yoga')}`,
      `-I${join(repoDir, 'tests/generated')}`,
      `-I${gtestInclude}`,
      src,
      join(repoDir, 'tests/util/TestUtil.cpp'),
      join(build, 'yoga/libyogacore.a'),
      join(build, 'lib/libgtest_main.a'),
      join(build, 'lib/libgtest.a'),
      '-lpthread',
      '-o',
      bin,
    ]);
    const {stdout} = await execFileAsync(bin, [], {maxBuffer: 1 << 26});
    for (const line of stdout.split('\n')) {
      const m = /^NACAR_YOGA (\S+) (\d+) (\S+)$/.exec(line);
      if (m) {
        records.push({
          fixture,
          test: m[1],
          line: Number(m[2]),
          value: Number(m[3]),
        });
      }
    }
  }
  if (args.json) {
    await fs.writeFile(args.json, JSON.stringify(records, null, 2) + '\n');
  }
  console.log(
    JSON.stringify({
      fixtures,
      recorded: records.length,
      pointScale: args['point-scale'] ?? 'default',
    }),
  );
}

async function commandClassify(args: minimist.ParsedArgs): Promise<void> {
  const result = await compareTrees(
    resolve(args['old-dir']),
    resolve(args['new-dir']),
  );
  const yogaPaths: string[] = [].concat(args.yoga ?? []).map(String);
  const yoga = await readJsonList(yogaPaths.map(p => resolve(p)));
  const yogaKey = (f: string, t: string, l: number) => `${f}|${t}|${l}`;
  const yogaByKey = new Map(
    yoga.map(y => [yogaKey(y.fixture, y.test, y.line), y]),
  );
  const newByKey = new Map<string, TestCase>();
  for (const [fixture, tests] of result.newTree) {
    for (const t of tests) {
      newByKey.set(`${fixture}|${t.name}`, t);
    }
  }
  const counts: Record<string, number> = {};
  const rows: Array<Change & {yoga: number | null; cls: string}> = [];
  for (const c of result.changes) {
    const t = newByKey.get(`${c.fixture}|${c.test}`);
    const y = yogaByKey.get(yogaKey(c.fixture, c.test, c.line));
    const cls = classify(
      c,
      y,
      (t?.experiments.length ?? 0) > 0,
      t?.disabled ?? false,
    );
    counts[cls] = (counts[cls] ?? 0) + 1;
    rows.push({...c, yoga: y?.value ?? null, cls});
  }
  const disabledAgreement = result.disabled.map(d => {
    const t = newByKey.get(`${d.fixture}|${d.test}`);
    const mismatches: Array<{line: number; expected: string; yoga: number}> =
      [];
    let recorded = 0;
    for (const a of t?.assertions ?? []) {
      const y = yogaByKey.get(yogaKey(d.fixture, d.test, a.line));
      if (y === undefined) {
        continue;
      }
      recorded++;
      if (!sameFloat(a.expected, y.value)) {
        mismatches.push({line: a.line, expected: a.expected, yoga: y.value});
      }
    }
    return {
      fixture: d.fixture,
      test: d.test,
      assertions: t?.assertions.length ?? 0,
      recorded,
      mismatches,
      agree: recorded > 0 && mismatches.length === 0,
    };
  });
  const out = {
    changedExpectations: result.changes.length,
    counts,
    rows,
    disabled: disabledAgreement,
    problems: result.problems,
  };
  if (args.json) {
    await fs.writeFile(args.json, JSON.stringify(out, null, 2) + '\n');
  }
  console.log(JSON.stringify(out, null, 2));
}

const TOLERANCE = 1 / 64;

const PROPERTY_KEY: Record<string, 'left' | 'top' | 'width' | 'height'> = {
  Left: 'left',
  Top: 'top',
  Width: 'width',
  Height: 'height',
};

interface SubpixelRow {
  fixture: string;
  test: string;
  line: number;
  direction: string;
  node: string;
  property: string;
  chrome: number;
  yoga: number;
  diff: number;
  disabled: boolean;
  experimental: boolean;
  style: string;
  cls: string;
}

function compareText(a: string, b: string): number {
  return a < b ? -1 : a > b ? 1 : 0;
}

function subpixelClass(diff: number): string {
  if (diff <= TOLERANCE) {
    return 'exact';
  }
  return diff < 0.5 ? 'sub-pixel' : 'whole-pixel';
}

function boxKey(b: Box): string {
  return `${b.fixture}|${b.test}|${b.direction}|${b.node}`;
}

async function readBoxes(path: string): Promise<{scale: number; boxes: Box[]}> {
  const file = JSON.parse(await fs.readFile(resolve(path), 'utf8'));
  return {scale: file.scale, boxes: file.boxes};
}

async function commandSubpixel(args: minimist.ParsedArgs): Promise<void> {
  const chrome = await readBoxes(String(args.chrome));
  const yogaRecords: YogaValue[] = JSON.parse(
    await fs.readFile(resolve(args.yoga), 'utf8'),
  );
  const tree = await loadTree(resolve(args['new-dir']));
  const boxes = new Map(chrome.boxes.map(b => [boxKey(b), b]));
  const yoga = new Map(
    yogaRecords.map(y => [`${y.fixture}|${y.test}|${y.line}`, y.value]),
  );
  const fixtures = new Set(chrome.boxes.map(b => b.fixture));
  const skippedFixtures = [...tree.keys()].filter(f => !fixtures.has(f));

  const rows: SubpixelRow[] = [];
  const referenced = new Set<string>();
  let unverified = 0;
  for (const [fixture, tests] of tree) {
    if (!fixtures.has(fixture)) {
      continue;
    }
    for (const t of tests) {
      for (const a of t.assertions) {
        const key = `${fixture}|${t.name}|${a.direction.toLowerCase()}|${a.node}`;
        referenced.add(key);
        const box = boxes.get(key);
        const value = yoga.get(`${fixture}|${t.name}|${a.line}`);
        if (box === undefined || value === undefined) {
          unverified++;
          continue;
        }
        const chromeValue = box[PROPERTY_KEY[a.property]];
        const diff = Math.abs(value - chromeValue);
        rows.push({
          fixture,
          test: t.name,
          line: a.line,
          direction: a.direction,
          node: a.node,
          property: a.property,
          chrome: chromeValue,
          yoga: value,
          diff,
          disabled: t.disabled,
          experimental: t.experiments.length > 0,
          style: boxes.get(`${fixture}|${t.name}|ltr|${a.node}`)?.style ?? '',
          cls: subpixelClass(diff),
        });
      }
    }
  }
  const boxesWithoutAssertion = chrome.boxes.filter(
    b => !referenced.has(boxKey(b)),
  ).length;

  const byFixture = new Map<string, SubpixelRow[]>();
  for (const r of rows) {
    const group = byFixture.get(r.fixture);
    if (group) {
      group.push(r);
    } else {
      byFixture.set(r.fixture, [r]);
    }
  }
  const fixtureRows = [...byFixture.keys()].sort(compareText).map(fixture => {
    const group = byFixture.get(fixture) as SubpixelRow[];
    const worst = group.reduce((w, r) => (r.diff > w.diff ? r : w));
    const count = (cls: string) => group.filter(r => r.cls === cls).length;
    return {
      fixture,
      assertions: group.length,
      exact: count('exact'),
      subPixel: count('sub-pixel'),
      wholePixel: count('whole-pixel'),
      class: worst.cls,
      maxDiff: worst.diff,
      worst: {
        test: worst.test,
        node: worst.node,
        direction: worst.direction,
        property: worst.property,
        chrome: worst.chrome,
        yoga: worst.yoga,
        disabled: worst.disabled,
        experimental: worst.experimental,
      },
    };
  });

  const largest = [...rows]
    .sort(
      (a, b) =>
        b.diff - a.diff ||
        compareText(a.fixture, b.fixture) ||
        compareText(a.test, b.test) ||
        a.line - b.line,
    )
    .slice(0, 20);
  const countClass = (cls: string) => rows.filter(r => r.cls === cls).length;
  const countFixtures = (cls: string) =>
    fixtureRows.filter(f => f.class === cls).length;
  const whole = rows.filter(r => r.cls === 'whole-pixel');
  const summary = {
    chromeScale: chrome.scale,
    tolerance: TOLERANCE,
    assertions: rows.length,
    unverified,
    boxesWithoutAssertion,
    skippedFixtures,
    assertionClasses: {
      exact: countClass('exact'),
      'sub-pixel': countClass('sub-pixel'),
      'whole-pixel': countClass('whole-pixel'),
    },
    fixtureClasses: {
      exact: countFixtures('exact'),
      'sub-pixel': countFixtures('sub-pixel'),
      'whole-pixel': countFixtures('whole-pixel'),
    },
    wholePixelInEnabledTests: whole.filter(r => !r.disabled && !r.experimental)
      .length,
    wholePixelInDisabledOrExperimental: whole.filter(
      r => r.disabled || r.experimental,
    ).length,
    fixtures: fixtureRows,
    largest,
  };
  if (unverified !== 0 || boxesWithoutAssertion !== 0) {
    throw new Error(
      `${unverified} assertions without a Chromium box or Yoga value; ` +
        `${boxesWithoutAssertion} Chromium boxes without an assertion`,
    );
  }
  if (args.json) {
    await fs.writeFile(
      resolve(args.json),
      JSON.stringify(summary, null, 2) + '\n',
    );
  }
  console.log(
    JSON.stringify(
      {
        chromeScale: summary.chromeScale,
        tolerance: summary.tolerance,
        assertions: summary.assertions,
        unverified: summary.unverified,
        boxesWithoutAssertion: summary.boxesWithoutAssertion,
        skippedFixtures: summary.skippedFixtures,
        assertionClasses: summary.assertionClasses,
        fixtureClasses: summary.fixtureClasses,
        wholePixelInEnabledTests: summary.wholePixelInEnabledTests,
        wholePixelInDisabledOrExperimental:
          summary.wholePixelInDisabledOrExperimental,
      },
      null,
      2,
    ),
  );
}

async function commandRounded(args: minimist.ParsedArgs): Promise<void> {
  const tree = await loadTree(resolve(args['new-dir']));
  const yogaRecords: YogaValue[] = JSON.parse(
    await fs.readFile(resolve(args.yoga), 'utf8'),
  );
  const yoga = new Map(
    yogaRecords.map(y => [`${y.fixture}|${y.test}|${y.line}`, y.value]),
  );
  const fixtures = new Set(yogaRecords.map(y => y.fixture));
  let assertions = 0;
  let missing = 0;
  const mismatches: Array<Record<string, string | number | boolean>> = [];
  for (const [fixture, tests] of tree) {
    if (!fixtures.has(fixture)) {
      continue;
    }
    for (const t of tests) {
      for (const a of t.assertions) {
        assertions++;
        const value = yoga.get(`${fixture}|${t.name}|${a.line}`);
        if (value === undefined) {
          missing++;
        } else if (!sameFloat(a.expected, value)) {
          mismatches.push({
            fixture,
            test: t.name,
            line: a.line,
            direction: a.direction,
            node: a.node,
            property: a.property,
            expected: a.expected,
            yoga: value,
            disabled: t.disabled,
          });
        }
      }
    }
  }
  console.log(
    JSON.stringify(
      {assertions, missing, mismatchCount: mismatches.length, mismatches},
      null,
      2,
    ),
  );
  if (missing !== 0) {
    throw new Error(`${missing} assertions have no recorded Yoga value`);
  }
}

async function commandDsf(args: minimist.ParsedArgs): Promise<void> {
  const base = await readBoxes(String(args.base));
  const other = await readBoxes(String(args.other));
  const otherBoxes = new Map(other.boxes.map(b => [boxKey(b), b]));
  const baseKeys = new Set(base.boxes.map(boxKey));
  const props = ['left', 'top', 'width', 'height'] as const;
  let values = 0;
  let missing = 0;
  let changedAny = 0;
  let changedOverTolerance = 0;
  let maxDiff = 0;
  const changedFixtures = new Set<string>();
  const diffs: Array<{
    key: string;
    property: string;
    base: number;
    other: number;
    diff: number;
  }> = [];
  for (const b of base.boxes) {
    const o = otherBoxes.get(boxKey(b));
    if (o === undefined) {
      missing++;
      continue;
    }
    for (const p of props) {
      values++;
      const diff = Math.abs(o[p] - b[p]);
      maxDiff = Math.max(maxDiff, diff);
      if (diff > 1e-9) {
        changedAny++;
        diffs.push({
          key: boxKey(b),
          property: p,
          base: b[p],
          other: o[p],
          diff,
        });
      }
      if (diff > TOLERANCE) {
        changedOverTolerance++;
        changedFixtures.add(b.fixture);
      }
    }
  }
  const extra = [...otherBoxes.keys()].filter(k => !baseKeys.has(k)).length;
  const top = diffs
    .sort((a, b) => b.diff - a.diff || compareText(a.key, b.key))
    .slice(0, 10);
  const summary = {
    baseScale: base.scale,
    otherScale: other.scale,
    values,
    missing,
    extra,
    changedAnyPastFloatNoise: changedAny,
    changedOverTolerance,
    maxDiff,
    changedFixtures: [...changedFixtures].sort(compareText),
    top,
  };
  console.log(JSON.stringify(summary, null, 2));
}

const [command, ...rest] = process.argv.slice(2);
const args = minimist(rest);
if (command === 'compare') {
  await commandCompare(args);
} else if (command === 'yoga') {
  await commandYoga(args);
} else if (command === 'classify') {
  await commandClassify(args);
} else if (command === 'subpixel') {
  await commandSubpixel(args);
} else if (command === 'dsf') {
  await commandDsf(args);
} else if (command === 'rounded') {
  await commandRounded(args);
} else {
  console.error(
    'usage: parity.ts compare|yoga|classify|subpixel|dsf|rounded [options]',
  );
  process.exit(2);
}
