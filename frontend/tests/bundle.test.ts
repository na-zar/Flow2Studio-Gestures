import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { test } from 'node:test';
import { JSDOM, requestInterceptor, VirtualConsole } from 'jsdom';

test('production file:// HTML loads only emitted local assets with network/native/storage denied', async () => {
  // Test output sits at frontend/.test-output/tests; use cwd so source/emitted paths agree.
  const html = new URL('../dist/frontend/index.html', `file://${process.cwd()}/`);
  const requested: string[] = [];
  const errors: unknown[] = [];
  const console = new VirtualConsole();
  console.on('jsdomError', (error) => errors.push(error));
  let bridgeReads = 0;
  let storageReads = 0;
  let networkCalls = 0;
  const dom = new JSDOM(await readFile(html, 'utf8'), {
    url: html.href,
    runScripts: 'dangerously',
    resources: {
      interceptors: [
        requestInterceptor((request) => {
          requested.push(request.url);
          if (!request.url.startsWith(new URL('./', html).href))
            throw new Error(`Forbidden network request: ${request.url}`);
        }),
      ],
    },
    pretendToBeVisual: true,
    virtualConsole: console,
    beforeParse(window) {
      window.ResizeObserver = class {
        observe() {}
        unobserve() {}
        disconnect() {}
      };
      Object.defineProperty(window, 'webkit', {
        get() {
          bridgeReads++;
          throw new Error('Native denied');
        },
      });
      for (const key of ['localStorage', 'sessionStorage', 'indexedDB'])
        Object.defineProperty(window, key, {
          get() {
            storageReads++;
            throw new Error('Storage denied');
          },
        });
      window.fetch = () => {
        networkCalls++;
        throw new Error('Network denied');
      };
      window.XMLHttpRequest = class {
        constructor() {
          networkCalls++;
          throw new Error('Network denied');
        }
      } as unknown as typeof window.XMLHttpRequest;
      window.WebSocket = class {
        constructor() {
          networkCalls++;
          throw new Error('Network denied');
        }
      } as unknown as typeof window.WebSocket;
    },
  });
  try {
    await new Promise<void>((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error('Local Preview load timed out')), 3000);
      dom.window.addEventListener(
        'load',
        () => {
          clearTimeout(timer);
          resolve();
        },
        { once: true },
      );
    });
    // React schedules the initial commit after the script's load.
    await new Promise((resolve) => setTimeout(resolve, 40));
    assert.deepEqual(
      errors.map(
        (error) => `${String(error)} ${String((error as { cause?: unknown }).cause ?? '')}`,
      ),
      [],
    );
    assert.match(dom.window.document.body.textContent!, /Preview · no device access/);
    assert.equal(dom.window.document.querySelectorAll('.assignment-row').length, 3);
    // jsdom's file loader bypasses HTTP interceptors. Assert both local assets
    // actually loaded: React rendered above, and the stylesheet parsed below.
    assert.equal(dom.window.document.styleSheets.length, 1);
    assert.ok(dom.window.document.styleSheets[0].cssRules.length > 20);
    assert.deepEqual(
      [...dom.window.document.querySelectorAll('script[src], link[rel="stylesheet"]')]
        .map((el) =>
          new URL(el.getAttribute('src') ?? el.getAttribute('href')!, html).pathname
            .split('/')
            .pop(),
        )
        .sort(),
      ['preview.css', 'preview.js'],
    );
    assert.deepEqual(requested, []); // Any HTTP request is intercepted and rejected.
    assert.equal(bridgeReads, 0);
    assert.equal(storageReads, 0);
    assert.equal(networkCalls, 0);
    assert.deepEqual(errors, []);
    dom.window.dispatchEvent(new dom.window.PageTransitionEvent('pagehide', { persisted: false }));
  } finally {
    dom.window.close();
  }
});
