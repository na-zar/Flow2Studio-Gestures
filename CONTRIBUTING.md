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
`frontend`, `portable`, and `macos` CI checks and resolved review conversations.

Biome (frontend), Ruff (Python), and clang-format (C/Objective-C) quality checks
are planned. **The concrete commands, versions, and file scope are pending
coordinator integration.** Follow the committed configuration and CI once they
land; no additional quality command is prescribed here yet.

## Review and reports

Use an issue form for a reproducible bug or a focused enhancement. Give exact
model, connection, and versions when relevant; unknown firmware is acceptable.
Never extract or flash firmware merely to complete a report.

Open a pull request against `main` and include the check results. The repository
uses squash merges and preserves branches. `@na-zar` owns review; the solo
maintainer can merge without a separate approval once the required checks and
conversation rules pass. [Repository setup](docs/repository-setup.md) records
the configured rules and the Projects board limitation.
