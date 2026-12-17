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
    const instrumented = lines.map((text, i) => {
      if (text.trim() === 'GTEST_SKIP();') {
        return '';
      }
      const m =
        /^(\s*)ASSERT_FLOAT_EQ\(.+, (YGNodeLayoutGet\w+\(\w+\))\);$/.exec(text);
      return m ? `${m[1]}NACAR_YOGA_VALUE(${i + 1}, ${m[2]});` : text;
    });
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
  console.log(JSON.stringify({fixtures, recorded: records.length}));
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

const [command, ...rest] = process.argv.slice(2);
const args = minimist(rest);
if (command === 'compare') {
  await commandCompare(args);
} else if (command === 'yoga') {
  await commandYoga(args);
} else if (command === 'classify') {
  await commandClassify(args);
} else {
  console.error('usage: parity.ts compare|yoga|classify [options]');
  process.exit(2);
}
