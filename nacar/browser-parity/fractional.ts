/**
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import * as fs from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {dirname, join, parse, resolve} from 'node:path';
import {fileURLToPath, pathToFileURL} from 'node:url';
import {randomUUID} from 'node:crypto';
import {Builder} from 'selenium-webdriver';
import type {WebDriver} from 'selenium-webdriver';
import {Options} from 'selenium-webdriver/chrome.js';
import minimist from 'minimist';
import {glob} from 'glob';
import {createChromePool} from '../../gentest/src/ChromePool.ts';
import type {ChromePool} from '../../gentest/src/ChromePool.ts';
import buildLayoutTree from '../../gentest/src/buildLayoutTree.ts';
import type {LayoutNode} from '../../gentest/src/types.ts';

export interface Box {
  fixture: string;
  index: number;
  test: string;
  direction: 'ltr' | 'rtl';
  node: string;
  left: number;
  top: number;
  width: number;
  height: number;
  style: string;
}

interface RawNode {
  id: string;
  left: number;
  top: number;
  width: number;
  height: number;
  absLeft: number;
  absTop: number;
  absRight: number;
  absBottom: number;
  style: string;
  children: RawNode[];
}

const repoDir = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const gentestDir = join(repoDir, 'gentest');
const fixturesDir = join(gentestDir, 'fixtures');

// Same DOM state as gentest's buildLayoutTree (grid marking, then direction on
// each test element), but without Math.round, so fractions survive. The style
// attribute is read before the direction is written.
const WALK = `
  var direction = arguments[0];
  var container = document.getElementById('container');
  var styles = new Map();
  container.querySelectorAll('*').forEach(function (el) {
    styles.set(el, el.getAttribute('style') || '');
  });
  (function markGrid(parent) {
    for (var i = 0; i < parent.children.length; i++) {
      var child = parent.children[i];
      if (child.style.display === 'grid' || child.style.display === 'grid-lanes') {
        child.setAttribute('data-gentest-grid', '');
      }
      markGrid(child);
    }
  })(container);
  for (var i = 0; i < container.children.length; i++) {
    container.children[i].style.direction = direction;
  }
  function walk(parent, parentRect) {
    var result = [];
    for (var i = 0; i < parent.children.length; i++) {
      var child = parent.children[i];
      var rect = child.getBoundingClientRect();
      result.push({
        id: child.id || '',
        left: rect.left - parentRect.left,
        top: rect.top - parentRect.top,
        width: rect.width,
        height: rect.height,
        absLeft: rect.left,
        absTop: rect.top,
        absRight: rect.right,
        absBottom: rect.bottom,
        style: styles.get(child) || '',
        children: walk(child, rect)
      });
    }
    return result;
  }
  return walk(container, container.getBoundingClientRect());
`;

// gentest's ChromePool hardcodes --force-device-scale-factor=1, so the other
// scales need a pool with the same flags and the factor changed.
function launch(scale: number): Promise<WebDriver> {
  const options = new Options();
  options.addArguments(
    `--force-device-scale-factor=${scale}`,
    '--window-position=0,0',
    '--hide-scrollbars',
    '--headless',
    '--enable-blink-features=CSSGridLanesLayout',
  );
  return new Builder().forBrowser('chrome').setChromeOptions(options).build();
}

function createScaledPool(scale: number, size: number): ChromePool {
  const drivers = Array.from({length: size}, () => launch(scale));
  const available: WebDriver[] = [];
  const waiting: Array<(driver: WebDriver) => void> = [];
  const give = (driver: WebDriver) => {
    const next = waiting.shift();
    if (next) {
      next(driver);
    } else {
      available.push(driver);
    }
  };
  drivers.forEach(p => p.then(give));
  return {
    acquire(): Promise<WebDriver> {
      const driver = available.pop();
      return driver
        ? Promise.resolve(driver)
        : new Promise<WebDriver>(resolve => waiting.push(resolve));
    },
    release: give,
    async shutdown(): Promise<void> {
      const all = await Promise.all(drivers);
      await Promise.all(all.map(d => d.quit()));
    },
  };
}

function checkRounding(
  raw: RawNode[],
  rounded: LayoutNode[],
  path: string,
  problems: string[],
): number {
  if (raw.length !== rounded.length) {
    problems.push(`${path}: ${raw.length} nodes vs ${rounded.length}`);
    return 0;
  }
  let count = 0;
  raw.forEach((r, i) => {
    const g = rounded[i];
    const where = `${path} / ${r.id || i}`;
    const actual = [
      Math.round(r.left),
      Math.round(r.top),
      Math.round(r.absRight) - Math.round(r.absLeft),
      Math.round(r.absBottom) - Math.round(r.absTop),
    ];
    const expected = [g.left, g.top, g.width, g.height];
    if (r.id !== g.id || actual.some((v, k) => v !== expected[k])) {
      problems.push(
        `${where}: rounded ${actual.join(',')} vs gentest ${expected.join(',')}`,
      );
    }
    count++;
    count += checkRounding(r.children, g.children, where, problems);
  });
  return count;
}

function flatten(
  out: Box[],
  fixture: string,
  index: number,
  test: string,
  direction: 'ltr' | 'rtl',
  node: RawNode,
  name: string,
  path: string,
): void {
  out.push({
    fixture,
    index,
    test,
    direction,
    node: path,
    left: node.left,
    top: node.top,
    width: node.width,
    height: node.height,
    style: node.style,
  });
  node.children.forEach((child, i) => {
    const childName = name + '_child' + i;
    flatten(
      out,
      fixture,
      index,
      test,
      direction,
      child,
      childName,
      path + ' / ' + childName,
    );
  });
}

async function measureFixture(
  driver: WebDriver,
  fixturePath: string,
  templateWithFont: string,
): Promise<{boxes: Box[]; nodes: number; problems: string[]; version: string}> {
  const fixture = parse(fixturePath).name;
  const source = await fs.readFile(fixturePath, 'utf8');
  const html = templateWithFont.replace('%FIXTURE%', source);
  const page = join(tmpdir(), `nacar-subpixel-${randomUUID()}.html`);
  await fs.writeFile(page, html);
  try {
    await driver.get('file://' + page);
    await driver.executeAsyncScript(`
      var callback = arguments[arguments.length - 1];
      document.fonts.ready.then(callback);
    `);
    const rawLtr = await driver.executeScript<RawNode[]>(WALK, 'ltr');
    const rawRtl = await driver.executeScript<RawNode[]>(WALK, 'rtl');
    const roundedLtr = await buildLayoutTree(driver, 'ltr');
    const roundedRtl = await buildLayoutTree(driver, 'rtl');
    const problems: string[] = [];
    const nodes =
      checkRounding(rawLtr, roundedLtr, fixture + ' ltr', problems) +
      checkRounding(rawRtl, roundedRtl, fixture + ' rtl', problems);
    const boxes: Box[] = [];
    const directions = [
      ['ltr', rawLtr],
      ['rtl', rawRtl],
    ] as const;
    for (const [direction, raw] of directions) {
      raw.forEach((top, index) => {
        flatten(
          boxes,
          fixture,
          index,
          top.id || 'INSERT_NAME_HERE',
          direction,
          top,
          'root',
          'root',
        );
      });
    }
    const caps = await driver.getCapabilities();
    const version = caps.get('browserVersion') as string;
    return {boxes, nodes, problems, version};
  } finally {
    await fs.unlink(page).catch(() => undefined);
  }
}

const argv = minimist(process.argv.slice(2));
const scale = Number(argv.scale ?? 1);
const poolSize = Number(argv['pool-size'] ?? 2);
if (argv.json === undefined || !Number.isFinite(scale) || scale <= 0) {
  console.error(
    'usage: fractional.ts --scale <factor> [--pool-size 2] --json <path>',
  );
  process.exit(2);
}
const outPath = resolve(String(argv.json));

const fixtures = (await glob(`${fixturesDir}/**/*.html`)).sort();
const template = await fs.readFile(
  join(gentestDir, 'test-template.html'),
  'utf8',
);
const fontUrl = pathToFileURL(join(gentestDir, 'fonts/Ahem.ttf')).toString();
const templateWithFont = template.replace('%FONT_PATH%', fontUrl);
const pool =
  scale === 1 ? createChromePool(poolSize) : createScaledPool(scale, poolSize);

let results: Awaited<ReturnType<typeof measureFixture>>[] = [];
try {
  results = await Promise.all(
    fixtures.map(async f => {
      const driver = await pool.acquire();
      try {
        return await measureFixture(driver, f, templateWithFont);
      } finally {
        pool.release(driver);
      }
    }),
  );
} finally {
  await pool.shutdown();
}

const problems = results.flatMap(r => r.problems);
if (problems.length > 0) {
  console.error(problems.slice(0, 20).join('\n'));
  throw new Error(`${problems.length} nodes disagree with gentest rounding`);
}

const boxes = results.flatMap(r => r.boxes);
const out = {
  scale,
  browserVersion: results[0]?.version ?? null,
  fixtures: fixtures.length,
  nodes: results.reduce((sum, r) => sum + r.nodes, 0),
  roundingMismatches: problems.length,
  boxes,
};
await fs.writeFile(outPath, JSON.stringify(out, null, 1) + '\n');
console.log(
  JSON.stringify({
    scale,
    browserVersion: out.browserVersion,
    fixtures: out.fixtures,
    boxes: boxes.length,
    nodesCheckedAgainstGentest: out.nodes,
    roundingMismatches: 0,
  }),
);
