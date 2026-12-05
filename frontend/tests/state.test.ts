import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import { runInNewContext } from 'node:vm';
import {
  type FixtureDisconnect,
  type FixtureTransport,
  ObsoleteRequest,
  PreviewAdapter,
  type Request,
} from '../src/adapter.js';
import { Editor } from '../src/editor.js';
import { PreviewFixture } from '../src/fixture.js';
import {
  ACTIONS,
  canSave,
  DEVICES,
  dirty,
  initialConfig,
  initialDocument,
  phaseText,
  profileOf,
  validConfig,
  validDocument,
} from '../src/model.js';

test('the full Preview action vocabulary matches the existing touch catalog', () => {
  const context = {
    window: {} as {
      flowActions?: { groups: (...args: unknown[]) => [string, [number, string][]][] };
    },
    label: (usage: number) => `Key ${usage}`,
  };
  runInNewContext(readFileSync('../resources/actions.js', 'utf8'), context);
  const existing = [
    0,
    ...context.window
      .flowActions!.groups('touch', 16, 6, true)
      .flatMap(([, items]) => items.map(([id]) => id)),
  ].sort((a, b) => a - b);
  assert.deepEqual(
    ACTIONS.map(([id]) => id).sort((a, b) => a - b),
    existing,
  );
  assert.equal(ACTIONS.length, 150);
  assert.equal(new Set(ACTIONS.map(([id]) => id)).size, 150);
  assert(ACTIONS.every(([, label]) => typeof label === 'string' && label.length > 0));
  for (const [id] of ACTIONS) {
    const document = initialDocument();
    document.profiles[3].actions[1][12] = id;
    assert(validDocument(document), `Existing action ${id} rejected`);
  }
});

class ControlledTransport implements FixtureTransport {
  readonly kind = 'fixture' as const;
  requests: Request[] = [];
  listeners = new Set<(message: unknown) => void>();
  disconnected = new Set<(event: FixtureDisconnect) => void>();
  send = (request: Request) => {
    this.requests.push(request);
  };
  subscribe = (listener: (message: unknown) => void) => {
    this.listeners.add(listener);
    return () => {
      this.listeners.delete(listener);
    };
  };
  onDisconnect = (listener: (event: FixtureDisconnect) => void) => {
    this.disconnected.add(listener);
    return () => {
      this.disconnected.delete(listener);
    };
  };
  reply(
    id: number,
    result: unknown = this.requests.find((r) => r.id === id)?.args ?? initialConfig(),
  ) {
    for (const listener of this.listeners) listener({ id, result });
  }
  fail(id: number, error: string) {
    for (const listener of this.listeners) listener({ id, error });
  }
}
const capability = { touch: true, freshness: 'fresh' } as const;
const scope = { device: 'fixture-84', epoch: 1, revision: 0 };
function edited(t: { after: (fn: () => void) => void }) {
  const transport = new ControlledTransport();
  const editor = new Editor(transport, 1000);
  t.after(() => editor.dispose());
  editor.edit((c) => {
    profileOf(c).actions[0][0] = 3;
  });
  return { transport, editor };
}

test('exact legacy envelope and deep-copy ownership; no writes on construction', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  assert.equal(transport.requests.length, 0);
  const config = initialConfig();
  const pending = adapter.request('setTouch', config);
  config.actions[0][0] = 4;
  assert.deepEqual(transport.requests[0], {
    id: 1,
    action: 'setTouch',
    args: initialConfig(),
    device: 'fixture-84',
  });
  transport.reply(1, initialConfig());
  assert.equal((await pending).outcome, 'confirmed');
});
test('late response from previous device and returning to that device cannot confirm a draft', async (t) => {
  const { transport, editor } = edited(t);
  const previous = editor.save();
  editor.select(DEVICES[1]);
  editor.select(DEVICES[0]);
  transport.reply(1);
  await previous;
  assert.equal(editor.getSnapshot().phase, 'draft');
  assert.equal(profileOf(editor.getSnapshot().draft).actions[0][0], 3);
  assert.equal(profileOf(editor.getSnapshot().confirmed).actions[0][0], 1);
});
test('late response from previous revision cannot overwrite newer edit', async (t) => {
  const { transport, editor } = edited(t);
  const old = editor.save();
  editor.edit((c) => {
    profileOf(c).actions[0][0] = 4;
  });
  const current = editor.save();
  transport.reply(1);
  await old;
  assert.equal(editor.getSnapshot().phase, 'applying');
  transport.reply(2, transport.requests[1].args);
  await current;
  assert.equal(profileOf(editor.getSnapshot().draft).actions[0][0], 4);
  assert.equal(editor.getSnapshot().phase, 'confirmed');
});
test('queued is neither confirmed nor verified, and retains the unsaved snapshot', async (t) => {
  const { transport, editor } = edited(t);
  const saving = editor.save();
  transport.reply(1, { ...transport.requests[0].args, queued: true });
  await saving;
  const state = editor.getSnapshot();
  assert.equal(state.phase, 'queued');
  assert.equal(dirty(state), true);
  assert.equal(canSave(state), false);
  assert.equal(profileOf(state.confirmed).actions[0][0], 1);
  assert.match(phaseText(state), /No confirmation or verification/);
  editor.edit((c) => {
    profileOf(c).actions[0][2] = 3;
  });
  assert.equal(editor.getSnapshot().phase, 'draft');
});
test('disconnect retains draft, rejects old reply, and reconnect never writes or replays', async (t) => {
  const { transport, editor } = edited(t);
  const pending = editor.save();
  editor.disconnect();
  transport.reply(1);
  await pending;
  assert.equal(editor.getSnapshot().phase, 'disconnected');
  assert.equal(profileOf(editor.getSnapshot().draft).actions[0][0], 3);
  assert.equal(canSave(editor.getSnapshot()), false);
  editor.reconnect();
  assert.equal(editor.getSnapshot().phase, 'draft');
  assert.equal(transport.requests.length, 1);
  editor.edit((c) => {
    profileOf(c).actions[1][1] = 4;
  }); // Offline draft edits are also supported.
  editor.disconnect();
  editor.edit((c) => {
    profileOf(c).actions[1][1] = 5;
  });
  assert.equal(profileOf(editor.getSnapshot().draft).actions[1][1], 5);
  assert.equal(transport.requests.length, 1);
});
test('explicit error keeps draft and requires a deliberate retry; no automatic success', async (t) => {
  const { transport, editor } = edited(t);
  const first = editor.save();
  transport.fail(1, 'Simulated rejection.');
  await first;
  assert.equal(editor.getSnapshot().phase, 'error');
  assert.equal(transport.requests.length, 1);
  assert.match(phaseText(editor.getSnapshot()), /Retry explicitly/);
  assert.equal(dirty(editor.getSnapshot()), true);
  const retry = editor.save();
  transport.reply(2, transport.requests[1].args);
  await retry;
  assert.equal(editor.getSnapshot().phase, 'confirmed');
  assert.equal(dirty(editor.getSnapshot()), false);
  assert.match(phaseText(editor.getSnapshot()), /No keyboard verification/);
});
test('timeout preserves outcome uncertainty; a late response cannot rescue the timed-out request', async (t) => {
  const transport = new ControlledTransport();
  const editor = new Editor(transport, 5);
  t.after(() => editor.dispose());
  editor.edit((c) => {
    profileOf(c).actions[0][0] = 3;
  });
  await editor.save();
  assert.equal(editor.getSnapshot().phase, 'error');
  assert.match(phaseText(editor.getSnapshot()), /timed out/);
  transport.reply(1);
  assert.equal(editor.getSnapshot().phase, 'error');
  assert.equal(dirty(editor.getSnapshot()), true);
});
test('unsupported, cached and empty selections cannot send requests', async (t) => {
  const { transport, editor } = edited(t);
  for (const device of [DEVICES[2], DEVICES[3], null]) {
    editor.select(device);
    editor.edit((c) => {
      profileOf(c).b1 = 55;
    });
    await editor.save();
  }
  assert.equal(transport.requests.length, 0);
  editor.select(DEVICES[0]);
  assert.equal(profileOf(editor.getSnapshot().draft).actions[0][0], 3);
});
test('duplicate Save dispatches only one request', async (t) => {
  const { transport, editor } = edited(t);
  const first = editor.save();
  await editor.save();
  assert.equal(transport.requests.length, 1);
  transport.reply(1, transport.requests[0].args);
  await first;
});
test('malformed replies and a malformed queue state are errors, never confirmation', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  for (const result of [
    { ok: true },
    { ...initialConfig(), queued: 'yes' },
    { ...initialConfig(), b1: 2 },
  ]) {
    const pending = adapter.request('setTouch', initialConfig());
    const rejected = assert.rejects(pending, /Invalid fixture/);
    transport.reply(transport.requests[transport.requests.length - 1].id, result);
    await rejected;
  }
});
test('unknown/event IDs do not complete a pending operation', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  let completed = false;
  const pending = adapter.request('readTouch', {}).then((reply) => {
    completed = true;
    return reply;
  });
  transport.reply(0);
  transport.reply(100);
  await Promise.resolve();
  assert.equal(completed, false);
  transport.reply(1, initialConfig());
  await pending;
  assert.equal(completed, true);
});
test('scope cancellation and disposal release requests and subscriptions', async () => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  adapter.setScope(scope, capability);
  const pending = adapter.request('setTouch', initialConfig());
  const rejected = assert.rejects(pending, ObsoleteRequest);
  adapter.setScope({ ...scope, revision: 1 }, capability);
  await rejected;
  adapter.dispose();
  assert.equal(transport.listeners.size, 0);
  await assert.rejects(adapter.request('setTouch', initialConfig()), /No active/);
});
test('fixture selection is mandatory and no native fallback exists', () => {
  assert.throws(
    () => new PreviewAdapter({ kind: 'native' } as unknown as FixtureTransport),
    /only an explicit fixture/,
  );
});
test('invalid bounds, action IDs, and scrolling on tap never reach transport', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  const cases = [initialConfig(), initialConfig(), initialConfig()];
  cases[0].count = 3;
  cases[0].b1 = 60;
  cases[0].b2 = 66;
  cases[1].actions[0][0] = 8;
  cases[2].actions[0][1] = 7;
  for (const c of cases) {
    assert.equal(validConfig(c), false);
    await assert.rejects(adapter.request('setTouch', c), /Invalid touch/);
  }
  assert.equal(transport.requests.length, 0);
});
test('deterministic injected disconnect fixture triggers lifecycle without native discovery', async (t) => {
  const fixture = new PreviewFixture(1);
  fixture.scenario = 'disconnect';
  const editor = new Editor(fixture);
  t.after(() => {
    editor.dispose();
    fixture.dispose();
  });
  editor.edit((c) => {
    profileOf(c).actions[0][0] = 3;
  });
  await editor.save();
  assert.equal(editor.getSnapshot().phase, 'disconnected');
  assert.equal(dirty(editor.getSnapshot()), true);
});
for (const transition of ['switch', 'switch-away-and-back', 'reconnect'] as const) {
  test(`delayed disconnect is scoped to its originating request: ${transition}`, async (t) => {
    const fixture = new PreviewFixture(5);
    fixture.scenario = 'disconnect';
    const editor = new Editor(fixture);
    t.after(() => {
      editor.dispose();
      fixture.dispose();
    });
    editor.edit((c) => {
      profileOf(c).actions[0][0] = 3;
    });
    const pending = editor.save();
    if (transition === 'reconnect') {
      editor.disconnect();
      editor.reconnect();
    } else {
      editor.select(DEVICES[1]);
      if (transition === 'switch-away-and-back') editor.select(DEVICES[0]);
    }
    await pending;
    await new Promise((resolve) => setTimeout(resolve, 15));
    assert.equal(editor.getSnapshot().connected, true);
    assert.notEqual(editor.getSnapshot().phase, 'disconnected');
    assert.equal(
      editor.getSnapshot().device?.id,
      transition === 'switch' ? DEVICES[1].id : DEVICES[0].id,
    );
  });
}
test('sparse request/reply banks are rejected before confirmation in both schemas', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  for (const missingBank of [false, true]) {
    const legacy = initialConfig();
    const document = initialDocument();
    if (missingBank) {
      legacy.actions = new Array(2) as [number[], number[]];
      document.profiles[3].actions = new Array(2) as [number[], number[]];
    } else {
      legacy.actions[1] = new Array(9);
      document.profiles[3].actions[1] = new Array(18);
    }
    assert.equal(validConfig(legacy), false);
    assert.equal(validDocument(document), false);
    await assert.rejects(adapter.request('setTouch', legacy), /Invalid touch/);
    await assert.rejects(adapter.request('previewSaveGestures', document), /Invalid independent/);
    const before = transport.requests.length;
    const first = adapter.request('setTouch', initialConfig());
    const firstRejected = assert.rejects(first, /Invalid fixture response/);
    transport.reply(transport.requests[before].id, legacy);
    await firstRejected;
    const second = adapter.request('previewSaveGestures', initialDocument());
    const secondRejected = assert.rejects(second, /Invalid fixture response/);
    transport.reply(transport.requests[before + 1].id, document);
    await secondRejected;
  }
  assert.equal(transport.requests.length, 4); // Only valid requests reached send.
});
test('normalization exceptions reject the request and permit a later valid request', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  const malformed = initialConfig();
  const actions = malformed.actions;
  let reads = 0;
  Object.defineProperty(malformed, 'actions', {
    get() {
      if (++reads > 1) throw new Error('Normalization failed');
      return actions;
    },
  });
  const pending = adapter.request('setTouch', initialConfig());
  const rejected = assert.rejects(pending, /Normalization failed/);
  assert.doesNotThrow(() => transport.reply(1, malformed));
  await rejected;
  const retry = adapter.request('setTouch', initialConfig());
  transport.reply(2, initialConfig());
  assert.equal((await retry).outcome, 'confirmed');
});
test('all 72 independent gesture slots across three profiles and two Fn contexts survive fixture Save', async (t) => {
  const { transport, editor } = edited(t);
  // (1 + 2 + 3) zones × 2 physical Fn contexts × 6 assignments = 72 slots.
  editor.edit((d) => {
    for (const count of [1, 2, 3] as const)
      for (const bank of [0, 1])
        for (let zone = 0; zone < count; zone++) {
          d.profiles[count].actions[bank].splice(
            zone * 6,
            6,
            1,
            bank ? 5 : 4,
            2,
            bank ? 3 : 6,
            9,
            10,
          );
        }
  });
  const before = editor.getSnapshot().draft;
  assert.equal(validDocument(before), true);
  const saving = editor.save();
  const request = transport.requests[0];
  assert.equal(request.action, 'previewSaveGestures');
  assert.deepEqual(request.args, before);
  transport.reply(1);
  await saving;
  assert.deepEqual(editor.getSnapshot().confirmed, before);
  assert.equal(
    Object.values(before.profiles).reduce((sum, profile) => sum + profile.actions.flat().length, 0),
    72,
  );
});
test('independent edits never alias opposite Fn, another profile or another gesture', async (t) => {
  const { editor } = edited(t);
  const before = initialDocument();
  editor.edit((d) => {
    d.profiles[3].actions[0][3] = 5;
    d.profiles[2].actions[1][10] = 6;
    d.activeProfile = 3;
  });
  const after = editor.getSnapshot().draft;
  assert.equal(after.profiles[3].actions[0][3], 5);
  assert.equal(after.profiles[3].actions[1][3], before.profiles[3].actions[1][3]);
  assert.equal(after.profiles[3].actions[0][1], before.profiles[3].actions[0][1]);
  assert.deepEqual(after.profiles[1].actions[1], before.profiles[1].actions[1]);
  editor.edit((d) => {
    d.activeProfile = 2;
  });
  assert.equal(editor.getSnapshot().draft.profiles[3].actions[0][3], 5);
  assert.equal(editor.getSnapshot().draft.profiles[2].actions[1][10], 6);
});
test('independent documents cannot be coerced into legacy setTouch and legacy responses cannot drop fields', async (t) => {
  const transport = new ControlledTransport();
  const adapter = new PreviewAdapter(transport);
  t.after(() => adapter.dispose());
  adapter.setScope(scope, capability);
  // Runtime rejection still applies if a caller circumvents TypeScript.
  await assert.rejects(adapter.request('setTouch', initialDocument() as never), /Invalid touch/);
  const pending = adapter.request('previewSaveGestures', initialDocument());
  const rejected = assert.rejects(pending, /Invalid fixture response/);
  transport.reply(1, initialConfig());
  await rejected;
  assert.equal(transport.requests.length, 1);
});
