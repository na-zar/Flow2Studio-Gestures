# Linear application UI pass

Implemented 2026-12-05 for Beads `flow-m69` by the delegated design agent in
T3 Code / Codex (`gpt-6.1-sol`, high reasoning effort). The coordinator supplied
the user's explicit direction to resemble Linear's application UI closely and
to apply the inspected, pinned local Impeccable derivative. This document records
implementation and agent verification; it does not record user acceptance or an
independent review of the integrated commit.

## Primary evidence and direction

Read `PRODUCT.md`, `DESIGN.md`, and the current `frontend/src/App.tsx` and
`frontend/src/styles.css` before editing. Read the project-local modified
Impeccable `SKILL.md`, `reference/operate.md`, and `reference/mode-operate.md`;
read `reference/craft-floor.md` immediately before the UI edit. The installed
reference was read from the coordinator's project-local `.agents/skills` directory,
not invoked as a runtime. No original CLI, hooks, upload service, account access,
font download, or further agents were used.

Opened [Linear's application redesign article](https://linear.app/now/how-we-redesigned-the-linear-ui)
through T3 preview on 2026-12-05. The article itself is dated March 28, 2024; it
is primary public design evidence, not proof of Linear's private app in December
2026. Inspected the enlarged “Introducing the new Linear UI,” “After,” and
“Our new light and dark themes” app screenshots. Read the accompanying explanation
of the inverted L-shaped chrome, aligned sidebar, increased navigation density,
and reduction of visual noise. The application screenshots, rather than the
article's marketing page styling, guided this pass.

Rendered the baseline from this worktree before editing. It had a 96px device
header, a 28px title, 40px controls, broad lavender selection, and repeated
explanatory blocks that pushed gesture rows down the page.

## Implemented UI

- A 216px neutral sidebar, compact original keyboard mark, one real navigation
  link, and a quiet local-preview footer. Other native app sections are described
  under “About this preview”; no inactive links imply implemented screens.
- A 48px breadcrumb header and a separate 56px device toolbar. Fixture identity,
  connection text, and support/freshness information remain visible.
- A fixed system type scale (20px page title, 13px controls/section labels,
  12px secondary text), consistent 32px controls, fine neutral borders, and
  compact aligned settings rows. Measured normal desktop assignment rows: 61px.
- A segmented profile radio group, proportional zone selection, Fn switch, and
  familiar native action/preset selects. The 150-action catalog and all 72
  independent slots remain backed by the existing model and handlers.
- Shorter preview copy retains simulated-save, memory-until-reload, no-device-
  access, no-installation, and no-keyboard-write truth. Advanced explicitly
  advertises its long-press, alternate-swipe, and boundary controls.
- Distinct status copy for saving, queued, error, disconnected, draft, and
  simulated confirmation. Error/retry and queue uncertainty stay outside the
  Advanced disclosure. No actual storage/runtime support is implied.
- Light and dark system themes, theme-aware native form controls, a visible
  Safari 15.0 focus fallback with `:focus-visible` enhancement, radio focus
  treatment, and reduced-motion/forced-color/high-contrast rules. Only switch
  movement and disclosure rotation transition (160ms); no entrance animation.
- At 650px and below the sidebar becomes a compact top navigation and settings
  controls stack. Essential preview/support/save messages remain present.

Only `frontend/src/App.tsx`, `frontend/src/styles.css`, and this report changed.
No adapter/model/fixture, native, firmware, configuration, package/lock, inventory,
Beads, or test edits were needed. No Linear logo, font, icon, or image was added
to the application. The three small line icons are authored SVG geometry.

## Verification

`npm ci --ignore-scripts` restored this isolated worktree's dependencies without
changing the lockfile. `npm run check --prefix frontend` passed:

- TypeScript type checking.
- Production build and offline bundle invariants: a local classic IIFE and CSS,
  with no native/network/storage entry points.
- All 33 existing tests, including preservation of all 72 independent slots,
  complete catalog parity, fixture isolation, asynchronous save scope, boundary
  validation, Fn/profile navigation, and recovery states.

Vite emitted existing Radix `use client` directive warnings; the build completed.
`git diff --check` passed. The coordinator retains responsibility for the root
integration gate, distribution inventory decision for this report, formatting,
and independent review of the exact integrated commit.

Real Chromium rendering and interactions used T3 `preview_*` tools on an isolated
Python loopback static server with OS-assigned port 54174. The supplied parent
preview URL at 4173 returned `ERR_CONNECTION_REFUSED` on the single baseline
attempt; no attempt was made to restart or alter it or its session. Only the
agent's own background tabs were used, with `reuseExistingTab:false`.

Inspected desktop at 1440×1000 CSS pixels in light and dark, narrow at 390×844
in light (top, three-zone/Fn selection, expanded boundaries and all advanced
assignments) and dark (error and queue). Also measured no horizontal document
overflow at 320px and 390px with Advanced open. Screenshot pixel dimensions can
differ from CSS viewport sizes because T3 scales desktop captures and captures
narrow viewports at device scale.

Browser interactions confirmed:

- Radio ArrowRight changed the two-zone selection to the three-zone profile.
- Tab from Zone 3 reached Fn; Space enabled it. The focused Fn switch had a 2px
  theme-colored outline, and selects announced the Fn/zone context correctly.
- Enter collapsed and reopened Advanced while focus remained on its trigger.
- The first Tab exposed the skip link at 16px from the top; Enter focused
  `#gesture-editor`.
- The normal swipe select contained 150 options. Fn Zone 3 long press was
  assigned to key A (ID 68) and retained through failed save, queue, disconnect,
  and reconnect.
- Explicit failure showed “Preview save failed,” the rejected-response reason,
  retained-draft/uncertainty copy, and an enabled “Retry Preview save.”
- Retry with the queued scenario showed the disabled applying state first, then
  “Waiting in Preview” and “No confirmation or verification,” with Save disabled.
- Disconnect showed a retained draft and Reconnect; reconnect restored the
  draft without presenting it as confirmed.
- Unsupported, cached, and empty fixture selections displayed reasons and
  disabled saving. Unsupported also disabled the assignment control.
- A supported fixture's simulated save ended in “Confirmed in Preview · simulated
  response only. No keyboard verification,” with Save disabled afterward.

Computed token contrast checks in the rendered page (text/background ratios):

| Pair | Light | Dark |
| --- | ---: | ---: |
| Secondary text / main surface | 5.79 | 7.10 |
| Secondary text / sidebar | 5.36 | 7.35 |
| Selected zone text / selection surface | 4.70 | 7.55 |
| Error text / main surface | 6.49 | 9.13 |
| Primary button text / button background | 5.33 | 5.10 |

These are selected token checks, not a complete accessibility audit. Confirmed
that the emitted stylesheet contains the reduced-motion override. The preview
tools expose theme emulation but no reduced-motion emulation, so reduced motion,
forced colors, and high contrast were reviewed in CSS rather than claimed as
rendered evidence.

## Private screenshots

PNG evidence is local and ignored under `dist/private/linear-ui-pass/`; it is
not committed, bundled, or a distribution input. Source screenshots contain
Linear's published imagery solely as private review evidence.

- `linear-application-after.png` and `linear-application-themes.png`: enlarged
  primary source app UI and theme examples.
- `baseline-dark.png`: rendered pre-edit worktree.
- `desktop-light.png` and `desktop-dark.png`: final application, with the honest
  simulated-confirmation state visible.
- `narrow-light.png`: three-zone profile with Fn active.
- `narrow-advanced-light.png`: independent long press/alternate assignments,
  boundaries, and provisional timing.
- `narrow-error-dark.png` and `narrow-queued-dark.png`: retained draft/retry and
  unconfirmed queue states.
- `unsupported-dark.png`: unsupported fixture and disabled controls, captured
  after keyboard skip-link navigation (main-region focus ring is visible).

Both agent-owned tabs were closed and the isolated static server was stopped
before handoff. The parent's services/tabs were not altered. These artifacts
remain in this design worktree; integration should retain/copy them separately
if it needs the private PNG evidence.

## Verification boundary

This pass verifies the scoped frontend through Chromium and the existing host
suite. It does not verify Safari 15, WKWebView 15, VoiceOver, native app behavior,
a physical keyboard, firmware recognition/storage, installed gesture support,
or an actual keyboard save. Safari 15 is the CSS compatibility target, not an
executed acceptance result. No hardware, native app, external account login,
push, PR, deployment, or firmware action occurred.

## Coordinator integration, 2026-12-05

The exact integrated stage also applies pinned Biome formatting. Zone selection
now uses a semantic fieldset/legend; stable validity callbacks preserve local
invalid-input handling; test selectors address buttons by type. All 33 frontend
tests, typecheck, production/offline invariants, root portable/native tests and
the universal source-only app build passed locally. The Chromium evidence above
belongs to the delegate commit before these bounded integration changes; it is
not a new browser acceptance claim for the integrated commit.
