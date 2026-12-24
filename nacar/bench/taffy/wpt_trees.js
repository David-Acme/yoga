/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The flex and grid containers of web-platform-tests as trees, in the format
// both readers take, with Chrome's boxes as the answers.
//
//   CHROME=<chrome> node wpt_trees.js <checkout of wpt> <out dir> <folder>...
//
// Each outermost container of a page is one tree, `<page>#<number>`. Its styles
// are the computed values, so percentages and `auto` stay. A tree is kept only
// when Chrome gives it, alone in an empty page, the boxes it had in the test:
// what a tree cannot say shows there and is left out by name.
//
// Written to <out dir>:
//   raw.tsv      the trees as they are, with `display: block`
//   plain.tsv    those that a style layer can say in fewer words, where Chrome
//                gives the same boxes: a block as a flex column, `left`,
//                `self-start` and `unsafe` as the keyword they stand for
//   chrome.txt   Chrome's boxes, from the parent, for both
//   expected.tsv id, box, what, the test's number, Chrome's number
//   left.tsv     id or page, the reason it is left out
//
// Needs Playwright where Node resolves it, or its folder in PLAYWRIGHT. Runs
// headless and reads nothing from the network.

/* eslint-env browser, node */

'use strict';

const fs = require('fs');
const path = require('path');
const {chromium} = require(process.env.PLAYWRIGHT || 'playwright');

const HOST = 'http://wpt.test/';
const TOLERANCE = 0.05;
const TYPES = {
  '.html': 'text/html',
  '.htm': 'text/html',
  '.xht': 'application/xhtml+xml',
  '.js': 'text/javascript',
  '.css': 'text/css',
  '.png': 'image/png',
  '.svg': 'image/svg+xml',
  '.ttf': 'font/ttf',
};

// Runs in the test's page
function extract() {
  const round = v => +v.toFixed(4);
  const REPLACED =
    /^(img|canvas|svg|video|audio|iframe|object|embed|input|textarea|select|button|meter|progress|fieldset|math)$/;
  const TEXT = [
    'font-family',
    'font-size',
    'font-weight',
    'font-style',
    'font-stretch',
    'line-height',
    'letter-spacing',
    'word-spacing',
    'white-space-collapse',
    'text-wrap-mode',
    'word-break',
    'overflow-wrap',
    'text-transform',
    'hyphens',
    'line-break',
  ];
  // Every property that decides a box, with the value the tree's page starts
  // from: that of `.n`, or the initial one
  const PLAIN = {
    width: 'auto',
    height: 'auto',
    'min-width': 'auto',
    'min-height': 'auto',
    'max-width': 'none',
    'max-height': 'none',
    'margin-left': '0px',
    'margin-right': '0px',
    'margin-top': '0px',
    'margin-bottom': '0px',
    'padding-left': '0px',
    'padding-right': '0px',
    'padding-top': '0px',
    'padding-bottom': '0px',
    'aspect-ratio': 'auto',
  };
  const ITEM = {
    'flex-grow': '0',
    'flex-shrink': '1',
    'flex-basis': 'auto',
    order: '0',
    'align-self': 'auto',
    'justify-self': 'auto',
    'grid-row-start': 'auto',
    'grid-row-end': 'auto',
    'grid-column-start': 'auto',
    'grid-column-end': 'auto',
  };
  const FLEX = {
    'flex-direction': 'row',
    'flex-wrap': 'nowrap',
    'align-items': 'normal',
    'align-content': 'normal',
    'justify-content': 'normal',
    'row-gap': 'normal',
    'column-gap': 'normal',
  };
  const GRID = {
    'align-items': 'normal',
    'justify-items': 'normal',
    'align-content': 'normal',
    'justify-content': 'normal',
    'row-gap': 'normal',
    'column-gap': 'normal',
    'grid-template-columns': 'none',
    'grid-template-rows': 'none',
    'grid-template-areas': 'none',
    'grid-auto-columns': 'auto',
    'grid-auto-rows': 'auto',
    'grid-auto-flow': 'row',
  };
  const CONTAINER = /^(inline-)?(flex|grid|grid-lanes)$/;

  class Left extends Error {}
  // Chrome writes `flex-start` as `flow-start`
  const own = value => value.replace(/\bflow-(start|end)\b/, 'flex-$1');
  // The keyword that one of the page's direction stands for
  const plainOf = (name, value, css, containerCss) => {
    if (!/^(align|justify)-/.test(name)) {
      return value;
    }
    const rtl = containerCss.direction === 'rtl';
    const column =
      /flex/.test(containerCss.display) &&
      /column/.test(containerCss.flexDirection);
    const other =
      css !== containerCss &&
      css.direction !== containerCss.direction &&
      (column ? name.startsWith('align') : name.startsWith('justify'));
    return value
      .replace('unsafe ', '')
      .replace(/^(left|right)$/, side =>
        (column && name === 'justify-content') || (side === 'left') !== rtl
          ? 'start'
          : 'end',
      )
      .replace(/self-(start|end)/, (_, side) =>
        other ? (side === 'start' ? 'end' : 'start') : side,
      );
  };
  const left = reason => {
    throw new Left(reason);
  };
  const escape = text =>
    text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, "'");
  const styleOf = element => {
    const map = element.computedStyleMap();
    return name => String(map.get(name));
  };

  const probe = document.createElement('div');
  const measureText = (textStyle, text, width) => {
    probe.style.cssText =
      `all:initial;display:block;position:absolute;left:0;top:0;width:${width};` +
      textStyle;
    probe.textContent = text;
    const rect = probe.getBoundingClientRect();
    return [rect.width, rect.height];
  };
  // The leaf of a text: its lines, words and spaces, checked against Chrome
  const textLeaf = (parent, text, width) => {
    const css = getComputedStyle(parent);
    const textStyle = TEXT.map(p => `${p}:${css.getPropertyValue(p)}`).join(
      ';',
    );
    const collapses = css.whiteSpaceCollapse === 'collapse';
    const breaks = css.textWrapMode === 'wrap';
    if (!collapses && css.whiteSpaceCollapse !== 'preserve') {
      left('text model');
    }
    const lines = text
      .split('\n')
      .map(l => (collapses ? l.replace(/[ \t]+/g, ' ').trim() : l));
    if (!collapses && breaks && /[ \u200b]/.test(text)) {
      left('text model');
    }
    const shown = lines.join('\n');
    document.body.appendChild(probe);
    try {
      const inLines = `${textStyle};white-space-collapse:${
        collapses ? 'preserve-breaks' : 'preserve'
      }`;
      const oneLine = `${textStyle};white-space:pre`;
      const line = measureText(oneLine, 'X', 'max-content')[1];
      const runs = [];
      for (const [i, content] of lines.entries()) {
        if (i > 0) {
          runs.push('/');
        }
        measureText(oneLine, content, 'max-content');
        const start = probe.getBoundingClientRect().left;
        const node = probe.firstChild;
        const found = breaks
          ? [...content.matchAll(/[^ \u200b]+/g)].map(m => [
              m.index,
              m.index + m[0].length,
            ])
          : content
            ? [[0, content.length]]
            : [];
        if (!found.length) {
          runs.push(0);
        }
        let end = start;
        for (const [j, [from, to]] of found.entries()) {
          const range = document.createRange();
          range.setStart(node, from);
          range.setEnd(node, to);
          const rect = range.getBoundingClientRect();
          if (j > 0) {
            runs.push(round(rect.left - end));
          }
          runs.push(round(rect.width));
          end = rect.right;
        }
      }
      // The baseline: where an empty inline block stands
      measureText(oneLine, 'X', 'max-content');
      const stand = document.createElement('span');
      stand.style.cssText = 'display:inline-block;width:0;height:0';
      probe.appendChild(stand);
      const ascent =
        stand.getBoundingClientRect().bottom -
        probe.getBoundingClientRect().top;
      // The model against Chrome: its two widths, and its lines at the widths
      // that matter
      const size = limit => {
        let longest = 0;
        let all = 0;
        let used = 0;
        let count = 1;
        let widest = 0;
        for (let i = 0; i < runs.length; i += 2) {
          const space = i === 0 ? '/' : runs[i - 1];
          longest = Math.max(longest, runs[i]);
          all = space === '/' ? runs[i] : all + space + runs[i];
          widest = Math.max(widest, all);
          if (space !== '/' && used + space + runs[i] <= limit + 1 / 64) {
            used += space + runs[i];
          } else {
            count += i === 0 ? 0 : 1;
            used = runs[i];
          }
        }
        return {longest, widest, height: count * line};
      };
      const near = (a, b) => Math.abs(a - b) <= 0.05;
      const model = size(Infinity);
      const min = measureText(inLines, shown, 'min-content');
      const max = measureText(inLines, shown, 'max-content');
      const used = measureText(inLines, shown, `${width}px`);
      if (
        !near(min[0], model.longest) ||
        !near(max[0], model.widest) ||
        !near(min[1], size(min[0]).height) ||
        !near(max[1], model.height) ||
        !near(used[1], size(width).height)
      ) {
        left('text model');
      }
      return {
        measure: `text:${round(line)}:${round(ascent)}:${runs.join(',')}`,
        text: shown,
        style: inLines,
      };
    } finally {
      probe.remove();
    }
  };

  const trees = [];
  const expected = [];
  const wanted = new Map();
  const NUMBERS = {
    'data-expected-width': ['w', e => e.offsetWidth],
    'data-expected-height': ['h', e => e.offsetHeight],
    'data-offset-x': ['x', e => e.offsetLeft],
    'data-offset-y': ['y', e => e.offsetTop],
    'data-expected-bounding-client-rect-width': [
      'w',
      e => e.getBoundingClientRect().width,
    ],
    'data-expected-bounding-client-rect-height': [
      'h',
      e => e.getBoundingClientRect().height,
    ],
  };
  for (const element of document.querySelectorAll('*')) {
    for (const {name, value} of element.attributes) {
      if (/^data-(expected|offset|total)-/.test(name)) {
        const [what, read] = NUMBERS[name] || [name, () => NaN];
        const chrome = read(element);
        wanted.set(element, [
          ...(wanted.get(element) || []),
          [what, +value, chrome],
        ]);
      }
    }
  }
  const seen = new Set();

  const tree = root => {
    const elements = [];
    const answers = [];
    let blocks = false;
    let doubt = null;
    let plainer = false;
    const isPositioned = e => {
      const css = getComputedStyle(e);
      return (
        css.position !== 'static' ||
        css.transform !== 'none' ||
        /layout|paint|strict|content/.test(css.contain) ||
        /transform/.test(css.willChange) ||
        css.filter !== 'none' ||
        css.perspective !== 'none'
      );
    };
    // Boxes whose `static` an absolute box below them can see
    const seenStatic = new Set();
    for (const element of root.querySelectorAll('*')) {
      const css = getComputedStyle(element);
      if (css.position === 'absolute' && css.display !== 'none') {
        let up = element.parentElement;
        for (; up !== root && !isPositioned(up); up = up.parentElement) {
          seenStatic.add(up);
        }
        if (up === root && !isPositioned(root)) {
          // Kept when Chrome gives the same boxes with the root as that block
          doubt = 'absolute: containing block outside the tree';
        }
      }
    }

    const walk = (element, parent, block) => {
      const css = getComputedStyle(element);
      const get = styleOf(element);
      const isRoot = parent === null;
      if (css.display === 'none') {
        return null;
      }
      const image =
        element.localName === 'canvas'
          ? [element.width, element.height]
          : element.localName === 'img'
            ? [element.naturalWidth, element.naturalHeight]
            : null;
      if (image && !(image[0] && image[1])) {
        left('replaced element without a size');
      }
      if (!image && REPLACED.test(element.localName)) {
        left(`replaced element: ${element.localName}`);
      }
      if (css.writingMode !== 'horizontal-tb') {
        left('writing-mode');
      }
      if (css.position === 'fixed' || css.position === 'sticky') {
        left(`position: ${css.position}`);
      }
      if (/table|ruby|math/.test(css.display)) {
        left(`display: ${css.display}`);
      }
      if (css.columnCount !== 'auto' || css.columnWidth !== 'auto') {
        left('multi-column');
      }
      if (css.zoom !== '1') {
        left('zoom');
      }
      if (
        /size/.test(css.contain) ||
        css.contentVisibility !== 'visible' ||
        css.containerType !== 'normal'
      ) {
        left('size containment');
      }
      if (
        css.position === 'absolute' &&
        ((css.positionArea && css.positionArea !== 'none') ||
          (css.positionAnchor &&
            !/^(auto|normal|none)$/.test(css.positionAnchor)))
      ) {
        left('anchor positioning');
      }
      for (const pseudo of ['::before', '::after', '::marker']) {
        const content = getComputedStyle(element, pseudo).content;
        if (
          content !== 'none' &&
          content !== 'normal' &&
          getComputedStyle(element, pseudo).display !== 'none'
        ) {
          left('pseudo-element');
        }
      }
      if (element.shadowRoot) {
        left('shadow root');
      }
      if (css.display === 'contents') {
        const children = childrenOf(element, parent, false);
        return {cls: 'm', css: [['display', 'contents']], children};
      }
      seen.add(element);

      const out = [];
      const put = (name, value, containerCss = css) => {
        const said = own(value);
        const plain = plainOf(name, said, css, containerCss);
        plainer ||= plain !== said;
        out.push([name, said, plain]);
      };
      const container = CONTAINER.test(css.display);
      const inner = css.display.replace('inline-', '');
      const index = elements.length;
      elements.push(element);
      const rect = element.getBoundingClientRect();
      if (isRoot) {
        answers.push('_', '_');
      } else {
        const from = parent.getBoundingClientRect();
        answers.push(round(rect.left - from.left), round(rect.top - from.top));
      }
      answers.push(round(rect.width), round(rect.height));
      for (const [what, number, chrome] of wanted.get(element) || []) {
        expected.push([trees.length, index, what, number, chrome]);
      }

      if (container && inner !== 'flex') {
        put('display', inner);
      }
      if (
        css.direction !== (isRoot ? 'ltr' : getComputedStyle(parent).direction)
      ) {
        put('direction', css.direction);
      }
      if (css.boxSizing !== 'border-box') {
        put('box-sizing', css.boxSizing);
      }
      for (const [name, initial] of Object.entries(PLAIN)) {
        const value = get(name);
        if (value !== initial) {
          put(name, value);
        }
      }
      if (
        ['left', 'right', 'top', 'bottom'].some(side =>
          parseFloat(css.getPropertyValue(`border-${side}-width`)),
        )
      ) {
        put('border', '0 solid');
      }
      for (const side of ['left', 'right', 'top', 'bottom']) {
        const width = css.getPropertyValue(`border-${side}-width`);
        if (
          width !== '0px' &&
          !/none|hidden/.test(css.getPropertyValue(`border-${side}-style`))
        ) {
          put(`border-${side}-width`, width);
        }
      }
      if (css.overflowX !== 'visible' || css.overflowY !== 'visible') {
        // The scroll bars of this Chrome take no room
        const [x, y] = [css.overflowX, css.overflowY].map(o =>
          o === 'auto' ? 'scroll' : o,
        );
        put('overflow', x === y ? x : `${x} ${y}`);
      }
      if (isRoot) {
        rootSizes(element, css, get, out);
      } else {
        const parentCss = getComputedStyle(parentBox(element));
        const parentIs = parentCss.display.replace('inline-', '');
        for (const [name, initial] of Object.entries(ITEM)) {
          const value = get(name);
          const applies = CONTAINER.test(parentCss.display)
            ? !name.startsWith('grid') || parentIs !== 'flex'
            : false;
          if (
            applies &&
            value !== initial &&
            !(parentIs !== 'flex' && name.startsWith('flex'))
          ) {
            put(name, value, parentCss);
          }
        }
        if (css.position === 'absolute') {
          put('position', 'absolute');
        } else if (
          css.position === 'static' &&
          !isPositioned(element) &&
          seenStatic.has(element)
        ) {
          put('position', 'static');
        }
        if (css.position !== 'static') {
          for (const side of ['left', 'right', 'top', 'bottom']) {
            if (get(side) !== 'auto') {
              put(side, get(side));
            }
          }
        }
        if (block) {
          if (css.float !== 'none') {
            put('float', css.float);
          }
          if (css.clear !== 'none') {
            put('clear', css.clear);
          }
        }
      }
      if (image) {
        if (get('aspect-ratio') === 'auto') {
          put('aspect-ratio', `auto ${image[0]} / ${image[1]}`);
        }
        return {cls: 'n', index, css: out, children: [], image};
      }
      if (container) {
        for (const [name, initial] of Object.entries(
          inner === 'flex' ? FLEX : GRID,
        )) {
          const value = get(name);
          if (
            value !== initial &&
            !(name === 'justify-items' && value === 'legacy')
          ) {
            put(name, value);
          }
        }
        return {
          cls: 'n',
          index,
          css: out,
          children: childrenOf(element, element, false),
        };
      }
      if (!/^(block|flow-root|list-item|inline-block)$/.test(css.display)) {
        left(`display: ${css.display}`);
      }
      return content(element, css, out, index);
    };
    const parentBox = element => {
      let up = element.parentElement;
      while (getComputedStyle(up).display === 'contents') {
        up = up.parentElement;
      }
      return up;
    };

    // The root sits in a block box as wide as its containing block. What it
    // takes from anything else is resolved here
    const rootSizes = (element, css, get, out) => {
      const drop = names => {
        for (let i = out.length; i-- > 0;) {
          if (names.includes(out[i][0])) {
            out.splice(i, 1);
          }
        }
      };
      const outside = css.position === 'absolute' || css.position === 'fixed';
      const parentCss = getComputedStyle(element.parentElement);
      const px = {width: css.width, height: css.height};
      const shrinks =
        outside ||
        css.float !== 'none' ||
        css.display.startsWith('inline') ||
        CONTAINER.test(parentCss.display);
      for (const [axis, from, to] of [
        ['width', 'left', 'right'],
        ['height', 'top', 'bottom'],
      ]) {
        const value = get(axis);
        const percent = /%|stretch/.test(value);
        if (
          (value === 'auto' &&
            outside &&
            get(from) !== 'auto' &&
            get(to) !== 'auto') ||
          (percent && (outside || (axis === 'height' && definite(element))))
        ) {
          drop([axis]);
          out.push([axis, px[axis]]);
        } else if (value === 'auto' && axis === 'width' && shrinks) {
          out.push([axis, 'fit-content']);
        }
      }
      if (definite(element)) {
        const height = containing(element)[1];
        for (const name of ['min-height', 'max-height']) {
          const value = get(name);
          if (/^[\d.]+%$/.test(value)) {
            drop([name]);
            out.push([name, `${round((parseFloat(value) * height) / 100)}px`]);
          }
        }
      }
    };
    const containing = element => {
      const css = getComputedStyle(element);
      let up = element.parentElement;
      if (css.position === 'absolute') {
        while (up && !isPositioned(up)) {
          up = up.parentElement;
        }
        if (!up) {
          return [document.documentElement.clientWidth, innerHeight];
        }
        return [up.clientWidth, up.clientHeight];
      }
      while (/^(inline|contents)$/.test(getComputedStyle(up).display)) {
        up = up.parentElement;
      }
      const box = getComputedStyle(up);
      const inside = (size, a, b) =>
        size - parseFloat(box[a]) - parseFloat(box[b]);
      const rect = up.getBoundingClientRect();
      const borders = [
        parseFloat(box.borderLeftWidth) + parseFloat(box.borderRightWidth),
        parseFloat(box.borderTopWidth) + parseFloat(box.borderBottomWidth),
      ];
      return [
        inside(rect.width - borders[0], 'paddingLeft', 'paddingRight'),
        inside(rect.height - borders[1], 'paddingTop', 'paddingBottom'),
      ];
    };
    // Whether a percentage of the containing block's height resolves
    const definite = element => {
      const test = document.createElement('div');
      test.style.cssText =
        'all:initial;display:block;height:50%;width:0;' +
        (getComputedStyle(element).position === 'absolute'
          ? 'position:absolute'
          : '');
      element.parentElement.insertBefore(test, element);
      const height = test.getBoundingClientRect().height;
      test.remove();
      return height > 0;
    };

    // Text as Chrome joins it: null when a box stands in it
    const inlineText = nodes => {
      let text = '';
      for (const node of nodes) {
        if (node.nodeType === Node.TEXT_NODE) {
          text += /pre/.test(
            getComputedStyle(node.parentElement).whiteSpaceCollapse,
          )
            ? node.data
            : node.data.replace(/\s+/g, ' ');
        } else if (node.nodeType === Node.ELEMENT_NODE) {
          const css = getComputedStyle(node);
          if (css.display === 'none') {
            continue;
          }
          if (node.localName === 'br') {
            text += '\n';
            continue;
          }
          const parent = getComputedStyle(node.parentElement);
          if (
            css.display !== 'inline' ||
            css.position !== 'static' ||
            css.float !== 'none' ||
            REPLACED.test(node.localName) ||
            [
              'marginLeft',
              'marginRight',
              'paddingLeft',
              'paddingRight',
              'borderLeftWidth',
              'borderRightWidth',
            ].some(p => parseFloat(css[p])) ||
            css.verticalAlign !== 'baseline' ||
            TEXT.some(
              p => css.getPropertyValue(p) !== parent.getPropertyValue(p),
            )
          ) {
            return null;
          }
          const inside = inlineText(node.childNodes);
          if (inside === null) {
            return null;
          }
          text += inside;
        }
      }
      return text;
    };
    const isOut = node => {
      const css = getComputedStyle(node);
      return (
        css.display === 'none' ||
        css.position === 'absolute' ||
        css.float !== 'none'
      );
    };
    const isBlock = node =>
      node.nodeType === Node.ELEMENT_NODE &&
      /^(block|flow-root|list-item|flex|grid|grid-lanes|table)$/.test(
        getComputedStyle(node).display,
      );

    // A block box: a text, blocks, or nothing
    const content = (element, css, out, index) => {
      const nodes = [...element.childNodes].filter(n =>
        n.nodeType === Node.ELEMENT_NODE
          ? getComputedStyle(n).display !== 'none'
          : n.nodeType === Node.TEXT_NODE &&
            (/\S/.test(n.data) ||
              (css.whiteSpaceCollapse === 'preserve' && n.data)),
      );
      if (!nodes.length) {
        return {cls: 'n', index, css: out, children: []};
      }
      if (
        !nodes.some(
          n => isBlock(n) || (n.nodeType === Node.ELEMENT_NODE && isOut(n)),
        )
      ) {
        let text = inlineText(element.childNodes);
        if (text === null) {
          left('inline content');
        }
        // The break at the end of a block makes no line
        text = text.replace(/\n[ \t]*$/, '');
        if (css.textIndent !== '0px') {
          left('text model');
        }
        const width =
          element.clientWidth === 0
            ? 0
            : element.getBoundingClientRect().width -
              [
                'paddingLeft',
                'paddingRight',
                'borderLeftWidth',
                'borderRightWidth',
              ].reduce((sum, p) => sum + parseFloat(css[p]), 0);
        return {
          cls: 'n',
          index,
          css: out,
          children: [],
          leaf: textLeaf(element, text, Math.max(0, width)),
        };
      }
      if (
        nodes.some(
          n => !isBlock(n) && !(n.nodeType === Node.ELEMENT_NODE && isOut(n)),
        )
      ) {
        left('inline content');
      }
      blocks = true;
      return {
        cls: 'n',
        index,
        css: [['display', 'block'], ...out],
        isBlock: true,
        children: nodes.map(n => walk(n, element, true)).filter(Boolean),
      };
    };
    // The items of a container: elements and runs of text
    const childrenOf = (element, box) => {
      const children = [];
      let text = '';
      const flush = () => {
        const css = getComputedStyle(element);
        const shown =
          css.whiteSpaceCollapse === 'collapse' ? text.trim() : text;
        if (/\S/.test(shown)) {
          children.push({
            cls: '',
            css: [],
            children: [],
            leaf: textLeaf(
              element,
              shown.replace(/\s+/g, m =>
                css.whiteSpaceCollapse === 'collapse' ? ' ' : m,
              ),
              1e5,
            ),
          });
        }
        text = '';
      };
      for (const node of element.childNodes) {
        if (node.nodeType === Node.TEXT_NODE) {
          text += node.data;
        } else if (node.nodeType === Node.ELEMENT_NODE) {
          if (getComputedStyle(node).display === 'none') {
            continue;
          }
          flush();
          const child = walk(node, box, false);
          if (child) {
            children.push(child);
          }
        }
      }
      flush();
      return children;
    };

    const built = walk(root, null, false);
    const [vw] = containing(root);
    const write = (node, column) => {
      let css = column ? node.css.map(([k, v, p]) => [k, p ?? v]) : node.css;
      const tag = node.image ? 'canvas' : 'div';
      if (column && node.isBlock) {
        css = [
          ['flex-direction', 'column'],
          ...css.filter(([k]) => k !== 'display'),
        ];
      }
      if (column && node.inBlock) {
        css = [...css, ['flex-shrink', '0']];
      }
      const attributes =
        (node.cls ? ` class=${node.cls}` : '') +
        (node.index === undefined ? '' : ` data-i=${node.index}`) +
        ` style="${escape(css.map(([k, v]) => `${k}:${v}`).join(';'))}"` +
        (node.image
          ? ` width=${node.image[0]} height=${node.image[1]} data-measure="image:${node.image.join(':')}"`
          : '') +
        (node.leaf
          ? ` data-measure="${node.leaf.measure}" data-text="${escape(node.leaf.style)}"`
          : '');
      for (const child of node.children) {
        child.inBlock = node.isBlock;
      }
      return (
        `<${tag}${attributes}>${node.leaf ? escape(node.leaf.text).replace(/\n/g, '&#10;') : ''}` +
        node.children.map(c => write(c, column)).join('') +
        `</${tag}>`
      );
    };
    return {
      vw: round(vw),
      html: write(built, false),
      column: blocks || plainer ? write(built, true) : null,
      answers,
      doubt,
    };
  };

  const isRoot = element => {
    if (!CONTAINER.test(getComputedStyle(element).display)) {
      return false;
    }
    for (let up = element.parentElement; up; up = up.parentElement) {
      if (CONTAINER.test(getComputedStyle(up).display)) {
        return false;
      }
    }
    return element.getClientRects().length > 0;
  };
  for (const root of [...document.querySelectorAll('body, body *')].filter(
    isRoot,
  )) {
    const before = expected.length;
    try {
      trees.push(tree(root));
    } catch (error) {
      expected.length = before;
      trees.push({
        left: error instanceof Left ? error.message : `error: ${error.stack}`,
      });
    }
  }
  const all = [...wanted.values()]
    .flat()
    .filter(([, number]) => !isNaN(number));
  return {
    trees,
    expected,
    scripted: !!document.querySelector('script:not([src])'),
    numbers: all.length,
    chromeFails: all.filter(([, n, c]) => Math.abs(n - c) >= 1).length,
    outside: [...wanted.keys()].filter(e => !seen.has(e)).length,
  };
}

// Runs in the page of a tree alone
function boxes() {
  for (const leaf of document.querySelectorAll('[data-text]')) {
    leaf.style.cssText += `;${leaf.dataset.text}`;
    // A container with a text would hold it in a box of its own
    if (leaf.className === 'n') {
      leaf.style.display = 'block';
    }
  }
  return [...document.querySelectorAll('.t')].map(t =>
    [...t.querySelectorAll('.n')]
      .sort((a, b) => a.dataset.i - b.dataset.i)
      .flatMap((e, i) => {
        const box = e.getBoundingClientRect();
        const from = e.parentElement.closest('.n,.t').getBoundingClientRect();
        return [
          ...(i === 0
            ? ['_', '_']
            : [box.left - from.left, box.top - from.top]),
          box.width,
          box.height,
        ];
      }),
  );
}

async function main() {
  const [checkout, out, ...folders] = process.argv.slice(2);
  if (!folders.length || !process.env.CHROME) {
    console.error(
      'usage: CHROME=<chrome> node wpt_trees.js <wpt> <out dir> <folder>...',
    );
    process.exit(2);
  }
  const pages = [];
  for (const folder of folders) {
    for (const name of fs
      .readdirSync(path.join(checkout, folder), {recursive: true})
      .sort()) {
      const file = path.join(folder, name);
      if (
        !/\.(html|htm|xht)$/.test(name) ||
        /(^|\/)(support|reference|references|resources|tools|crashtests|parsing|animation)\//.test(
          name,
        ) ||
        /-ref\.\w+$|(^|\/)ref|-crash\.\w+$/.test(name)
      ) {
        continue;
      }
      const source = fs.readFileSync(path.join(checkout, file), 'utf8');
      const kind = /check-layout-th/.test(source)
        ? 'numbers'
        : /rel=["']?(mis)?match/.test(source)
          ? 'reference'
          : null;
      if (kind) {
        pages.push([file, kind]);
      }
    }
  }
  if (process.env.PAGES) {
    const only = new Set(
      fs.readFileSync(process.env.PAGES, 'utf8').split('\n'),
    );
    pages.splice(0, pages.length, ...pages.filter(([file]) => only.has(file)));
  }
  fs.mkdirSync(out, {recursive: true});
  const files = {};
  for (const name of [
    'raw.tsv',
    'plain.tsv',
    'chrome.txt',
    'expected.tsv',
    'left.tsv',
    'pages.tsv',
  ]) {
    files[name] = fs.createWriteStream(path.join(out, name));
  }
  const browser = await chromium.launch({
    headless: true,
    executablePath: process.env.CHROME,
  });
  const context = await browser.newContext({
    viewport: {width: 800, height: 600},
  });
  await context.route('**/*', route => {
    const url = new URL(route.request().url());
    const file = path.join(checkout, decodeURIComponent(url.pathname));
    if (
      url.origin + '/' !== HOST ||
      !file.startsWith(path.resolve(checkout)) ||
      !fs.existsSync(file) ||
      !fs.statSync(file).isFile()
    ) {
      return route.fulfill({status: 404, body: ''});
    }
    return route.fulfill({
      body: fs.readFileSync(file),
      contentType: TYPES[path.extname(file)] || 'application/octet-stream',
    });
  });
  const fonts = '<link rel=stylesheet href=/fonts/ahem.css>';
  const askAlone = async (alone, trees) => {
    await alone.setContent(
      `<!doctype html><base href="${HOST}">${fonts}<style>body{margin:0}` +
        '.t{position:absolute;left:0;top:0}.n{display:flex;box-sizing:border-box;position:relative}</style>' +
        trees
          .map(
            ([vw, html]) => `<div class=t style="width:${vw}px">${html}</div>`,
          )
          .join('') +
        '<span style="font:10px Ahem">X</span>',
      {waitUntil: 'load'},
    );
    await alone.evaluate(() => document.fonts.ready.then(() => {}));
    return alone.evaluate(boxes);
  };
  const same = (a, b) =>
    a.length === b.length &&
    a.every((v, i) => v === '_' || Math.abs(v - b[i]) <= TOLERANCE);

  const workers = +process.env.WORKERS || 4;
  let next = 0;
  let done = 0;
  const results = new Map();
  const work = async () => {
    let page;
    let alone;
    const open = async () => {
      await Promise.all([page, alone].map(p => p && p.close().catch(() => {})));
      page = await context.newPage();
      // Of the host, so that it may load the host's fonts
      alone = await context.newPage();
      await alone.goto(`${HOST}css/support/grid.css`);
    };
    await open();
    let again = null;
    while (again || next < pages.length) {
      const second = again;
      const [file, kind] = again || pages[next++];
      again = null;
      const lines = {};
      const line = (name, ...fields) =>
        (lines[name] ||= []).push(fields.join('\t'));
      try {
        await page.goto(HOST + file, {waitUntil: 'load', timeout: 20000});
        await page.evaluate(() =>
          Promise.race([
            document.fonts.ready.then(
              () =>
                new Promise(r =>
                  requestAnimationFrame(() => requestAnimationFrame(r)),
                ),
            ),
            new Promise(r => setTimeout(r, 2000)),
          ]),
        );
        const found = await page.evaluate(extract);
        const id = i => `${file}#${i}`;
        const kept = found.trees.map((t, i) => [t, i]).filter(([t]) => !t.left);
        const asked = kept.flatMap(([t]) =>
          t.column
            ? [
                [t.vw, t.html],
                [t.vw, t.column],
              ]
            : [[t.vw, t.html]],
        );
        const answers = asked.length ? await askAlone(alone, asked) : [];
        for (const [i, t] of found.trees.entries()) {
          if (t.left) {
            line('left.tsv', id(i), t.left.replace(/\s+/g, ' ').slice(0, 300));
          }
        }
        let at = 0;
        const good = new Set();
        for (const [t, i] of kept) {
          const raw = same(t.answers, answers[at++]);
          const column = t.column !== null && same(t.answers, answers[at++]);
          if (raw) {
            good.add(i);
            line('raw.tsv', id(i), t.vw, 'max', t.html);
            line('chrome.txt', [id(i), ...t.answers].join(' '));
            if (column) {
              line('plain.tsv', id(i), t.vw, 'max', t.column);
            }
          } else {
            line(
              'left.tsv',
              id(i),
              t.doubt || 'other boxes alone',
              t.vw,
              t.html,
              t.answers.join(' '),
              answers[at - (t.column !== null ? 2 : 1)]
                .map(v => (v === '_' ? v : +v.toFixed(3)))
                .join(' '),
            );
          }
        }
        for (const [i, ...rest] of found.expected) {
          if (good.has(i)) {
            line('expected.tsv', id(i), ...rest);
          }
        }
        line(
          'pages.tsv',
          file,
          kind,
          found.trees.length,
          good.size,
          found.numbers,
          found.chromeFails,
          found.outside,
          found.scripted ? 'script' : '-',
        );
      } catch (error) {
        // A test may take its tab down, and the next one needs a new tab
        await open();
        if (!second) {
          again = [file, kind];
          continue;
        }
        line(
          'left.tsv',
          file,
          `page: ${String(error.message).split('\n')[0].slice(0, 200)}`,
        );
        line('pages.tsv', file, kind, 'failed', 0, 0, 0, 0, '-');
      }
      results.set(file, lines);
      if (++done % 250 === 0) {
        console.error(`${done} of ${pages.length}`);
      }
    }
  };
  await Promise.all(Array.from({length: workers}, work));
  for (const [file] of pages) {
    for (const [name, lines] of Object.entries(results.get(file))) {
      files[name].write(lines.join('\n') + '\n');
    }
  }
  await Promise.all(Object.values(files).map(f => new Promise(r => f.end(r))));
  await browser.close();
  console.error(`${pages.length} pages`);
}

main();
