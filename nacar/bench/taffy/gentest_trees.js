/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Yoga's own fixtures (gentest/fixtures) as trees and Chrome's boxes, in the
// format both readers take. Each test is laid out left to right and right to
// left in the page of gentest's template, and each element's style is written
// out as the longhands that the template and its style attribute give it.
//
//   CHROME=<chrome> node gentest_trees.js <gentest dir> <trees> <answers>
//
// Needs Playwright where Node resolves it. Runs headless.

/* eslint-env browser, node */

'use strict';

const fs = require('fs');
const path = require('path');
const {chromium} = require('playwright');

// The rules of test-template.html that reach a fixture's elements
const DEFAULTS =
  'box-sizing:border-box;position:relative;border:0 solid black;margin:0;' +
  'padding:0;display:flex;flex-direction:column;align-items:stretch;' +
  'flex-shrink:0';
const NOT_GRID = ';align-content:flex-start;justify-content:flex-start';

function extract({direction, defaults, notGrid}) {
  const container = document.getElementById('container');
  const isGrid = e => /^grid/.test(e.style.display);
  const declarations = (element, root) => {
    const all = document.createElement('div').style;
    all.cssText =
      defaults +
      (isGrid(element) ? '' : notGrid) +
      (root ? ';position:absolute' : '') +
      ';' +
      (element.getAttribute('style') || '');
    const out = [];
    for (let i = 0; i < all.length; i++) {
      const name = all[i];
      const value = all.getPropertyValue(name);
      // What `border:` sets beside the widths paints only
      if (!/^border-(image|.*-(style|color)$)/.test(name)) {
        out.push(`${physical(element, name)}:${value}`);
      }
    }
    return (
      named(out)
        .join(';')
        // The spelling of `stretch` that Chrome takes
        .replace(/-webkit-fill-available/g, 'stretch')
    );
  };
  // `grid-area: name` reads back as its four lines, each of that name
  const named = out => {
    const lines = /^grid-(row|column)-(start|end):/;
    const names = new Set(
      out.filter(d => lines.test(d)).map(d => d.replace(lines, '')),
    );
    const [name] = names;
    return names.size === 1 &&
      /^[a-z_]/i.test(name) &&
      !/^(auto|span)/.test(name)
      ? [...out.filter(d => !lines.test(d)), `grid-area:${name}`]
      : out;
  };
  // Logical sides as the physical ones they name in horizontal writing
  const physical = (element, name) => {
    const rtl = getComputedStyle(element).direction === 'rtl';
    const sides = {
      'inline-start': rtl ? 'right' : 'left',
      'inline-end': rtl ? 'left' : 'right',
      'block-start': 'top',
      'block-end': 'bottom',
    };
    return name
      .replace(/(inline|block)-(start|end)/, side => sides[side])
      .replace(/^inset-/, '');
  };
  // Before anything is measured: the template aligns content of the others
  for (const element of container.querySelectorAll('*')) {
    if (isGrid(element)) {
      element.setAttribute('data-gentest-grid', '');
    }
  }
  const tests = [];
  for (const root of container.children) {
    root.style.direction = direction;
    let index = 0;
    const answers = [];
    const walk = (element, parent) => {
      const isRoot = parent === null;
      const rect = element.getBoundingClientRect();
      let attributes = ` class=n data-i=${index++} style="${declarations(element, isRoot).replace(/"/g, "'")}"`;
      const text = element.children.length === 0 ? element.innerText : '';
      if (text) {
        attributes += ` data-measure="intrinsic:${encodeURIComponent(text)}"`;
      }
      if (isRoot) {
        attributes += ' data-page="owner" data-round="1"';
        if (root.dataset.experiments) {
          attributes += ` data-experiments="${root.dataset.experiments}"`;
        }
        answers.push('_', '_');
      } else {
        const from = parent.getBoundingClientRect();
        answers.push(
          Math.round(rect.left) - Math.round(from.left),
          Math.round(rect.top) - Math.round(from.top),
        );
      }
      answers.push(
        Math.round(rect.right) - Math.round(rect.left),
        Math.round(rect.bottom) - Math.round(rect.top),
      );
      let html = `<div${attributes}>`;
      for (const child of element.children) {
        html += walk(child, element);
      }
      return html + '</div>';
    };
    const disabled = root.dataset.disabled === 'true';
    tests.push({id: root.id, disabled, html: walk(root, null), answers});
  }
  return tests;
}

async function main() {
  const [gentest, treesPath, answersPath] = process.argv.slice(2);
  if (!answersPath || !process.env.CHROME) {
    console.error(
      'usage: CHROME=<chrome> node gentest_trees.js <gentest dir> <trees> <answers>',
    );
    process.exit(2);
  }
  const font = fs
    .readFileSync(path.join(gentest, 'fonts/Ahem.ttf'))
    .toString('base64');
  const template = fs
    .readFileSync(path.join(gentest, 'test-template.html'), 'utf8')
    .replace('%FONT_PATH%', `data:font/ttf;base64,${font}`);
  const fixtures = fs
    .readdirSync(path.join(gentest, 'fixtures'), {recursive: true})
    .filter(name => name.endsWith('.html'))
    .sort();

  const browser = await chromium.launch({
    headless: true,
    executablePath: process.env.CHROME,
  });
  const page = await browser.newPage();
  console.error(browser.version());
  const trees = [];
  const answers = [];
  for (const name of fixtures) {
    const fixture = fs.readFileSync(
      path.join(gentest, 'fixtures', name),
      'utf8',
    );
    for (const direction of ['ltr', 'rtl']) {
      await page.setContent(template.replace('%FIXTURE%', () => fixture));
      await page.evaluate(() => document.fonts.ready);
      const tests = await page.evaluate(extract, {
        direction,
        defaults: DEFAULTS,
        notGrid: NOT_GRID,
      });
      tests.forEach((test, i) => {
        // Yoga's own suite skips the disabled ones: it knows it fails them
        const skipped = test.disabled ? 'disabled:' : '';
        const id = `${skipped}${name.replace(/\.html$/, '')}/${test.id || i}/${direction}`;
        trees.push(`${id}\tmax\tmax\t${test.html.replace(/[\t\n]/g, ' ')}`);
        answers.push(`${id} ${test.answers.join(' ')}`);
      });
    }
  }
  await browser.close();
  fs.writeFileSync(treesPath, trees.join('\n') + '\n');
  fs.writeFileSync(answersPath, answers.join('\n') + '\n');
}

main().catch(error => {
  console.error(error);
  process.exit(1);
});
