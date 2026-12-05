# flow-ieo: isolated independent-gesture Preview

Date: 2026-12-05. Implementation sub-agent for the dedicated coordinator. Scope:
new `frontend/**` plus this report only. Purpose: a finite, reviewable offline
React gesture editor slice before native integration. Tools: shell, npm registry metadata, direct GitHub source/license retrieval,
TypeScript/Vite and Node/jsdom tests.

The coordinator relayed the user's definitive decision, “i want fully independent
mappings, let’s do it properly.” This implementation follows that decision: all
three profiles remain present, each zone has six independent gesture assignments
in both physical Fn contexts. There are 72 independent slots in total. No
opposite-Fn aliasing, profile removal or assumed storage expansion is implemented.
The earlier pending-preference/read-only-advanced restriction is superseded for
this fixture. Onboard storage/runtime acceptance remains unresolved.

## Delivered boundary

The UI says **Preview · no device access** and repeats that settings and saves
are simulated and held in memory. It includes quiet navigation, fixture identity
and capability summary, normal/Fn view, retained 1/2/3-zone profiles, common-action
selectors/presets, range plus numeric boundaries, disclosed independent long and
alternate swipe controls, provisional timing copy, explicit Save/Retry and visible
draft/applying/queued/confirmed/error/disconnected states. A queued result never
updates the confirmed snapshot. No state is called device-verified.

The typed adapter preserves the existing request envelope and legacy action
semantics. The expanded document has a **fixture-only `previewSaveGestures` action**;
it never travels through legacy `setTouch`. Legacy requests and responses cannot
silently absorb or truncate independent fields. This action is not a native ABI
proposal. Native capability negotiation, storage schema and write/readback
contracts must be decided and implemented before a live entry can be connected.

No native code, resources, root scripts, distribution inventory, CI or Beads were
edited. No device was discovered or opened. The legacy entry remains default.
The coordinator owns developer entry selection, native build/copy integration,
explicit distribution inventory changes and the repository-wide integration gate.

## Checks and artifacts

Run from `frontend/`:

```sh
npm ci --ignore-scripts
npm run check
npm ls --all
```

The implementation run passed typecheck, production build, static offline checks
and **26 tests**. Coverage includes exact legacy envelope, stale device and
revision replies, queue versus confirmation, explicit error/retry, timeout,
disconnect/draft retention, cached/unsupported/empty capability gates, request
cleanup, duplicate Save, malformed replies, all 72 independent slots preserved,
no independent-to-legacy coercion, no writes on mount/StrictMode, real selector
edits, progressive disclosure, numeric validation and the production `file://`
HTML/JS/CSS smoke test with network/native/storage denied.

Exact tools observed: Node **26.13.0**, npm **11.20.0**, macOS **27.2.1**, arm64,
machine model **Mac16,10**. Direct dependency metadata and actual engine/peer
requirements were checked before installation. Strict engine installation and
the committed package lock pin the resolved graph. Install audit reported no
known vulnerabilities at the time; this is not an independent security review.

`npm run build` emits only these files into the ignored root `dist/frontend/`:
`index.html`, `preview.js` (classic self-contained IIFE), `preview.css`, and
`THIRD-PARTY-NOTICES.txt`. The source HTML links local emitted names with no module
loading or server. JS and CSS targets are explicitly Safari 15. No CDN/fonts,
dynamic imports, service worker, persistent browser storage or native fallback.

Vite reports `MODULE_LEVEL_DIRECTIVE` warnings for Radix's `"use client"` modules.
These directives mark server/client boundaries in server frameworks; this entry
is entirely client-rendered and bundles those modules into one classic IIFE.
Warnings remain visible and were not suppressed. They are not WebKit acceptance.

## Sources and design review

Read PRODUCT.md, DESIGN.md, ADR 0001 and the existing action/bridge implementation.
Used the coordinator-installed modified Impeccable **4.13.1-local-guidance.1** from the project-local skill,
plus `reference/operate.md`, `reference/mode-operate.md` and
`reference/craft-floor.md`. This is the Apache-2.0 documentation derivative pinned
to `pbakaus/impeccable@fd00b34ef636a3b69b82e500b18370664dc9274e`.
No original launcher, hooks, upload, account, configuration or agents were used.
Applied the existing Linear research to task hierarchy, familiar controls,
progressive disclosure and truthful save states. No claim about Linear internals.

The source-owned Switch uses shadcn/ui Radix/new-york-v4 source at
`28ec0d7ad085fac9a03605318684cc8faa29917b`. A GitHub API attempt hit its public
rate limit; the commit was then resolved through read-only `git ls-remote`, and
the source and license were fetched by immutable raw URLs. Source URL, pin,
MIT copyright, manual adaptation and changes are recorded in
`frontend/THIRD-PARTY-NOTICES.txt`. No generator ran. The full source license and
17 runtime dependency licenses are retained and copied into the output.

This is implementation self-check plus automated evidence, not independent review
or user acceptance. Native/browser/VoiceOver verification, actual keyboard
navigation and focus behavior, visual light/dark/narrow/zoom/localization/contrast
review, reduced-motion rendering, Safari 15/current WKWebView offline/CSP load,
performance measurements and physical hardware remain **unverified**. jsdom
is not a browser engine and its test-only ResizeObserver stub has no layout.
No browser tool, native app or localhost server was opened. No hardware readiness,
firmware installation or durable save behavior is claimed.

## Coordinator integration additions

The integrated Preview retains all 150 existing action IDs, including keys,
modifiers, macros and touch profiles. Grouped selectors replace the initial
common-action subset; a regression compares the IDs with the original shared
action catalog. Preview never executes an action. Key/macro/profile selections
are checked across profile/Fn navigation.

The fixture document retains its explicit Preview identity and presentation
order: up, tap, down, long, alternate-up, alternate-down. It is not the C
GCFG snapshot from docs/independent-mapping-contract.md, whose canonical order
is tap, long, up, down, alternate-up, alternate-down. No converter or native
serialization is implied: future integration must map named slots explicitly
and verify cross-language golden fixtures before any device writes.

Root CI separately runs frontend clean-install/typecheck/build/tests. The
source-only app still uses the legacy entry and bundles no Preview JavaScript.
All runtime/native/browser and physical acceptance gaps above remain open.

Coordinator verification: clean installed dependency graph, typecheck, offline build,
static invariants and **28 frontend tests passed** after the complete action
catalogue integration. The root gate additionally runs the independent C core
checks at O0/O2 and under ASan/UBSan; no native/browser rendering is implied.

## Independent review and corrections

An independent review of integrated commit
`70c558f99e7726c11e5bdd79f954ce73ffc6498a` found two P2 issues: an old
fixture-save disconnect could disconnect a newly selected fixture, and sparse
banks could pass validation and leave reply normalization unsettled. The
coordinator corrected both: disconnect events are matched to the originating
pending request/device/session, all required action indices must be owned and
dense, and normalization exceptions reject the pending request.

The updated **33 frontend tests pass**, including switching away/back or
reconnecting before a delayed disconnect, sparse requests/replies for both
schemas, and recovery after a normalization exception. The correction commit
has not received an independent re-check. The C core had no findings in that
review. This remains a draft development stage; native/browser/visual and
physical acceptance gaps above are unchanged.
