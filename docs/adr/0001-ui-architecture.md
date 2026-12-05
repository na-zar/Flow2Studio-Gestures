# ADR 0001: staged React settings UI inside the existing WKWebView

Date: 2026-12-05. Owner: flow-vjq. Status: proposed technical decision for the user-authorized UI migration; implementation and acceptance pending.

## Context

The user explicitly wants shadcn or a similar maintained UI approach and Linear's clarity, coherence and speed. The current application uses Objective-C/AppKit, a bundled WKWebView, a privileged native bridge, and plain JS/CSS. Its frontend relies on shared globals and render/response wrappers, while the native layer already owns transport, consent and device persistence.

The source-only baseline declares macOS 12.0 support. Current shadcn defaults normally introduce Tailwind 4, whose documented Safari floor is 16.4. Safari 16.4 was available on Monterey, but the macOS 12.0 declaration does not guarantee that engine. No native engine matrix has been tested.

The exact user-supplied AI SDK helper URL is a live offline conversation-fixture guide. It does not create a product requirement for AI or a hosted service.

## Decision

Use **React + TypeScript, built with Vite, running as bundled local content in the existing WKWebView**. Adopt a small set of source-owned shadcn/Radix-family components and consistent project design tokens. Retain Objective-C, transport, firmware, persistence and consent handling.

Preserve the current OS support declaration. The first slice uses scoped, conventional CSS and maintained Radix primitives where standard shadcn-generated Tailwind 4 styling would exceed the tested engine floor. Copied shadcn components may be restyled: record source URL, source family, generation version, license and modifications. This explicitly uses the user's “or similar” allowance. Standard Tailwind 4 output is eligible only after an explicit engine support decision and native verification.

Start with one gesture-settings view using a deterministic injected bridge fixture. Build it as a separate bundled entry selected only through a developer build option; keep the legacy entry available and default until acceptance. The new entry does not load legacy gesture scripts or install duplicate global response handlers. If later mounted as an island, disable the legacy owner for that surface before subscribing the new owner.

### Ownership and data contract

| Layer | Responsibility |
| --- | --- |
| React components | Layout, focus, accessible controls, draft editing, display of native facts. |
| Typed frontend adapter | Existing request envelope `{id, action, args, device}`, response/event decoding, pending-request cleanup, device/revision scoping and subscriptions. |
| Frontend state | Selected device/capabilities, draft and confirmed snapshots, local/queued/in-flight/error/disconnected states. No new global store library until needed. |
| Objective-C bridge | Authorize actions, validate every input, maintain device identity and capability gates, serialize actual I/O, enforce consent and report genuine outcomes. |
| Existing native persistence | Device-keyed pending work and existing storage. A UI refresh does not migrate firmware formats or assert additional persistence guarantees. |

Preserve wire names and semantics. A frontend schema/type is not a native security check. Fixture mode must be selected explicitly and must not silently fall back to native writes. Lifecycle initialization and React development Strict Mode must not trigger writes. Dispose subscriptions and reject/ignore obsolete responses when a device or view changes.

### Build and runtime boundary

- Commit source, exact direct versions and a package lockfile. Pin Node/npm and verify all engine/peer requirements before installing the chosen set.
- Emit one self-contained classic IIFE with React included, plus local CSS/assets. Avoid externalized React, runtime package imports, code splitting and module-fetch assumptions under `file://`.
- Use relative paths and explicitly configure JS/CSS browser targets. Initial compatibility candidate is Safari 15 for the declared macOS 12.0 floor; actual WKWebView acceptance is mandatory.
- Make the production app build produce/copy the frontend artifacts into the app's existing `Contents/Resources/ui` read-access boundary. The checked-in source must remain distinguishable from generated output.
- The installed application needs no Node, package manager, localhost server, CDN, external fonts, service worker, account, model or API key. Build-time package retrieval is a separate concern from offline runtime.
- Preserve file-only navigation and keyed native external links. Inventory inline style/script needs before adding a restrictive CSP. Keep native update checks separate from frontend network access.
- Candidate metadata observed on 2026-12-05: React/react-dom 19.3.1, Vite 8.4.1, TypeScript 7.0.2, shadcn CLI 4.24.1, radix-ui 1.8.2. These versions are research observations, not a resolved or tested lockfile.

### Interaction and save-state contract

Use a stable device header, quiet navigation and consistent settings rows. Display common assignments first; put advanced timing/zone settings in a labelled disclosure. Keep save errors, queued work and device identity visible when advanced content is collapsed.

Show a draft change immediately, with one explicit Save action for the initial new editor. Avoid accidental auto-apply from discovery, hydration, presets, focus or component mounting. If a later slice retains auto-apply for a specific existing setting, document that choice and use the same state rules.

Use these distinct meanings:

| State | Meaning |
| --- | --- |
| Draft / Unsaved changes | Edited in memory; no persistence claim. |
| Saved in Studio | Existing local persistence confirmed; no device claim. |
| Waiting for keyboard | Native deferred store accepted the intended write for that device. |
| Applying | A native operation is in flight; no completion claim. |
| Applied to keyboard | Native contract confirms the current device/revision outcome. |
| Verified | Only when native evidence includes the claimed readback/verification. |
| Failed / Disconnected | Keep the draft and explanation visible; provide deliberate retry. |

A transport acknowledgment, localStorage write, animation, or successful React render cannot produce “verified.” Unknown state remains unknown. The native firmware/protocol owner determines what can actually be confirmed.

## First migration slice and completion criteria

1. Build a fixture-driven gesture settings entry: selected-device summary, capability-dependent assignment rows, common presets, advanced disclosure, labelled boundary controls and clear Save/Retry states.
2. Preserve each existing gesture action's semantics; add no new firmware/protocol behavior. Connect existing native commands only after adapter and state-transition checks pass.
3. Demonstrate deterministic cases for empty selection, unsupported capability, cached/stale values, queued write, success, explicit error, timeout, disconnect, reconnect and late reply from a previous device/revision.
4. Complete keyboard interaction: logical focus order, visible focus, Space activation of switches, select/range key behavior, Escape dismissal and focus restoration. Provide a numeric or clickable alternative to boundary dragging. Do not consume typing in text fields or native/system shortcuts.
5. Verify light/dark, contrast, text enlargement, long/localized labels, reduced motion and empty/error states. Retain status text in addition to color. Check VoiceOver in the actual app.
6. Prove a production bundle loads with network unavailable in WKWebView on the oldest supported engine and a current engine. Check assets, local URLs, runtime APIs and package syntax, not just Vite compilation or jsdom.
7. Measure local interaction latency on a named machine. Initial target: visible feedback within 100 ms and no avoidable editing task above 50 ms; device I/O has a separate measured timeline.
8. Keep rollback to the legacy entry simple. Record exact build/test commands, tool versions, screenshots or recordings where relevant, independent review findings and remaining gaps.

No step here authorizes a hardware operation. Native UI tests must use fixture transport until separately authorized. Hardware acceptance cannot be inferred from fixtures.

## Alternatives and consequences

| Option | Assessment |
| --- | --- |
| Continue plain JS/CSS, extract modules and improve native HTML controls | Lowest build/dependency cost; still viable for a narrow repair. Less aligned with the user's explicit shadcn/similar migration direction and leaves more custom component/state machinery to maintain. |
| React + standard shadcn/Tailwind 4 | Good maintained ecosystem and source ownership. Requires a deliberate Safari 16.4+ engine floor or a verified compatibility strategy; cannot silently inherit the macOS 12.0 declaration. |
| React + Radix/source-owned shadcn components + scoped CSS | Selected initial approach: meets the requested component approach while preserving the existing shell and avoiding an unproven CSS floor increase. Carries source-maintenance and styling responsibilities. |
| Tailwind 3.4 as compatibility shortcut | Official upgrade docs mention it for older browsers, but no maintenance commitment was verified. Avoid making an older major the long-term policy without evidence. |
| Native SwiftUI rewrite or Electron/Tauri migration | Broadens platform, packaging and bridge work without evidence that the current shell is a blocker. Out of this decision. |
| Next.js/server-rendered or AI-service architecture | No identified requirement; introduces runtime services unrelated to keyboard configuration. |

React and Radix are not proof of accessibility, low latency or compatibility. The choice is accepted only through the stated gates. Source-owned components require deliberate upstream comparison; dependency-update bots cannot maintain copied code automatically.

Revisit this ADR if native tests demonstrate an unresolvable engine constraint, a user-approved engine floor changes, or the first slice shows that the added build/dependency cost exceeds its benefit. Keep that evidence with the decision.

## Evidence

See [UI maintenance research](../research/2026-12-05-ui-maintenance.md) and [fetch evidence](../research/evidence.json), especially the live shadcn architecture/helper docs, Linear Method and redesign articles, WAI patterns, Apple WKWebView documentation, Tailwind compatibility guide and Vite build documentation.
