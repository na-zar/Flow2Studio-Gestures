import * as Collapsible from '@radix-ui/react-collapsible';
import { useCallback, useEffect, useId, useState, useSyncExternalStore } from 'react';
import { Switch } from './components/switch.js';
import type { Editor } from './editor.js';
import { type PreviewFixture, SCENARIOS, type Scenario } from './fixture.js';
import {
  ACTION_GROUPS,
  canSave,
  DEVICES,
  dirty,
  editable,
  GESTURES,
  PRESETS,
  type Preset,
  phaseText,
  profileOf,
  type ZoneCount,
} from './model.js';

function Icon({ name }: { name: 'keyboard' | 'gestures' | 'chevron' }) {
  return (
    <svg
      className="icon"
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.5"
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden="true"
    >
      {name === 'keyboard' ? (
        <>
          <rect x="3" y="5" width="18" height="14" rx="3" />
          <path d="M7 9h.01M11 9h.01M15 9h.01M7 12h.01M11 12h.01M15 12h.01M7 15h10M18 9h.01M18 12h.01" />
        </>
      ) : name === 'gestures' ? (
        <>
          <rect x="8" y="3" width="8" height="18" rx="4" />
          <path d="m10 8 2-2 2 2m-4 8 2 2 2-2M12 11v2" />
        </>
      ) : (
        <path d="m9 5 7 7-7 7" />
      )}
    </svg>
  );
}

function ActionOptions({ stationary }: { stationary: boolean }) {
  return ACTION_GROUPS.map(([group, actions]) => (
    <optgroup label={group} key={group}>
      {actions
        .filter(([id]) => !stationary || id !== 7)
        .map(([id, label]) => (
          <option key={id} value={id}>
            {label}
          </option>
        ))}
    </optgroup>
  ));
}

function Boundary({
  name,
  value,
  min,
  max,
  disabled,
  onChange,
  onValidity,
}: {
  name: string;
  value: number;
  min: number;
  max: number;
  disabled: boolean;
  onChange: (value: number) => void;
  onValidity: (valid: boolean) => void;
}) {
  const id = useId();
  const [text, setText] = useState(String(value));
  useEffect(() => {
    setText(String(value));
    onValidity(value >= min && value <= max);
  }, [value, min, max, onValidity]); // Bounds change with the other boundary.
  const valid =
    text !== '' && Number.isInteger(Number(text)) && Number(text) >= min && Number(text) <= max;
  return (
    <div className="boundary">
      <label htmlFor={`${id}-range`}>{name}</label>
      <div className="boundary-inputs">
        <input
          id={`${id}-range`}
          type="range"
          min={min}
          max={max}
          step="1"
          value={value}
          disabled={disabled}
          aria-describedby={`${id}-hint`}
          aria-valuetext={`${value} percent`}
          onChange={(e) => onChange(Number(e.target.value))}
        />
        <label className="sr-only" htmlFor={`${id}-number`}>
          {name} in percent
        </label>
        <input
          id={`${id}-number`}
          type="number"
          required
          min={min}
          max={max}
          step="1"
          value={text}
          disabled={disabled}
          aria-invalid={!valid}
          aria-describedby={`${id}-hint`}
          onChange={(e) => {
            const next = e.target.value;
            const number = Number(next);
            const ok = next !== '' && Number.isInteger(number) && number >= min && number <= max;
            setText(next);
            onValidity(ok);
            if (ok) onChange(number);
          }}
        />
        <span aria-hidden="true">%</span>
      </div>
      <p id={`${id}-hint`} className={valid ? 'hint' : 'field-error'}>
        {valid
          ? `${min}–${max}%. Measured from the bottom of the touch strip.`
          : `Enter a whole number from ${min} to ${max}%.`}
      </p>
    </div>
  );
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
  const boundaries =
    draft.count === 1
      ? [0, 100]
      : draft.count === 2
        ? [0, draft.b1, 100]
        : [0, draft.b1, draft.b2, 100];
  const validBoundaries =
    !advanced || draft.count === 1 || (boundaryValid[0] && (draft.count !== 3 || boundaryValid[1]));
  // biome-ignore lint/correctness/useExhaustiveDependencies: changing editor context deliberately clears local validation.
  useEffect(() => {
    setBoundaryValid([true, true]);
  }, [state.device?.id, draft.count, advanced]);
  const markValidity = useCallback(
    (index: 0 | 1, valid: boolean) =>
      setBoundaryValid((previous) =>
        previous[index] === valid
          ? previous
          : index === 0
            ? [valid, previous[1]]
            : [previous[0], valid],
      ),
    [],
  );
  const markFirstValidity = useCallback((valid: boolean) => markValidity(0, valid), [markValidity]);
  const markSecondValidity = useCallback(
    (valid: boolean) => markValidity(1, valid),
    [markValidity],
  );
  function setCount(count: ZoneCount) {
    editor.edit((c) => {
      c.activeProfile = count;
    });
  }
  return (
    <div className="flow-preview">
      <a className="skip-link" href="#gesture-editor">
        Skip to gesture editor
      </a>
      <aside className="sidebar" aria-label="Studio">
        <div className="brand">
          <span className="brand-mark">
            <Icon name="keyboard" />
          </span>
          <span>Flow2Studio</span>
          <span className="badge">Preview</span>
        </div>
        <nav aria-label="Settings views">
          <a href="#gesture-editor" aria-current="page">
            <Icon name="gestures" />
            Touch gestures
          </a>
        </nav>
        <div className="sidebar-foot">
          <span className="local-status">
            <span className="status-dot" />
            Local preview
          </span>
          <p>No device access</p>
          <details>
            <summary>About this preview</summary>
            <p>
              Independent configurator. Source-only development slice. Keyboard, Keys, Macros and
              Settings remain in the existing app.
            </p>
          </details>
        </div>
      </aside>
      <div className="workspace">
        <header className="workspace-header">
          <div className="breadcrumb">
            <Icon name="keyboard" />
            <span>Keyboard</span>
            <Icon name="chevron" />
            <strong>Touch gestures</strong>
          </div>
          <span className="badge">Preview</span>
        </header>
        <div className="device-header">
          <div className="device-picker">
            <label className="sr-only" htmlFor="device">
              Preview keyboard
            </label>
            <Icon name="keyboard" />
            <select
              id="device"
              value={state.device?.id ?? ''}
              onChange={(e) => {
                editor.select(DEVICES.find((d) => d.id === e.target.value) ?? null);
                setZone(0);
              }}
            >
              <option value="">No keyboard selected</option>
              {DEVICES.map((d) => (
                <option key={d.id} value={d.id}>
                  {d.label}
                </option>
              ))}
            </select>
          </div>
          <div className="device-facts">
            <strong>
              <span
                className={`status-dot ${state.device && state.connected ? 'is-connected' : ''}`}
              />
              {state.device
                ? state.connected
                  ? 'Fixture selected'
                  : 'Fixture disconnected'
                : 'No selection'}
            </strong>
            <span>
              {state.device
                ? `${state.device.model} · ${state.device.capability.freshness === 'fresh' ? (state.device.capability.touch ? 'Common gestures available' : 'Gestures unsupported') : 'Cached capabilities'}`
                : 'Choose an example keyboard'}
            </span>
          </div>
        </div>
        <main id="gesture-editor" tabIndex={-1}>
          <div className="page-heading">
            <h1>Touch gestures</h1>
            <p>Choose what each touch does.</p>
          </div>
          <div className="preview-notice">
            <strong>Preview · no device access</strong>
            <p>
              Simulated saves only. Changes stay in memory until reload. Nothing is installed or
              written to a keyboard.
            </p>
          </div>
          {!state.device && (
            <p className="availability">
              Choose a fixture keyboard above to explore assignments and save states.
            </p>
          )}
          {state.device && !editable(state) && (
            <p className="availability">
              {phaseText(state)}{' '}
              {state.device.capability.freshness === 'cached'
                ? 'Choose a fresh fixture above; reconnect does not refresh native capabilities.'
                : 'Choose a supported fixture to edit gestures.'}
            </p>
          )}
          <form
            onSubmit={(e) => {
              e.preventDefault();
              if (validBoundaries) void editor.save();
            }}
          >
            <section aria-labelledby="layout-title" className="settings-section">
              <div className="section-heading">
                <div>
                  <h2 id="layout-title">Touch profile</h2>
                  <p>Each profile keeps its own zone and Fn assignments.</p>
                </div>
                <fieldset className="zone-count" disabled={!enabled}>
                  <legend className="sr-only">Touch profile</legend>
                  {([1, 2, 3] as const).map((count) => (
                    <label key={count}>
                      <input
                        type="radio"
                        aria-label={`${count}-zone profile`}
                        name="zone-count"
                        checked={draft.count === count}
                        onChange={() => setCount(count)}
                      />
                      <span>
                        {count} {count === 1 ? 'zone' : 'zones'}
                      </span>
                    </label>
                  ))}
                </fieldset>
              </div>
              <fieldset className="zone-strip">
                <legend className="sr-only">Choose a zone to edit</legend>
                {[0, 1, 2].slice(0, draft.count).map((i) => (
                  <button
                    key={i}
                    type="button"
                    disabled={!state.device}
                    aria-pressed={selectedZone === i}
                    onClick={() => setZone(i)}
                    style={{ flexGrow: boundaries[i + 1] - boundaries[i] }}
                  >
                    <strong>Zone {i + 1}</strong>
                    <span>
                      {boundaries[i]}–{boundaries[i + 1]}%
                    </span>
                  </button>
                ))}
              </fieldset>
              <p className="hint strip-hint">
                Bottom of strip <span>Top of strip</span>
              </p>
            </section>
            <section className="settings-section" aria-labelledby="assignments-title">
              <div className="section-heading">
                <div>
                  <h2 id="assignments-title">Zone {selectedZone + 1} assignments</h2>
                  <p>{fn ? 'While holding Fn' : 'Without Fn'} · local draft</p>
                </div>
                <div className="fn-control">
                  <label htmlFor="fn-layer">Fn layer</label>
                  <Switch id="fn-layer" checked={fn} onCheckedChange={setFn} />
                </div>
              </div>
              <div className="preset-row">
                <label htmlFor="preset">Quick assignment</label>
                <select
                  id="preset"
                  value=""
                  disabled={!enabled}
                  onChange={(e) => {
                    const preset = PRESETS[e.target.value as Preset];
                    if (preset)
                      editor.edit((c) => {
                        profileOf(c).actions[mode].splice(selectedZone * 6, 3, ...preset.actions);
                      });
                  }}
                >
                  <option value="" disabled>
                    Choose a preset…
                  </option>
                  {Object.entries(PRESETS).map(([key, preset]) => (
                    <option value={key} key={key}>
                      {preset.label}
                    </option>
                  ))}
                </select>
              </div>
              {GESTURES.slice(0, 3).map((name, index) => (
                <div className="assignment-row" key={name}>
                  <div>
                    <label htmlFor={`action-${index}`}>{name}</label>
                    <p>
                      {index === 1
                        ? 'One touch on this zone'
                        : index === 0
                          ? 'Toward the top of the strip'
                          : 'Toward the bottom of the strip'}
                    </p>
                  </div>
                  <select
                    id={`action-${index}`}
                    aria-label={`${fn ? 'Fn' : 'Normal'} zone ${selectedZone + 1} ${name}`}
                    disabled={!enabled}
                    value={draft.actions[mode][selectedZone * 6 + index]}
                    onChange={(e) =>
                      editor.edit((c) => {
                        profileOf(c).actions[mode][selectedZone * 6 + index] = Number(
                          e.target.value,
                        );
                      })
                    }
                  >
                    <ActionOptions stationary={index === 1} />
                  </select>
                </div>
              ))}
              <p className="hint">
                Media, keys, macros and profile actions. Preview never executes an action.
              </p>
            </section>
            <Collapsible.Root
              open={advanced}
              onOpenChange={setAdvanced}
              className="advanced settings-section"
            >
              <Collapsible.Trigger className="disclosure" type="button">
                <span>
                  Advanced settings
                  <span className="disclosure-hint">Long press, alternate swipes & boundaries</span>
                </span>
                <Icon name="chevron" />
              </Collapsible.Trigger>
              <Collapsible.Content>
                <div className="advanced-body">
                  <h3>Zone boundaries</h3>
                  {draft.count === 1 ? (
                    <p>
                      One zone uses the whole strip. Choose the two-zone or three-zone profile to
                      adjust boundaries.
                    </p>
                  ) : (
                    <>
                      <Boundary
                        key={`${state.device?.id}-${draft.count}-first`}
                        name="Zone 1 end"
                        value={draft.b1}
                        min={15}
                        max={draft.count === 3 ? draft.b2 - 15 : 85}
                        disabled={!enabled}
                        onValidity={markFirstValidity}
                        onChange={(value) =>
                          editor.edit((c) => {
                            profileOf(c).b1 = value;
                          })
                        }
                      />
                      {draft.count === 3 && (
                        <Boundary
                          key={`${state.device?.id}-second`}
                          name="Zone 2 end"
                          value={draft.b2}
                          min={draft.b1 + 15}
                          max={85}
                          disabled={!enabled}
                          onValidity={markSecondValidity}
                          onChange={(value) =>
                            editor.edit((c) => {
                              profileOf(c).b2 = value;
                            })
                          }
                        />
                      )}
                    </>
                  )}
                  <div className="independent-gestures">
                    <h3>Independent long press & alternate swipes</h3>
                    <p>
                      Each assignment is independent in this profile, zone and Fn context. Double
                      tap arms one alternate swipe for a proposed 2 seconds.
                    </p>
                    {GESTURES.slice(3).map((name, offset) => {
                      const index = offset + 3;
                      return (
                        <div className="assignment-row" key={name}>
                          <label htmlFor={`action-${index}`}>{name}</label>
                          <select
                            id={`action-${index}`}
                            aria-label={`${fn ? 'Fn' : 'Normal'} zone ${selectedZone + 1} ${name}`}
                            disabled={!enabled}
                            value={draft.actions[mode][selectedZone * 6 + index]}
                            onChange={(e) =>
                              editor.edit((c) => {
                                profileOf(c).actions[mode][selectedZone * 6 + index] = Number(
                                  e.target.value,
                                );
                              })
                            }
                          >
                            <ActionOptions stationary={index === 3} />
                          </select>
                        </div>
                      );
                    })}
                    <p className="hint">
                      Preview only. Onboard storage and negotiated runtime support are unproven. No
                      firmware install or native save is available.
                    </p>
                  </div>
                  <div className="proposal">
                    <h3>
                      Recognition timing <span className="badge">Provisional</span>
                    </h3>
                    <dl>
                      <div>
                        <dt>Tap recognition delay</dt>
                        <dd>275 ms</dd>
                      </div>
                      <div>
                        <dt>Long press</dt>
                        <dd>One event per contact</dd>
                      </div>
                      <div>
                        <dt>Alternate swipe window</dt>
                        <dd>2 seconds after double tap</dd>
                      </div>
                    </dl>
                    <p className="hint">
                      Read-only starting points for physical validation. No recognizer or firmware
                      is installed.
                    </p>
                  </div>
                </div>
              </Collapsible.Content>
            </Collapsible.Root>
            <footer className="save-bar">
              <div
                role="status"
                aria-live="polite"
                aria-atomic="true"
                className={`save-status phase-${state.phase} ${state.phase === 'error' ? 'field-error' : ''}`}
              >
                <strong>
                  {state.phase === 'error'
                    ? 'Preview save failed'
                    : state.phase === 'queued'
                      ? 'Waiting in Preview'
                      : state.phase === 'applying'
                        ? 'Saving in Preview'
                        : state.phase === 'disconnected'
                          ? 'Fixture disconnected'
                          : dirty(state)
                            ? 'Preview draft'
                            : 'Preview state'}
                </strong>
                <p>{phaseText(state)}</p>
              </div>
              <button
                type="submit"
                className="primary"
                disabled={!canSave(state) || !validBoundaries}
              >
                {state.phase === 'error'
                  ? 'Retry Preview save'
                  : state.phase === 'applying'
                    ? 'Applying in Preview…'
                    : 'Save Preview'}
              </button>
            </footer>
          </form>
          <details className="fixture-tools">
            <summary>Preview test controls</summary>
            <div className="fixture-controls">
              <label htmlFor="scenario">Next save response</label>
              <select
                id="scenario"
                value={scenario}
                onChange={(e) => {
                  const next = e.target.value as Scenario;
                  setScenario(next);
                  fixture.scenario = next;
                }}
              >
                {SCENARIOS.map((s) => (
                  <option key={s} value={s}>
                    {
                      {
                        confirmed: 'Simulated confirmation',
                        queued: 'Queued, no confirmation',
                        error: 'Explicit error',
                        timeout: 'No response (timeout)',
                        disconnect: 'Disconnect during save',
                      }[s]
                    }
                  </option>
                ))}
              </select>
              <button
                type="button"
                disabled={!state.device}
                onClick={() => (state.connected ? editor.disconnect() : editor.reconnect())}
              >
                {state.connected ? 'Disconnect fixture' : 'Reconnect fixture'}
              </button>
              <p className="hint">
                Fixture responses arrive after 650 ms; timeout is 1.8 seconds. Reconnect never
                replays a save. A queued result stays unconfirmed; edit to create a new draft.
              </p>
            </div>
          </details>
        </main>
      </div>
    </div>
  );
}
