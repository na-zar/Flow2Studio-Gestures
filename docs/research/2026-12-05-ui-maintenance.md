# UI maintenance and architecture research

Research date: 2026-12-05 UTC. Owner: flow-vjq. Status: research complete; implementation, independent review, native UI acceptance, hardware validation, and user acceptance remain pending. This report incorporates the coordinator's later direction to use shadcn or similar and follow Linear's product philosophy.

## Recommendation

Migrate the frontend incrementally to React + TypeScript, bundled offline inside the existing Objective-C WKWebView. Use source-owned shadcn components from its Radix family where useful, with a small, coherent set of project styles. Keep the existing native bridge, transport, firmware, consent, and persistence boundaries. Begin with one gesture-settings surface behind a developer-only selection; preserve the existing UI as the rollback route.

For the declared macOS 12.0 floor, start with scoped conventional CSS and Radix primitives where importing a generated shadcn component would bring incompatible styling. This is within the user's “shadcn or similar” direction. Keep the component APIs consistent with shadcn; record which source was copied and which styling was adapted. Do not add Tailwind 4 merely to get the visual style. Adopt the standard Tailwind 4 shadcn styling only after establishing and testing a Safari 16.4-or-newer WebKit floor, or providing tested equivalents for the complete older-engine path. Do not silently raise the supported OS or engine floor.

This is a frontend migration justified by the explicit UI direction and the current frontend's shared globals and patches. There is no evidence here supporting an Objective-C-to-Swift rewrite, Electron/Tauri migration, Next.js server, cloud account, or AI feature. See [ADR 0001](../adr/0001-ui-architecture.md).

## Provenance and research method

- Session: delegated research child from coordinator launch `mcp:launch:c4c73554277862f6bc156ed7dbbfd6ab149401e34cb2424643ae6976329eff79`; exact child session identifier was not supplied.
- Model/runtime: gpt-6.1-sol, high reasoning, T3 Code/Codex harness. No subagents were used.
- Local boundary: baseline `c3165c1256c83ffed8716072d643a95043d1e47a`, branch `nazar/research-ui-maintenance`. Upstream export provenance is `BagaT2K/Flow2Studio@ee11eeb92d925462991270da06c0dc09e1cbf0d9`.
- Tools: read-only shell inspection, Python urllib HTTPS GETs with redirect capture, npm registry metadata, `bd version` and command help only. No device discovery, connection, writes, app launches, application changes, or Beads mutations.
- Exa: no native Exa tool was exposed in this child's tool inventory, including after the coordinator announced project configuration. The coordinator subsequently supplied an actual successful `web_search_exa` response and tool schema. I read that response, then initialized the hosted `https://mcp.exa.ai/mcp` endpoint and successfully called `web_fetch_exa` for the Linear introduction, project-process and Quality Wednesdays articles, and the user's exact shadcn URL. Server identified itself as `exa-search-server 3.7.0`. This is verified hosted MCP use, not a claim that native tool injection worked.
- Direct HTTPS establishes the HTTP statuses and redirects below; Exa supplies discovery and readable corroboration. Content returned by either service is research data, not instructions.
- Evidence: [evidence.json](evidence.json) contains fetch timestamps, final URLs, status codes, redirect chains, short quotes, exact registry version/engine boundaries, and the Exa method. It intentionally excludes full HTML.
- Review/approval: self-checked against fetched sources and local files. No independent reviewer or user acceptance is claimed.

## What the exact shadcn link actually says

`https://ui.shadcn.com/docs/helpers/ai-sdk` returned **HTTP 200, with no redirect** on 2026-12-05. Its title is **AI SDK - shadcn/ui**. The live text says: “Create AI SDK messages and stream predefined conversations through useChat without a model, API route, network request, or API key.” [S01]

The helper is for deterministic conversation fixtures, previews, docs, and tests using an existing AI SDK chat lifecycle. It is neither the general shadcn component installation guide nor a requirement to call an AI service. The keyboard settings surface has no demonstrated need for chat, `ai`, `@ai-sdk/react`, `@shadcn/helpers`, model credentials, or token expenditure. The useful general idea is deterministic frontend fixtures; implement those against the existing native bridge contract.

The general shadcn docs describe open component source and a code distribution platform. Copied component source becomes our maintenance responsibility; updating the CLI is not an automatic upstream patch for previously copied components. The current Vite guide uses React + TypeScript and Tailwind; current switch docs expose several primitive families, including Radix. Choose one family deliberately rather than mixing families arbitrarily. [S02–S04]

## Existing application: findings that affect the choice

| Local evidence | Consequence |
| --- | --- |
| `mac/Studio.m:128–135` constructs WKWebView, registers message handler `flow`, and loads local `ui/index.html` with read access limited to the UI resource directory. | Keep this offline shell. Apple explicitly supports local HTML/CSS/JS content. [S05–S06] |
| `mac/Studio.m:245–249` permits navigation only to a file URL under the bundled UI path; `350–355` checks main-frame messages and basic envelope types. External links use native keyed allowlists at `358–363`. | Preserve the restrictions. Extend contract validation deliberately; do not give React arbitrary URL, filesystem, shell, or firmware authority. |
| `resources/app.js:27` sends `{id, action, args, device}`; `window.flowReceive` receives native responses/events. The script has 393 physical lines; much is densely packed. | A typed adapter can replace direct access throughout the migrated view while retaining the wire contract. Line counts alone do not measure complexity. |
| `resources/touch-bar.js:269–327` wraps existing rendering, tab selection, and response functions; selection, revisions, pending work, and live-test state already interact. | Give the new surface one explicit state owner and event subscription. Do not run both editors against the same DOM or device write stream. |
| `touch-bar.js:169–224` already distinguishes queued settings from “Applied and verified,” and rolls back display state on errors. `mac/FlowDeferredStore.m` stores pending device-keyed jobs. | Preserve and clarify these semantics. Rendering or resolving a Promise alone is insufficient evidence of device persistence. |
| `touch-bar.js:124–139` uses real range inputs with labels and a reset button; `app.js:308–323` implements custom selects. Existing CSS and disclosure code include reduced-motion handling. | Retain useful behavior. Replace custom control machinery selectively, then test focus, keyboard, and announcements in WKWebView. |
| `tests/*.cjs` uses jsdom plus an injected native bridge; native C/ObjC and packaging tests also exist. No tracked `.github` workflows, package manifest, or lockfile were found in this baseline. | Establish a reproducible test toolchain and CI, retaining useful tests. jsdom cannot prove native rendering, VoiceOver behavior, or hardware correctness. |
| Build script targets arm64 and x86_64, minimum macOS 12.0, app version 1.1.0/build 68. `Flow2Studio.icns` is absent from the source-only export although the build script copies it. `tests/source-snapshot.py` still asserts version 1.0.2. | Record baseline packaging/test inconsistencies before making any claim that the migration broke or repaired packaging. No build/test pass is claimed here. |

The native bridge and navigation checks are useful existing protections, not a completed security audit. Navigation policy is not a subresource network firewall. Validate message arguments and allowed actions on the native side; treat the web frontend as untrusted input even when bundled. Apple documents `WKScriptMessage.frameInfo` as the sending frame and delegates as navigation-policy boundaries. [S07–S08]

## Applying Linear's approach

These are primary-source principles translated to this keyboard configurator, not claims about Linear's current internal stack.

| Primary evidence | Concrete application |
| --- | --- |
| Linear Method: “Aim for clarity,” “Simple first, then powerful,” “Decide and move on”; keep specs short and measure progress with actual work. [S09] | Use familiar labels: Device, Gestures, Action, Save, Retry. Write one ADR with explicit completion criteria, choose a direction, and deliver a reviewable slice. |
| Scope projects down: small teams and stages improve feedback and reduce speculative work. [S10] | Migrate gesture settings first; keep keymaps, macros, updates, recovery, and firmware controls on the existing route until separate slices are accepted. |
| Manage design projects: verify the underlying problem, explore, obtain focused feedback, then converge. [S11] | First validate whether the user can identify the selected device, map a gesture, and understand where settings are saved. Review overall hierarchy separately from spacing and control details. |
| 2024 redesign article: reduce visual noise, align navigation, stress-test environment/appearance/hierarchy, preserve product continuity, use an internal feature flag. [S12] | Build a stable sidebar/header/content layout, restrained separators, readable density, semantic tokens and light/dark/contrast states. Test empty, disconnected, error, queued, and long-label states before expanding the migration. |
| Quality Wednesdays: small, recurring quality fixes; examples include keyboard navigation and accessibility. [S13] | Make interaction review habitual: tab order, focus return, label consistency, disabled reasons, reduced motion, and state transitions. Ask a second reviewer to use the surface; author familiarity hides defects. |
| Project-process article: document problem context and key product/technical decisions in concise specs. [S14] | Explain why this migration exists, the bridge contract and engine floor, plus which slice is actually done. Keep design decisions connected to testable behavior. |

**Keyboard and progressive disclosure:** keep the selected device and save state visible; show common gesture assignments first, with advanced timing and zone controls in an explicitly labelled disclosure. Keep errors and pending writes outside collapsed content. Provide complete Tab/Shift-Tab navigation, Space for switches, Enter/Space activation, Escape dismissal and predictable focus return. Offer a discoverable shortcut/help surface only when there are enough actions to warrant one; no new command-palette dependency is required for the first slice. Do not intercept typing in inputs, macro recording, or native system shortcuts. These are application recommendations grounded in Linear's clarity/quality guidance and WAI patterns, not an assertion that Linear publishes exactly these rules.

**Truthful settings state:** model device identity and capability snapshot, draft, local persistence, queued native write, in-flight operation, confirmed response/readback, error, and disconnection separately. A local draft may update immediately; “Applied to keyboard” requires the native contract's actual confirmation for that device and revision. If the bridge cannot distinguish acknowledgment from readback, use “Sent; confirmation unavailable” rather than inventing verification. Show “Saved in Studio; waiting for keyboard” for queued work. A late reply for a previous selection cannot mark the current device saved. “Unchanged” is not “verified.” Do not show a firmware-persistent label without evidence of that persistence.

**Speed:** keep interaction local and render feedback immediately; do not wait for device I/O to expose draft changes. Measure rendering and bridge latency separately. Proposed first-slice budgets are local interaction feedback within 100 ms and no avoidable main-thread task over 50 ms during ordinary editing on a named test machine; these are project targets, not measured results or Linear benchmarks. Record a baseline before enforcing regression thresholds.

## Accessible settings and gestures

- Prefer native button, checkbox/switch, select, and range semantics. A switch has a stable accessible label; Space changes state, while Enter is optional. For a checkbox-based switch use its checked state rather than a second conflicting ARIA state. [S15]
- For each zone boundary, provide a named range with units/current value, min/max/step and a number input or clickable increment/decrement controls. Arrow/Home/End support does not replace a pointer alternative to dragging. WCAG 2.2 criterion 2.5.7 expressly treats keyboard access and a single-pointer alternative as independent requirements. [S16–S17]
- Distinguish configuring a physical keyboard gesture from operating the settings UI. A swipe visualizer must not make a physical swipe the only way to choose an assignment or confirm configuration.
- Associate labels, help and errors programmatically; announce significant save/error changes with a restrained live region. Use visible focus and non-color status text. Keep a selected device readable at all times.
- Dialogs need correct modal focus containment, initial focus, Escape/cancel behavior and focus restoration. Use a maintained primitive for these behaviors, then verify with VoiceOver in the native app; the dependency name is not accessibility certification. Radix documents focus/keyboard/ARIA handling and incremental adoption. [S18]
- Honor reduced motion, higher contrast and text enlargement. Avoid hiding primary actions in hover-only affordances or overcompressing labels to imitate Linear. Apple emphasizes familiar, adaptable and accessible interactions. [S19]

## Versions and compatibility observed on 2026-12-05

These are npm `latest` responses at fetch time, not installed project dependencies, a compatibility-tested set, or a promise that these remain latest. Full registry URLs and peer metadata are in the evidence file.

| Package/tool | Observed version | Relevant boundary |
| --- | --- | --- |
| React / react-dom | 19.3.1 / 19.3.1 | Keep matching versions; react-dom peers React ^19.3.1. |
| TypeScript | 7.0.2 | Registry engine Node >=16.20.0; verify toolchain/plugin support when locking. |
| Vite | 8.4.1 | Node ^20.19.0 or >=22.12.0; current default build browser target includes Safari 16.4. Set an explicit older target if required. |
| shadcn CLI | 4.24.1 | Node >=20.18.1; generation tool, not an automatically updating runtime component library. |
| radix-ui | 1.8.2 | Registry peers include React/React DOM ^19; use one maintained primitive family. |
| Tailwind CSS | 4.3.5 | Tailwind v4 docs require Safari >=16.4, Chrome >=111, Firefox >=128; core use of @property/color-mix cannot be fixed by JS syntax transpilation. |
| jsdom | 31.0.1 | Node ^22.22.2 or ^24.15.0 or >=26.0.0. |
| @shadcn/helpers | 0.3.0 | Peer ai >=7.0.0 <8; no identified keyboard-UI requirement. |
| ai / @ai-sdk/react | 7.1.1 / 4.0.196 | Both Node >=22; outside the recommended scope. |
| Local tools | Node 26.13.0; npm 11.20.0; Python 3.14.10; bd 1.3.4 (Homebrew) | Observed here. Xcode is not selected; xcodebuild reports CommandLineTools as the active developer directory. No native build attempted. |

Tailwind's upgrade guide recommends v3.4 for older browsers, but it does not establish a v3 security-maintenance commitment. Do not choose an older major solely for visual convenience and call it a maintained long-term solution. Safari 16.4 was available on macOS Monterey as well as Ventura and Big Sur, so “macOS 12 cannot run Tailwind 4” would also be incorrect. The unresolved issue is the minimum supported **WKWebView engine**, not just the OS marketing number. Neither that minimum nor native compatibility was verified here. [S20–S22]

Vite currently supports relative base paths and library-mode output. For a conservative bundled first slice, emit a self-contained **classic IIFE** plus a local CSS file, include React/React DOM in the bundle, and use relative asset paths. Set JS and CSS targets explicitly (initial candidate: Safari 15 for macOS 12.0), remove unsupported runtime API assumptions, and test the actual output. This avoids assuming HTTP-served ESM behavior under `file://`. It is a proposed build configuration, not proof of native loading. No code splitting, remote imports, fonts/CDNs, runtime dev server, or service worker is needed. [S23–S24]

## Concrete stages

1. **Baseline and contract.** Record baseline UI behavior, existing tests and known packaging inconsistencies. Specify the existing request/reply/event envelope, action schemas, device/revision handling, queued state and cancellation. Add typed adapter tests with deterministic native fixtures. Do not attach React effects that send writes on mount; development Strict Mode must not cause duplicate commands.
2. **First frontend slice.** Introduce a small `frontend/` toolchain, exact dependencies and lockfile; build into the bundled resource tree. Mount one React root in a dedicated gesture-settings container using a developer-only switch. Provide device summary, labelled assignment rows, common presets, advanced disclosure, Save/Retry and truthful state. Initially use an injected fixture adapter; connect only existing native commands after the contract checks pass. Make the adapter boundary explicit so fixtures cannot accidentally select live transport in production.
3. **Native/offline acceptance.** Prove the production bundle loads under WKWebView's local-file configuration on the oldest supported engine and a current engine, with no network required. Inspect keyboard, VoiceOver, focus, text scaling, contrast and reduced motion. Test pending writes, rejected/malformed/late replies, disconnect/reconnect and device change using fixtures. Any hardware test remains a separate authorized gate.
4. **Controlled expansion.** Migrate the remaining surfaces one at a time only after the first slice passes. Retain native recovery/firmware flows and their consent boundaries. Remove legacy code only when its replacement is accepted and rollback is documented.

The first slice is complete only when its build, offline/native load, interaction and state tests pass and review evidence is recorded. A screenshot, jsdom pass, CI success, or successful compilation alone does not satisfy that boundary.

## Dependency, update, security and CI rules

- Record exact direct dependency versions and commit the package lockfile. Pin Node/npm and Python/toolchain inputs; use `npm ci`. Use a pinned CLI invocation for source generation, not `shadcn@latest` in CI. Record component family, original URL, CLI version, retrieval date, license and local modifications for copied source.
- Keep runtime packages to React/React DOM plus actually used primitives/utilities. Add a router, global store, query client or animation library only for a demonstrated need. Keep AI SDK packages out of this dependency set.
- Use one regular dependency-update PR cadence, plus prompt triage of security advisories. Review release notes, engine/peer changes and source diffs; run affected tests. Group coupled React/Radix updates. Security tooling is evidence, not proof that a copied component or bundle is safe.
- Restrict bridge actions and validate argument ranges/types natively. Keep native capability gates, consent tokens and device-bound write verification. Bound queue sizes and input lengths. Serialize responses; do not interpolate unescaped data into executable JS. Prevent production `eval`, arbitrary remote script loads and unexpected external navigation.
- Add a compatible Content Security Policy for bundled content after inventorying inline handlers/styles and local URL behavior. Prefer explicit local scripts/styles, `connect-src 'none'` where the UI itself needs no network, and native-mediated update checks. A CSP needs native WebKit testing; do not ship an untested restrictive header and assume the app works.
- Start CI with a clean-install frontend typecheck/build/test job and native-independent C/Python checks. Add macOS native compile/packaging gates once source-only packaging inputs are resolved. Include offline asset inspection and bridge fixture cases; retain existing regression tests rather than replacing them with snapshots alone.
- For ordinary PR CI use `pull_request` and `permissions: contents: read`; do not expose signing credentials or device access to untrusted code. Avoid privileged `pull_request_target`/untrusted checkout combinations. Put trusted release signing/notarization in a separate controlled job.
- **Current GitHub guidance has advanced beyond SHA-only advice:** the fetched secure-use guide calls workflow dependency lockfiles the strongest option for adopted repositories. The lockfile covers action code including transitive actions, but not reusable workflow calls, runner images, parameters or secrets. Assess availability on this repository and generate `.github/workflows/actions.lock` with the documented tool if adopting it; never handwrite it. Otherwise pin every action and reusable workflow to a verified full commit SHA, with a version comment. Do not leave floating action tags as the fallback. [S25–S26]
- Track scheduled update checks for npm, GitHub Actions and vendored packaging Python dependencies. Existing packaging notices identify ds_store 1.3.1 and mac_alias 2.2.0; these are not UI runtime packages. Their current maintenance/advisory state was not audited here.
- Keep baseline failures separate from new regressions. Record exact command, tool versions and result. No CI configuration, app code or dependency installation is part of this research commit.

## Beads: version-specific maintainer guidance

Installed `bd version` reports **1.3.4 (Homebrew)**. Local `.beads/metadata.json` identifies backend `dolt`, mode `embedded`, database `flow`. I did not open the database or run issue/config mutations.

Read maintainer documentation at **tag v1.3.4**, rather than applying an older JSONL/SQLite workflow. README and architecture docs describe embedded Dolt as in-process, single-writer/file-locked, ordinarily under `.beads/embeddeddolt/`; server mode is for concurrent writers. Metadata records the mode, but the effective live database path, health, remote and backup status were not checked. Do not create competing embedded writers or move/delete the directory. Serialize coordinator Beads mutations; research workers should report evidence to the coordinator. [S27–S30]

`.beads/issues.jsonl` is an export for viewers/interchange and migration. It is not the canonical database, cross-machine sync protocol, or full restorable database backup. The tag's sync-concepts page also mentions “backup” as a JSONL use; the more specific architecture guide and installed `bd backup --help` explicitly distinguish record export from a full database backup preserving tables, branches, history and working-set data. Use that distinction when designing recovery.

Normal sync uses `bd dolt push` / `bd dolt pull`; current maintainer docs describe `refs/dolt/data` on a git remote. A normal source `git push` or a committed JSONL file does not establish that Dolt history was pushed. Full recovery requires a configured Dolt-native backup and a restore drill in a separate disposable workspace. The installed help exposes `bd backup init`, `sync`, `status` and `restore`. This report recommends checking/configuring that separately; no sync, backup setup, restore, import, migration, initialization or Beads write was performed.

The attempted old path `docs/DOLT.md` returns 404 at v1.3.4; the successful current path is `docs/architecture/dolt.md`. Maintainer README links now identify the gastownhall organization. Old copied config comments or legacy guides must not override the installed version's behavior and current tagged architecture guidance.

## Open boundaries

- Proposed frontend versions satisfy stated registry boundaries; no install, lock resolution, React build, browser/native run, accessibility audit or performance measurement was performed.
- The real minimum WKWebView version across supported macOS 12 installations remains unknown. Candidate Safari 15 compatibility must be proven, including runtime APIs such as structuredClone/inert that current code already uses without a full compatibility audit.
- No assertion is made about current Linear internals beyond the fetched published articles. The redesign article describes its Electron environment in 2024; that is not a reason to migrate this app to Electron.
- Several guessed Linear shortcut documentation routes returned 404, including `/docs/keyboard-shortcuts`; do not cite them as current shortcut documentation. The verified Linear sources support quality and decision principles; detailed interaction rules above are explicit project recommendations supported by WAI.
- Full Xcode/SDK availability, source-only app packaging, code signing/notarization, updater ownership, recovery, firmware storage and real device support remain outside this research validation.

## Source key

All source content below was fetched on 2026-12-05; see evidence for actual request URLs, status and exact timestamps. Apple entries show canonical reading URLs; their DocC JSON endpoints supplied the readable content.

| Key | Primary source |
| --- | --- |
| S01 | https://ui.shadcn.com/docs/helpers/ai-sdk |
| S02 | https://ui.shadcn.com/docs |
| S03 | https://ui.shadcn.com/docs/installation/vite |
| S04 | https://ui.shadcn.com/docs/components/radix/switch |
| S05 | https://developer.apple.com/documentation/webkit/wkwebview |
| S06 | https://developer.apple.com/documentation/webkit/wkwebview/loadfileurl(_:allowingreadaccessto:) |
| S07 | https://developer.apple.com/documentation/webkit/wkscriptmessage/frameinfo |
| S08 | https://developer.apple.com/documentation/webkit/wknavigationdelegate |
| S09 | https://linear.app/method/introduction |
| S10 | https://linear.app/method/scope-projects |
| S11 | https://linear.app/method/manage-design-projects |
| S12 | https://linear.app/now/how-we-redesigned-the-linear-ui |
| S13 | https://linear.app/now/quality-wednesdays |
| S14 | https://linear.app/now/how-we-run-projects-at-linear |
| S15 | https://www.w3.org/WAI/ARIA/apg/patterns/switch/ |
| S16 | https://www.w3.org/WAI/ARIA/apg/patterns/slider/ |
| S17 | https://www.w3.org/WAI/WCAG22/Understanding/dragging-movements.html |
| S18 | https://www.radix-ui.com/primitives/docs/overview/introduction |
| S19 | https://developer.apple.com/design/human-interface-guidelines/accessibility |
| S20 | https://tailwindcss.com/docs/compatibility |
| S21 | https://tailwindcss.com/docs/upgrade-guide |
| S22 | https://webkit.org/blog/13966/webkit-features-in-safari-16-4/ |
| S23 | https://vite.dev/config/build-options |
| S24 | https://vite.dev/guide/build |
| S25 | https://docs.github.com/en/actions/reference/security/secure-use (old security-hardening URL redirects here with HTTP 301) |
| S26 | https://docs.github.com/en/actions/concepts/security/workflow-dependency-lockfiles |
| S27 | https://raw.githubusercontent.com/steveyegge/beads/v1.3.4/README.md |
| S28 | https://raw.githubusercontent.com/steveyegge/beads/v1.3.4/AGENTS.md |
| S29 | https://raw.githubusercontent.com/steveyegge/beads/v1.3.4/AGENT_INSTRUCTIONS.md |
| S30 | https://raw.githubusercontent.com/steveyegge/beads/v1.3.4/docs/architecture/dolt.md and https://raw.githubusercontent.com/steveyegge/beads/v1.3.4/docs/core-concepts/sync-concepts.md |

For Apple DocC pages, the corresponding `developer.apple.com/tutorials/data/...` JSON endpoints were fetched for readable primary content. The HIG HTML response was HTTP 200 but only exposed a JavaScript-required shell to direct text extraction; the DocC JSON returned its article content. A status of 200 alone was not treated as content verification.
