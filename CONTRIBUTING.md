# Contributing

Start with [PRODUCT.md](PRODUCT.md), [AGENTS.md](AGENTS.md), and the
[current scope](README.md). Keep each pull request focused and explain the
problem, changed behavior, verification, and remaining limitations.

## Source and behavior boundaries

This is an independent source-only MIT derivative of Flow2Studio. Preserve the
original copyright and retained dependency notices. Do not contribute OEM or
backup firmware, copied OEM patch bytes, unverified artwork, private settings,
credentials, or personal data. See the [distribution policy](docs/distribution.md).
Every publishable new file needs deliberate review and registration in
`scripts/distribution-files.json`; do not replace the inventory with recursion.

Keep all three profiles and all 72 independent assignments across zones and
physical Fn contexts. Long press and alternate swipes must not alias the
opposite Fn bank. Read the [mapping contract](docs/independent-mapping-contract.md)
before changing that representation.

The frontend is an in-memory offline preview. Host simulations, compilation,
and USB version strings establish neither hardware compatibility nor durable
onboard saves. Tests must not launch apps or access keyboards. Firmware install
and restore remain unavailable. A concrete firmware image, compatibility
evidence, backup and recovery plan need a separate informed decision before
flashing work can proceed.

## Verify a change

Use the pinned Node/npm versions in `frontend/`. Run the applicable commands:

```sh
# Root gate on macOS: portable checks, selected native checks, and app build.
bash scripts/check.sh

# Portable subset on Linux or macOS; explicitly skips native checks and build.
bash scripts/check.sh --portable

# Separate frontend gate, from frontend/.
cd frontend
npm ci --ignore-scripts
npm run check
```

These gates do not launch the app or validate physical gestures. Report excluded
and stale tests as described in the distribution policy. Main requires the
`frontend`, `portable`, `macos`, and `quality` CI checks and resolved review conversations.

## Fast formatting and linting

Install uv 0.13.9, then use the locked local tools:

```sh
uv sync --frozen --only-dev
npm ci --prefix frontend --ignore-scripts
uv run --frozen python scripts/quality.py check
uv run --frozen python scripts/quality.py fix
```

Biome 2.6.10 checks and formats the frontend; Ruff 0.17.6 formats and lints
maintained Python; clang-format 23.1.5 formats maintained C. The Python/C scope
is explicit in `scripts/quality-files.json`. Vendor, generated, and inherited
native source are excluded from this initial formatting pass. Editor defaults
live in `.editorconfig`. No global hooks or tools are installed.

Frontend-only commands are `npm --prefix frontend run quality` and
`npm --prefix frontend run quality:fix`. The frontend gate includes quality;
the separate CI `quality` job enforces the Python/C scope. Root tests do not
install development tools or silently run formatters.

Biome exceptions are deliberately scoped: `model.ts` retains
`hasOwnProperty.call` for Safari 15 compatibility; the stylesheet uses an
intentional theme/component/state cascade; test fixtures may use non-null
assertions. Reduced-motion overrides retain `!important`. A documented hook
exception resets validation on context changes. Hook and accessibility checks
remain enabled elsewhere.

## Review and reports

Use Beads for tasks, dependencies and reports; do not create a parallel GitHub
Issues or Projects backlog. Reference the relevant Beads ID in each PR. Give exact
model, connection, and versions when relevant; unknown firmware is acceptable.
Never extract or flash firmware merely to complete a report.

Open a pull request against `main` and include the check results. The repository
uses squash merges and preserves branches. `@na-zar` owns review; the solo
maintainer can merge without a separate approval once the required checks and
conversation rules pass. [Repository setup](docs/repository-setup.md) records
the configured rules and the Projects board limitation.
