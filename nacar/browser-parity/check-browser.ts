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
import {dirname, join, resolve} from 'node:path';
import {fileURLToPath, pathToFileURL} from 'node:url';
import {randomUUID} from 'node:crypto';
import {createChromePool} from '../../gentest/src/ChromePool.ts';

const repoDir = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const gentestDir = join(repoDir, 'gentest');
const fontUrl = pathToFileURL(join(gentestDir, 'fonts/Ahem.ttf')).toString();
const template = await fs.readFile(
  join(gentestDir, 'test-template.html'),
  'utf8',
);

const probe =
  '<div id="ahem" style="width:200px"><span style="font: 10px Ahem">XXXXXXXXXX</span></div>' +
  '<div id="fallback" style="width:200px"><span style="font: 10px NoSuchFontNacar">XXXXXXXXXX</span></div>';
const html = template
  .replace('%FONT_PATH%', fontUrl)
  .replace('%FIXTURE%', probe);
const page = join(tmpdir(), `nacar-font-probe-${randomUUID()}.html`);
await fs.writeFile(page, html);

const pool = createChromePool(1);
const driver = await pool.acquire();
try {
  await driver.get('file://' + page);
  await driver.executeAsyncScript(`
    var callback = arguments[arguments.length - 1];
    document.fonts.ready.then(callback);
  `);
  const result = await driver.executeScript<unknown>(`
    var faces = [];
    document.fonts.forEach(function (f) { faces.push({family: f.family, status: f.status}); });
    return {
      faces: faces,
      ahemCheck: document.fonts.check('10px Ahem'),
      ahemWidth: textWidth('ahem'),
      fallbackWidth: textWidth('fallback')
    };
    function textWidth(id) {
      var range = document.createRange();
      range.selectNodeContents(document.getElementById(id).firstChild.firstChild);
      return range.getBoundingClientRect().width;
    }
  `);
  const caps = await driver.getCapabilities();
  const report = {
    browserName: caps.getBrowserName(),
    browserVersion: caps.get('browserVersion'),
    chromedriverVersion: (caps.get('chrome') as {chromedriverVersion?: string})
      .chromedriverVersion,
    fontUrl,
    probe: result,
  };
  console.log(JSON.stringify(report, null, 2));
  const data = result as {
    ahemWidth: number;
    fallbackWidth: number;
    faces: Array<{status: string}>;
  };
  if (data.ahemWidth !== 100 || data.faces.some(f => f.status !== 'loaded')) {
    throw new Error('Ahem did not load: ahemWidth=' + data.ahemWidth);
  }
  if (data.fallbackWidth === data.ahemWidth) {
    throw new Error('control font measures like Ahem; probe is not sensitive');
  }
} finally {
  pool.release(driver);
  await pool.shutdown();
  await fs.unlink(page).catch(() => undefined);
}
