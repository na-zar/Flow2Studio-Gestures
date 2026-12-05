# Gesture editor Preview

Offline React + TypeScript development slice. **Preview only: no device access,
native writes, persistent storage, firmware, account or server.** The legacy UI
remains the default; this directory does not change the native entry selection.

From this directory, using **Node 26.13.0 / npm 11.20.0**:

```sh
npm ci --ignore-scripts
npm run check
```

`check` runs typecheck, production build, static offline invariants and the Node
test suite. Tests require the build artifacts, so run `build` before `test` when
running scripts separately. No `npx`, global CLI or package generation is needed.
The exact direct versions and transitive resolutions are committed. `.npmrc`
enforces engines and exact saves. Native app users will need none of these tools.

The build emits exactly these files into **`../dist/frontend/`** (ignored):

- `index.html`: dedicated Preview HTML with relative classic script and CSS links.
- `preview.js`: one self-contained classic IIFE, including React and Radix.
- `preview.css`: local conventional CSS, scoped to the Preview.
- `THIRD-PARTY-NOTICES.txt`: copied source and runtime license notices.

Open the emitted `index.html` via `file://` for manual inspection. The source
`frontend/index.html` is the HTML template; its assets live in the output
directory. No server is required. Actual browser/WKWebView acceptance is pending.

## What is editable

The 1-, 2- and 3-zone profiles retain **six independent assignments for every
zone in each physical Fn context**: swipe up, tap, swipe down, long press,
alternate swipe up and alternate swipe down. This is 72 independent slots over
the three profiles. Switching profiles or normal/Fn views never aliases or
deletes assignments. Common-action presets touch only up/tap/down in the selected
zone and Fn context. Long/alternate controls are disclosed under Advanced settings.

The common legacy action IDs retain their existing meanings (volume, mute,
media, brightness, scrolling and unassigned). Scrolling is offered only for
swipes. Key/macro/profile actions remain a subsequent editor slice. Numeric and
range boundary controls share limits: endpoints stay within 15–85%, and internal
three-zone boundaries remain at least 15% apart. Values run bottom to top.
Timing and double-tap arming copy are provisional; no recognizer executes here.

Changing the profile radio selects that Preview profile and is part of the
fixture document's draft selection. It does not activate a keyboard profile.
Fn is a view switch; it never sends a command or rewrites the other bank.

## Save and lifecycle contract

Drafts and simulated confirmations exist only in memory. Closing/reloading loses
them. Device selection retains separate in-memory drafts. Disconnect retains
drafts; reconnect never replays a request. Save is explicit. A queued result does
not advance the confirmed snapshot or imply verification. Errors and timeouts
keep the desired draft and say the outcome is unconfirmed. Retry is deliberate.
Editing after a queue creates a new draft. Fixture controls choose confirmation,
queue, error, timeout or disconnect for the next save.

`adapter.ts` uses the existing envelope `{id, action, args, device}`. Legacy
`readTouch`/`setTouch` contracts remain typed and tested independently. The editor
uses **`previewSaveGestures`**, a fixture-only action containing the full versioned
`independent-gestures-preview-v1` document, all three profiles and both Fn banks.
It is not an existing or proposed native command. Passing that document to legacy
`setTouch` is rejected; a legacy-shaped reply cannot confirm an independent save.
There is no conversion to the existing 72-byte format and no dropping of slots.
Connecting independent saves requires a separately negotiated storage/runtime
protocol with actual onboard support.

Every request tracks its internal device, session epoch and draft revision. IDs
are monotonically increasing for the adapter's lifetime; timeout, disconnect,
selection, revision change and disposal clean up pending work. Late replies are
ignored. Capability state distinguishes fresh, cached, unsupported and unknown;
cached or unsupported fixtures cannot save. Selection/reconnect in this fixture
does not represent a native capability handshake. The transport must be supplied
explicitly with `kind: 'fixture'`. This entry never probes `window.webkit`, owns
no `flowReceive` handler, and never falls back to native transport.

## Dependencies and source ownership

Runtime: React/react-dom **19.3.1**, Radix Switch **1.4.2** and Collapsible **1.2.2**.
Build: Vite **8.4.1**, TypeScript **7.0.2**. Tests: jsdom **31.0.1** and Node's test
runner. Type definitions are also exact in `package.json`. No router, store,
animation library, Tailwind, CDN, dynamic import, web font or service worker.

The source-owned Switch is manually adapted from shadcn/ui's Radix/new-york-v4
family, commit `28ec0d7ad085fac9a03605318684cc8faa29917b`. Its URL, MIT license and
modifications are in `THIRD-PARTY-NOTICES.txt`; the original MIT license is retained
under `vendor/`. No shadcn CLI ran. Regenerate notices deliberately after dependency
or source updates with `node scripts/write-notices.mjs`, then review the diff.
The notice file includes all 17 runtime packages' full installed license texts.

React/react-dom peers match; both Radix packages accept React 19. Registry checks
and engine-strict installation verified the actual selected metadata: Vite requires
Node `^20.19.0 || >=22.12.0`, TypeScript `>=16.20.0`, and jsdom requires
`^22.22.2 || ^24.15.0 || >=26.0.0`. Our pinned Node satisfies them. Optional Vite
preprocessor/canvas peers are not needed or installed. `npm ls --all` verifies
the installed dependency/peer graph. npm audit is a dependency observation, not
security certification of this frontend.

## Compatibility and verification boundaries

Vite's JS and CSS targets are explicitly `safari15`. CSS uses ordinary scoped
rules and a `:focus` fallback, not Tailwind 4, nesting, color-mix, :has or @property.
The bundle has no fetch/XHR/WebSocket/EventSource, native bridge, storage,
runtime module imports or service worker entry points. An HTML CSP prohibits
connections, workers, fonts, objects and forms. `style-src 'unsafe-inline'` is
needed for proportional zone widths and Radix's measured inline styles; there
are no inline scripts or HTML handlers. `file://` CSP behavior needs native testing.

The automated production smoke test loads the actual local HTML, script and CSS
in jsdom with network/native/storage denied. UI tests use development StrictMode.
jsdom lacks rendering, native keyboard default actions and ResizeObserver layout;
the test-only observer stub does not prove those features work in WebKit.

No real browser, Safari 15/current WKWebView, native application, VoiceOver,
visual/contrast audit, text enlargement/localization, reduced-motion rendering,
physical keyboard, hardware persistence or real interaction latency was verified.
Light/dark, narrow layouts, reduced motion, native labels/range/select semantics
and visible focus are implemented, with manual acceptance still required. No
preview browser tool or server was started. See `../docs/frontend-slice.md` for
the delivery evidence and coordinator integration boundary.
