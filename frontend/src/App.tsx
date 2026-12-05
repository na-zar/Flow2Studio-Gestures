import { useEffect, useId, useState, useSyncExternalStore } from 'react';
import * as Collapsible from '@radix-ui/react-collapsible';
import { Switch } from './components/switch.js';
import type { Editor } from './editor.js';
import { PreviewFixture, SCENARIOS, type Scenario } from './fixture.js';
import { ACTION_GROUPS, canSave, DEVICES, dirty, editable, phaseText, profileOf, GESTURES, PRESETS, type Preset, type ZoneCount } from './model.js';

function ActionOptions({ stationary }: { stationary: boolean }) {
  return ACTION_GROUPS.map(([group, actions]) => <optgroup label={group} key={group}>
    {actions.filter(([id]) => !stationary || id !== 7).map(([id, label]) => <option key={id} value={id}>{label}</option>)}
  </optgroup>);
}

function Boundary({ name, value, min, max, disabled, onChange, onValidity }: {
  name: string; value: number; min: number; max: number; disabled: boolean;
  onChange: (value: number) => void; onValidity: (valid: boolean) => void;
}) {
  const id = useId();
  const [text, setText] = useState(String(value));
  useEffect(() => { setText(String(value)); onValidity(true); }, [value, min, max]); // Bounds change with the other boundary.
  const valid = text !== '' && Number.isInteger(Number(text)) && Number(text) >= min && Number(text) <= max;
  return <div className="boundary">
    <label htmlFor={`${id}-range`}>{name}</label>
    <div className="boundary-inputs">
      <input id={`${id}-range`} type="range" min={min} max={max} step="1" value={value} disabled={disabled}
        aria-describedby={`${id}-hint`} aria-valuetext={`${value} percent`} onChange={e => onChange(Number(e.target.value))} />
      <label className="sr-only" htmlFor={`${id}-number`}>{name} in percent</label>
      <input id={`${id}-number`} type="number" required min={min} max={max} step="1" value={text} disabled={disabled}
        aria-invalid={!valid} aria-describedby={`${id}-hint`} onChange={e => {
          const next = e.target.value;
          const number = Number(next);
          const ok = next !== '' && Number.isInteger(number) && number >= min && number <= max;
          setText(next); onValidity(ok);
          if (ok) onChange(number);
        }} /><span aria-hidden="true">%</span>
    </div>
    <p id={`${id}-hint`} className={valid ? 'hint' : 'field-error'}>{valid ? `${min}–${max}%. Measured from the bottom of the touch strip.` : `Enter a whole number from ${min} to ${max}%.`}</p>
  </div>;
}

export function App({ editor, fixture }: { editor: Editor; fixture: PreviewFixture }) {
  const state = useSyncExternalStore(editor.subscribe, editor.getSnapshot);
  const [fn, setFn] = useState(false);
  const [zone, setZone] = useState(0);
  const [advanced, setAdvanced] = useState(false);
  const [scenario, setScenario] = useState<Scenario>('confirmed');
  const [boundaryValid, setBoundaryValid] = useState<[boolean, boolean]>([true, true]);
  const mode = fn ? 1 : 0;
  const draft = profileOf(state.draft);
  const selectedZone = Math.min(zone, draft.count - 1);
  const enabled = editable(state) && state.phase !== 'applying';
  const boundaries = draft.count === 1 ? [0, 100] : draft.count === 2 ? [0, draft.b1, 100] : [0, draft.b1, draft.b2, 100];
  const validBoundaries = !advanced || draft.count === 1 || (boundaryValid[0] && (draft.count !== 3 || boundaryValid[1]));
  useEffect(() => { setBoundaryValid([true, true]); }, [state.device?.id, draft.count, advanced]);
  const markValidity = (index: 0 | 1, valid: boolean) => setBoundaryValid(previous => previous[index] === valid ? previous : index === 0 ? [valid, previous[1]] : [previous[0], valid]);
  function setCount(count: ZoneCount) {
    editor.edit(c => { c.activeProfile = count; });
  }
  return <div className="flow-preview">
    <a className="skip-link" href="#gesture-editor">Skip to gesture editor</a>
    <aside className="sidebar" aria-label="Studio">
      <div className="brand">Flow2Studio <span className="badge">Preview</span></div>
      <nav aria-label="Settings views"><a href="#gesture-editor" aria-current="page">Touch gestures</a></nav>
      <p className="sidebar-note">Keyboard, Keys, Macros and Settings remain in the existing app.</p>
      <div className="sidebar-foot">Independent configurator<br />Source-only development slice</div>
    </aside>
    <div className="workspace">
      <header className="device-header">
        <div><label htmlFor="device">Preview keyboard</label>
          <select id="device" value={state.device?.id ?? ''} onChange={e => { editor.select(DEVICES.find(d => d.id === e.target.value) ?? null); setZone(0); }}>
            <option value="">No keyboard selected</option>
            {DEVICES.map(d => <option key={d.id} value={d.id}>{d.label}</option>)}
          </select>
        </div>
        <div className="device-facts"><strong>{state.device ? state.connected ? 'Fixture selected' : 'Fixture disconnected' : 'No selection'}</strong>
          <span>{state.device ? `${state.device.model} · ${state.device.capability.freshness === 'fresh' ? state.device.capability.touch ? 'Common gestures available' : 'Gestures unsupported' : 'Cached capabilities'}` : 'Choose an example above'}</span>
        </div>
      </header>
      <main id="gesture-editor" tabIndex={-1}>
        <div className="page-heading"><h1>Touch gestures</h1><p>Assign a useful action to each part of your touch strip.</p></div>
        <div className="preview-notice"><strong>Preview · no device access</strong><p>Independent mappings in all three profiles. Example values and simulated saves only. Changes stay in memory and are lost when this window reloads. Nothing is installed or written to a keyboard.</p></div>
        {!state.device && <p className="availability">Choose a fixture keyboard above to explore assignments and save states.</p>}
        {state.device && !editable(state) && <p className="availability">{phaseText(state)} {state.device.capability.freshness === 'cached' ? 'Choose a fresh fixture above; reconnect does not refresh native capabilities.' : 'Choose a supported fixture to edit gestures.'}</p>}
        <form onSubmit={e => { e.preventDefault(); if (validBoundaries) void editor.save(); }}>
          <section aria-labelledby="layout-title" className="settings-section">
            <div className="section-heading"><div><h2 id="layout-title">Touch strip</h2><p>All three profiles keep independent normal and Fn assignments.</p></div>
              <fieldset className="zone-count" disabled={!enabled}><legend className="sr-only">Touch profile</legend>
                {([1, 2, 3] as const).map(count => <label key={count}><input type="radio" name="zone-count" checked={draft.count === count} onChange={() => setCount(count)} /><span>{count}-zone profile</span></label>)}
              </fieldset>
            </div>
            <div className="zone-strip" aria-label="Choose a zone to edit">
              {Array.from({ length: draft.count }, (_, i) => <button key={i} type="button" disabled={!state.device}
                aria-pressed={selectedZone === i} onClick={() => setZone(i)} style={{ flexGrow: boundaries[i + 1] - boundaries[i] }}>
                <strong>Zone {i + 1}</strong><span>{boundaries[i]}–{boundaries[i + 1]}%</span>
              </button>)}
            </div>
            <p className="hint strip-hint">Bottom of strip <span>Top of strip</span></p>
          </section>
          <section className="settings-section" aria-labelledby="assignments-title">
            <div className="section-heading"><div><h2 id="assignments-title">Zone {selectedZone + 1} assignments</h2><p>{fn ? 'While holding Fn' : 'Without Fn'} · each change is a local draft.</p></div>
              <div className="fn-control"><label htmlFor="fn-layer">Fn layer</label><Switch id="fn-layer" checked={fn} onCheckedChange={setFn} /></div>
            </div>
            <div className="preset-row"><label htmlFor="preset">Quick assignment</label><select id="preset" value="" disabled={!enabled}
              onChange={e => { const preset = PRESETS[e.target.value as Preset]; if (preset) editor.edit(c => { profileOf(c).actions[mode].splice(selectedZone * 6, 3, ...preset.actions); }); }}>
              <option value="" disabled>Choose a preset…</option>
              {Object.entries(PRESETS).map(([key, preset]) => <option value={key} key={key}>{preset.label}</option>)}
            </select></div>
            {GESTURES.slice(0, 3).map((name, index) => <div className="assignment-row" key={name}>
              <div><label htmlFor={`action-${index}`}>{name}</label><p>{index === 1 ? 'One touch on this zone' : index === 0 ? 'Toward the top of the strip' : 'Toward the bottom of the strip'}</p></div>
              <select id={`action-${index}`} aria-label={`${fn ? 'Fn' : 'Normal'} zone ${selectedZone + 1} ${name}`} disabled={!enabled}
                value={draft.actions[mode][selectedZone * 6 + index]} onChange={e => editor.edit(c => { profileOf(c).actions[mode][selectedZone * 6 + index] = Number(e.target.value); })}>
                <ActionOptions stationary={index === 1} />
              </select>
            </div>)}
            <p className="hint">Existing media, key, macro and profile assignments. Preview saves never execute an action.</p>
          </section>
          <Collapsible.Root open={advanced} onOpenChange={setAdvanced} className="advanced settings-section">
            <Collapsible.Trigger className="disclosure" type="button"><span>Advanced settings</span><span aria-hidden="true">{advanced ? '−' : '+'}</span></Collapsible.Trigger>
            <Collapsible.Content>
              <div className="advanced-body"><h3>Zone boundaries</h3>
                {draft.count === 1 ? <p>One zone uses the whole strip. Choose the two-zone or three-zone profile to adjust boundaries.</p> : <>
                  <Boundary key={`${state.device?.id}-${draft.count}-first`} name="Zone 1 end" value={draft.b1} min={15} max={draft.count === 3 ? draft.b2 - 15 : 85} disabled={!enabled}
                    onValidity={valid => markValidity(0, valid)} onChange={value => editor.edit(c => { profileOf(c).b1 = value; })} />
                  {draft.count === 3 && <Boundary key={`${state.device?.id}-second`} name="Zone 2 end" value={draft.b2} min={draft.b1 + 15} max={85} disabled={!enabled}
                    onValidity={valid => markValidity(1, valid)} onChange={value => editor.edit(c => { profileOf(c).b2 = value; })} />}
                </>}
                <div className="independent-gestures"><h3>Independent long press & alternate swipes</h3>
                  <p>Each assignment is independent in this profile, zone and Fn context. Double tap arms the next alternate swipe for a proposed 2 seconds.</p>
                  {GESTURES.slice(3).map((name, offset) => { const index = offset + 3; return <div className="assignment-row" key={name}>
                    <label htmlFor={`action-${index}`}>{name}</label>
                    <select id={`action-${index}`} aria-label={`${fn ? 'Fn' : 'Normal'} zone ${selectedZone + 1} ${name}`} disabled={!enabled}
                      value={draft.actions[mode][selectedZone * 6 + index]} onChange={e => editor.edit(c => { profileOf(c).actions[mode][selectedZone * 6 + index] = Number(e.target.value); })}>
                      <ActionOptions stationary={index === 3} />
                    </select>
                  </div>; })}
                  <p className="hint">Preview only. Onboard storage and negotiated runtime support are unproven. No Fn sharing, profile removal, firmware install or native save is implied.</p>
                </div>
                <div className="proposal"><h3>Recognition timing <span className="badge">Provisional</span></h3>
                  <dl><div><dt>Tap recognition delay</dt><dd>275 ms</dd></div><div><dt>Long press</dt><dd>One event per contact</dd></div><div><dt>Alternate swipe window</dt><dd>2 seconds after double tap</dd></div></dl>
                  <p className="hint">Read-only engineering starting points for physical validation. No recognizer or firmware is installed here.</p>
                </div>
              </div>
            </Collapsible.Content>
          </Collapsible.Root>
          <footer className="save-bar">
            <div role="status" aria-live="polite" aria-atomic="true" className={`save-status ${state.phase === 'error' ? 'field-error' : ''}`}>
              <strong>{state.phase === 'error' ? 'Preview save failed' : state.phase === 'queued' ? 'Waiting in Preview' : dirty(state) ? 'Preview draft' : 'Preview state'}</strong><p>{phaseText(state)}</p>
            </div>
            <button type="submit" className="primary" disabled={!canSave(state) || !validBoundaries}>
              {state.phase === 'error' ? 'Retry Preview save' : state.phase === 'applying' ? 'Applying in Preview…' : 'Save Preview'}
            </button>
          </footer>
        </form>
        <details className="fixture-tools"><summary>Preview test controls</summary><div className="fixture-controls">
          <label htmlFor="scenario">Next save response</label><select id="scenario" value={scenario} onChange={e => { const next = e.target.value as Scenario; setScenario(next); fixture.scenario = next; }}>
            {SCENARIOS.map(s => <option key={s} value={s}>{({ confirmed: 'Simulated confirmation', queued: 'Queued, no confirmation', error: 'Explicit error', timeout: 'No response (timeout)', disconnect: 'Disconnect during save' })[s]}</option>)}
          </select>
          <button type="button" disabled={!state.device} onClick={() => state.connected ? editor.disconnect() : editor.reconnect()}>{state.connected ? 'Disconnect fixture' : 'Reconnect fixture'}</button>
          <p className="hint">Fixture responses arrive after 650 ms; timeout is 1.8 seconds. Reconnect never replays a save. A queued result stays unconfirmed; edit to create a new draft.</p>
        </div></details>
      </main>
    </div>
  </div>;
}
