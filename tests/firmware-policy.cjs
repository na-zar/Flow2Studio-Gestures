'use strict';
// Exercise the actual renderer through startup, stale replies and reconnects.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync(require('node:path').join(__dirname, '../resources/app.js'), 'utf8');
const start = source.indexOf('function renderPreparation(){');
const end = source.indexOf('async function loadPreparation()', start);
assert(start >= 0 && end > start);
const elements = new Map();
const $ = id => {
  if (!elements.has(id)) elements.set(id, {hidden: false, disabled: false, textContent: '',
    attributes: {}, classList: {toggle() {}}, setAttribute(k, v) {this.attributes[k] = v;}});
  return elements.get(id);
};
const state = {selected: null, setup: {}, caps: null, busy: false};
const context = vm.createContext({state, $, setDisclosure: (element, expanded) => {element.hidden = !expanded;}});
vm.runInContext(source.slice(start, end), context);
context.renderPreparation();
assert($('preparationCard').hidden);
let cases = 0;
for (const version of ['0.10', '0.9', '3.9', '3.10', 'future']) {
  for (const profileSupported of [false, true]) {
    for (const cachedCapabilities of [false, true]) {
      for (const info of [undefined, {available: true, canPrepare: true, canRestore: true, canInstallOEM14: true},
        {sourceOnly: true, firmwareActionsAvailable: false, backupExists: true}]) {
        state.selected = {model: '84', connection: 'USB'};
        state.setup = {info, phase: 'ready'};
        state.caps = {profileSupported, profile: {firmwareVersion: version}};
        state.cachedCapabilities = cachedCapabilities;
        context.renderPreparation();
        for (const id of ['prepareKeyboard', 'restoreFirmware', 'restoreBackup', 'installOEM14']) {
          assert($(id).hidden && $(id).disabled, id);
        }
        assert.match($('preparationDescription').textContent, /installation and restore are disabled/);
        assert.equal($('preparationTitle').textContent === 'Keyboard configuration available', profileSupported && !cachedCapabilities);
        assert($('preparationSteps').hidden && $('preparationProgress').hidden);
        assert.equal($('firmwareBackups').hidden, !info?.backupExists);
        cases++;
      }
    }
  }
}
console.log(`Passed: ${cases} source-only firmware UI cases; no hardware access.`);
