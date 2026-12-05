# Flow2Studio Gestures

Independent source-only derivative of [BagaT2K/Flow2Studio](https://github.com/BagaT2K/Flow2Studio/tree/ee11eeb92d925462991270da06c0dc09e1cbf0d9), developing onboard touch gestures and a clearer local configuration interface for standard Lofree Flow 2 keyboards.

**Development stage:** the portable gesture engine and independent configuration core are implemented and host-tested. They are not integrated into keyboard firmware. No custom gesture firmware has been installed or accepted on hardware. A Linear-inspired React/shadcn-family editor is available as a separate [offline preview](frontend/README.md); the legacy native application remains the current app build.

The intended gestures are tap, long press, and double tap to arm an alternate swipe. The user chose [fully independent mappings](docs/adr/0003-independent-mappings.md) for every profile, zone and physical Fn context, preserving all three profiles. The current 84-key reservation has 72 protected settings bytes. Expanded persistence is being investigated; independent onboard saves are not yet available. [ADR 0002](docs/adr/0002-gesture-storage.md) retains earlier capacity evidence and the rejected Fn-sharing proposal.

## Build and verify

On macOS with Apple Command Line Tools, Python 3, Node.js, and a C compiler:

```sh
bash scripts/check.sh
```

This runs applicable C/Python/native checks and builds a universal arm64/x86_64 application in `dist/Flow2Studio.app`. On another platform, `bash scripts/check.sh --portable` runs the portable subset. The app is signed ad hoc by default; Developer ID signing and notarization are not established.

For the isolated frontend, use the pinned Node/npm versions in `frontend/`,
then run `npm ci --ignore-scripts` and `npm run check` from that directory.
The output is `dist/frontend/index.html` with local JavaScript, CSS and notices.
It is an in-memory fixture preview with no device access or persistent saves.

The gate reports stale upstream tests and excluded runtime/hardware coverage. Passing it proves neither keyboard compatibility nor physical gesture behavior. The recognizer's [contract and verification](docs/gesture-engine.md) distinguish those boundaries.

## Firmware and distribution

This repository has fresh Git history and is an independent derivative rather than a GitHub network fork. Upstream explicitly leaves redistribution rights for its underlying firmware images unestablished. No OEM/Studio firmware images, copied OEM byte patches, or unverified artwork are distributed here.

Firmware installation and restore are disabled before device/file I/O. The app retains configuration paths for keyboards that already have compatible firmware; their actual behavior still needs hardware acceptance. Flashing requires a separately reviewed image, compatibility evidence, recovery plan, and informed decision.

[Pinned-image persistence research](docs/research/2026-12-05-persistence-84.md)
found that raw EEPROM readback observes a RAM mirror and does not establish
physical durability. Compaction shares a 64 KiB erase domain, and no additional
region is proven safe. The included retry counterexample and conditional
storage models are not power-loss safety evidence.

Explicit source/application inventories and final artifact checks enforce the [distribution policy](docs/distribution.md). Source archives include code, tests, documentation, and retained notices.

## Project approach

[PRODUCT.md](PRODUCT.md) and [DESIGN.md](DESIGN.md) define the current scope. [Live primary-source research](docs/research/2026-12-05-ui-maintenance.md) informs [ADR 0001](docs/adr/0001-ui-architecture.md): incrementally bundle React/TypeScript and source-owned shadcn/Radix components inside the existing offline WKWebView, preserving the Objective-C hardware bridge.

Beads tracks tasks and dependencies; [the delivery plan](docs/project-plan.md) and [task map](docs/beads-map.json) explain the stages. The embedded Dolt database is authoritative, with [tested remote task recovery](docs/tracking.md). Committed JSONL is an interchange snapshot, not a complete database backup. Pinned Impeccable design guidance is used locally in a documented [restricted mode](docs/tooling/impeccable.json); its full runtime is not bundled.

## License

Original project source and this derivative's changes use the [MIT License](LICENSE), retaining Copyright (c) 2026 BagaT2K. Included packaging dependencies retain their own MIT notices; see [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt). The project license does not grant rights to excluded OEM firmware or third-party trademarks.
