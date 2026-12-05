import assert from 'node:assert/strict';
import { readdir, readFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { Script } from 'node:vm';

const output = new URL('../../dist/frontend/', import.meta.url);
const files = (await readdir(output)).sort();
assert.deepEqual(files, ['THIRD-PARTY-NOTICES.txt', 'index.html', 'preview.css', 'preview.js']);
const [js, css, html] = await Promise.all(
  ['preview.js', 'preview.css', 'index.html'].map((name) =>
    readFile(new URL(name, output), 'utf8'),
  ),
);
new Script(js, { filename: 'preview.js' }); // Parse as a classic script, never ESM.
assert.match(js, /\(function\(|\(function \(|\(\(\)=>|\(\(\) =>/);
for (const pattern of [
  /\bimport\s*\(/,
  /\bimport\s*[{*]/,
  /\bexport\s+(?:default|const|function)/,
  /\bfetch\s*\(/,
  /\bXMLHttpRequest\b/,
  /\bWebSocket\b/,
  /\bEventSource\b/,
  /navigator\.sendBeacon/,
  /serviceWorker/,
  /\.webkit\b|\[['"`]webkit['"`]\]|messageHandlers/,
  /\blocalStorage\b/,
  /\bsessionStorage\b/,
  /\bindexedDB\b/,
  /\beval\s*\(/,
  /new Function\s*\(/,
]) {
  assert.equal(pattern.test(js), false, `Forbidden runtime capability: ${pattern}`);
}
for (const pattern of [
  /@import/i,
  /url\(\s*['"]?(?:https?:|\/\/)/i,
  /@font-face/i,
  /color-mix\(/i,
  /@property\b/i,
  /:has\(/i,
  /@container\b/i,
])
  assert.doesNotMatch(css, pattern);
assert.match(html, /connect-src 'none'/);
assert.match(html, /worker-src 'none'/);
assert.doesNotMatch(html, /type=["']module|https?:\/\//i);
assert.deepEqual([...html.matchAll(/(?:src|href)="([^"]+)"/g)].map((m) => m[1]).sort(), [
  './preview.css',
  './preview.js',
]);
assert.doesNotMatch(html, /<script(?![^>]*\bsrc=)[^>]*>/i);
console.log(
  `Offline static invariants passed: ${fileURLToPath(output)} (one classic IIFE, local CSS, HTML, notices; no native/network/storage entry points).`,
);
