import assert from 'node:assert/strict';
import { test } from 'node:test';
import { JSDOM } from 'jsdom';
import { Editor } from '../src/editor.js';
import { PreviewFixture } from '../src/fixture.js';
import { profileOf } from '../src/model.js';

const dom = new JSDOM('<!doctype html><div id="root"></div>', {
  url: 'file:///fixture/index.html',
  pretendToBeVisual: true,
});
const { window } = dom;
for (const [key, value] of Object.entries({
  window,
  document: window.document,
  navigator: window.navigator,
  HTMLElement: window.HTMLElement,
  HTMLInputElement: window.HTMLInputElement,
  HTMLFormElement: window.HTMLFormElement,
  Element: window.Element,
  Node: window.Node,
  Event: window.Event,
  CustomEvent: window.CustomEvent,
  getComputedStyle: window.getComputedStyle.bind(window),
  requestAnimationFrame: window.requestAnimationFrame.bind(window),
  cancelAnimationFrame: window.cancelAnimationFrame.bind(window),
  IS_REACT_ACT_ENVIRONMENT: true,
}))
  Object.defineProperty(globalThis, key, { value, configurable: true, writable: true });
// jsdom has no layout engine; this only permits Radix's size subscription to mount.
globalThis.ResizeObserver = class {
  observe() {}
  unobserve() {}
  disconnect() {}
};
Object.defineProperty(window, 'webkit', {
  get() {
    throw new Error('Forbidden native bridge access');
  },
});
Object.defineProperty(window, 'localStorage', {
  get() {
    throw new Error('Forbidden local persistence');
  },
});
const { createElement, StrictMode, act } = await import('react');
const { createRoot } = await import('react-dom/client');
const { App } = await import('../src/App.js');
const document = window.document;
function element<T extends Element>(selector: string): T {
  const found = document.querySelector<T>(selector);
  assert.ok(found, selector);
  return found;
}
async function click(selector: string) {
  await act(async () => {
    element<HTMLButtonElement>(selector).click();
  });
}
async function select(selector: string, value: string) {
  await act(async () => {
    const el = element<HTMLSelectElement>(selector);
    el.value = value;
    el.dispatchEvent(new window.Event('change', { bubbles: true }));
  });
}
async function input(selector: string, value: string) {
  await act(async () => {
    const el = element<HTMLInputElement>(selector);
    Object.getOwnPropertyDescriptor(window.HTMLInputElement.prototype, 'value')!.set!.call(
      el,
      value,
    );
    el.dispatchEvent(new window.Event('input', { bubbles: true }));
  });
}
async function mount(t: { after: (fn: () => void | Promise<void>) => void }) {
  const fixture = new PreviewFixture(1);
  const editor = new Editor(fixture, 15);
  const root = createRoot(element('#root'));
  t.after(async () => {
    await act(async () => root.unmount());
    editor.dispose();
    fixture.dispose();
  });
  await act(async () => {
    root.render(createElement(StrictMode, null, createElement(App, { editor, fixture })));
  });
  return { fixture, editor };
}

test('StrictMode mounting, disclosure, Fn toggling and view selection issue zero writes', async (t) => {
  const { fixture } = await mount(t);
  assert.match(document.body.textContent!, /Preview · no device access/);
  assert.equal(element<HTMLButtonElement>('.primary').disabled, true);
  await click('#fn-layer');
  assert.equal(element('#fn-layer').getAttribute('aria-checked'), 'true');
  assert.equal(element<HTMLSelectElement>('#action-0').value, '9');
  await click('.disclosure');
  assert.equal(element('.disclosure').getAttribute('aria-expanded'), 'true');
  assert.match(
    document.body.textContent!,
    /Onboard storage and negotiated runtime support are unproven/,
  );
  await select('#device', 'fixture-other');
  await click('.zone-strip button');
  assert.equal(fixture.requests.length, 0);
  assert.equal(element('main').id, 'gesture-editor');
});
test('real selectors and presets update only the selected bank and zone until explicit Save', async (t) => {
  const { editor, fixture } = await mount(t);
  // Radio inputs intentionally have no wire-value dependency; select by their label.
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[2].click();
  });
  await click('.zone-strip button:nth-of-type(2)');
  await click('#fn-layer');
  await select('#preset', 'playback');
  assert.deepEqual(profileOf(editor.getSnapshot().draft).actions[1].slice(6, 9), [0, 4, 0]);
  assert.deepEqual(profileOf(editor.getSnapshot().draft).actions[0].slice(6, 9), [1, 0, 2]);
  await select('#action-0', '3');
  assert.equal(profileOf(editor.getSnapshot().draft).actions[1][6], 3);
  assert.equal(fixture.requests.length, 0);
  assert.equal(
    [...element<HTMLSelectElement>('#action-1').options].some((o) => o.value === '7'),
    false,
  );
  await act(async () => {
    element<HTMLFormElement>('form').dispatchEvent(
      new window.Event('submit', { bubbles: true, cancelable: true }),
    );
    await new Promise((resolve) => setTimeout(resolve, 5));
  });
  assert.equal(fixture.requests.length, 1);
  assert.equal(editor.getSnapshot().phase, 'confirmed');
});
test('three-zone boundaries expose labels, units, numeric alternative and bounds', async (t) => {
  const { editor, fixture } = await mount(t);
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[2].click();
  });
  await click('.disclosure');
  const ranges = [...document.querySelectorAll<HTMLInputElement>('input[type="range"]')];
  const numbers = [...document.querySelectorAll<HTMLInputElement>('input[type="number"]')];
  assert.equal(ranges.length, 2);
  assert.equal(numbers.length, 2);
  assert.equal(ranges[0].min, '15');
  assert.equal(ranges[0].max, '51');
  assert.equal(numbers[1].min, '48');
  assert.equal(numbers[1].max, '85');
  for (const el of [...ranges, ...numbers]) {
    assert.ok(document.querySelector(`label[for="${el.id}"]`));
    assert.ok(el.getAttribute('aria-describedby'));
  }
  assert.equal(ranges[0].getAttribute('aria-valuetext'), '33 percent');
  assert.match(element('.independent-gestures').textContent!, /Each assignment is independent/);
  assert.equal(document.querySelectorAll('.independent-gestures select').length, 3);
  assert.equal(profileOf(editor.getSnapshot().draft).actions[0].length, 18);
  assert.equal(fixture.requests.length, 0);
});
test('keys, macros and profile actions remain independent through navigation', async (t) => {
  const { editor, fixture } = await mount(t);
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[2].click();
  });
  await click('.zone-strip button:nth-of-type(3)');
  await click('#fn-layer');
  await click('.disclosure');
  await select('#action-3', '68');
  await select('#action-4', '335');
  await select('#action-5', '339');
  assert.deepEqual(profileOf(editor.getSnapshot().draft).actions[1].slice(15, 18), [68, 335, 339]);
  await click('#fn-layer');
  assert.deepEqual(profileOf(editor.getSnapshot().draft).actions[0].slice(15, 18), [0, 0, 0]);
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[0].click();
  });
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[2].click();
  });
  await click('#fn-layer');
  assert.equal(element<HTMLSelectElement>('#action-3').value, '68');
  assert.equal(element<HTMLSelectElement>('#action-4').value, '335');
  assert.equal(element<HTMLSelectElement>('#action-5').value, '339');
  assert.equal(fixture.requests.length, 0);
});
test('error recovery stays visible when Advanced is collapsed and drafts survive selection', async (t) => {
  const { fixture, editor } = await mount(t);
  fixture.scenario = 'error';
  await select('#action-0', '3');
  await act(async () => {
    await editor.save();
  });
  assert.equal(element<HTMLButtonElement>('.primary').textContent, 'Retry Preview save');
  assert.match(element('[role="status"]').textContent!, /Fixture rejected/);
  await click('.disclosure');
  await click('.disclosure');
  assert.match(element('[role="status"]').textContent!, /Draft retained/);
  await select('#device', 'fixture-other');
  await select('#device', 'fixture-84');
  assert.equal(element<HTMLSelectElement>('#action-0').value, '3');
});
test('empty, cached and unsupported fixtures expose reasons and disable Save', async (t) => {
  const { fixture } = await mount(t);
  for (const id of ['', 'fixture-cached', 'fixture-unsupported']) {
    await select('#device', id);
    assert.equal(element<HTMLButtonElement>('.primary').disabled, true);
    assert.equal(element<HTMLSelectElement>('#action-0').disabled, true);
    assert.ok(document.querySelector('.availability'));
  }
  assert.equal(fixture.requests.length, 0);
});
test('numeric alternatives update boundaries and invalid input blocks explicit Save', async (t) => {
  const { editor, fixture } = await mount(t);
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[2].click();
  });
  await click('.disclosure');
  await input('input[type="number"]', '40');
  assert.equal(profileOf(editor.getSnapshot().draft).b1, 40);
  await input('input[type="number"]', '');
  assert.equal(element<HTMLButtonElement>('.primary').disabled, true);
  assert.equal(profileOf(editor.getSnapshot().draft).b1, 40);
  assert.equal(element('input[type="number"]').getAttribute('aria-invalid'), 'true');
  await input('input[type="number"]', '41');
  assert.equal(profileOf(editor.getSnapshot().draft).b1, 41);
  assert.equal(element<HTMLButtonElement>('.primary').disabled, false);
  assert.equal(fixture.requests.length, 0);
});
test('advanced selectors retain six independent mappings while switching Fn and profiles', async (t) => {
  const { editor, fixture } = await mount(t);
  await click('.disclosure');
  await select('#action-3', '5');
  await select('#action-4', '9');
  await select('#action-5', '10');
  await click('#fn-layer');
  assert.equal(element<HTMLSelectElement>('#action-3').value, '0');
  await select('#action-3', '6');
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[1].click();
  });
  assert.equal(element<HTMLSelectElement>('#action-3').value, '0');
  await select('#action-3', '4');
  await act(async () => {
    document.querySelectorAll<HTMLInputElement>('input[name="zone-count"]')[0].click();
  });
  assert.equal(element<HTMLSelectElement>('#action-3').value, '6');
  await click('#fn-layer');
  assert.equal(element<HTMLSelectElement>('#action-3').value, '5');
  assert.deepEqual(editor.getSnapshot().draft.profiles[1].actions[0], [1, 0, 2, 5, 9, 10]);
  assert.equal(fixture.requests.length, 0);
});
