# Source-only distribution boundary

This independent Flow2Studio Gestures repository starts from an attributed
source export at BagaT2K/Flow2Studio revision
`ee11eeb92d925462991270da06c0dc09e1cbf0d9`. It has no upstream Git ancestry.
The original MIT `LICENSE` and BagaT2K copyright remain unchanged. Included
`ds_store` and `mac_alias` source retains both full MIT notices. See
`THIRD-PARTY-NOTICES.txt` and `docs/upstream-export.json`.

## Reviewed inputs

`scripts/distribution-files.json` is the exact, sorted source file allowlist.
Its `ui` and `legal` entries explicitly map app resources. Adding a file to the
working tree does not authorize distribution: the check fails on unreviewed
files/directories and on symlinks. Review a new file's purpose and provenance,
then update the inventory deliberately. No globs or automatic inventory refresh
belong in the packaging path. Git/Beads/Dolt state, build output, dependency
installations, research cache and Python caches are local state and never
archive inputs. The packaging code never reads Beads contents.

No firmware images (`.bin`, `.hex`, `.uf2`, `.dfu`), OEM patch/overlay JSON,
upstream artwork, icons or support/donation assets are allowed. The retained
firmware C/header/linker source is development material, not a flashable image
or a verified independent firmware implementation. Do not add firmware bytes
under another filename. The UI's original source-drawn controls remain MIT
source; excluded bitmap assets are neither copied nor referenced in HTML.

The source ZIP contains only the exact allowlist plus generated
`source-manifest.json`, recording byte lengths and SHA-256 hashes. It includes
code, tests, documentation and all component notices, with no Git metadata.
A manifest is an inventory, not proof of reproducibility or a signature.

The app contains only its compiled executable, generated Info.plist,
code-signature record, explicitly listed UI/legal files and source inventory.
It has no firmware directory or icon. Its identifier is
`io.github.na-zar.Flow2StudioGestures`. `resources/update-config.json` has an
empty repository, disabling automatic upstream update lookup until a project
remote is established and reviewed. The version inherited from the exported
source remains 1.1.0; the identifier distinguishes the derivative.

## Firmware actions are unavailable

`mac/FlowFirmware.m` intentionally contains no USB/DFU/transport, firmware
catalog reader, or backup reader. Prepare, factory restore, backup restore,
OEM upgrade and OEM rollback always return an error, for every mode, before
any I/O or progress callback. Studio rejects these actions before device
enumeration or a file chooser. `preparationStatus` returns `sourceOnly: true`,
`firmwareActionsAvailable: false`, all operation capabilities false, and an
explanation. No setting or environment variable enables flashing.

Configuration of devices that already have compatible firmware remains on
the existing configuration path. That compatibility and configuration behavior
still require independent testing; passing distribution checks is not hardware
acceptance. Firmware work needs a separate explicit authorization and review.

## Local verification

Run `bash scripts/check.sh`. The bounded runner uses Python's standard library
and a C compiler, with one-minute limits per unit check. On macOS it also runs
selected Foundation/AppKit logic tests, compiles every retained native suite,
and builds a universal arm64/x86_64 app
with a five-minute limit. `--portable` skips those macOS gates explicitly.
It does not launch the application, access a keyboard, build firmware, download
dependencies or send anything to a remote.

`bash scripts/build-app.sh` stages a fresh app, creates the source ZIP,
codesigns it (ad hoc by default), verifies the signature and inspects both the
staged and final app/ZIP against the inventory and source hashes. Inspect an
existing output with:

```
python3 scripts/verify-distribution.py . --app dist/Flow2Studio.app --archive dist/Flow2Studio-1.1.0-source.zip
```

Negative tests inject extra firmware, patches, artwork, files and symlinks into
ZIP/app fixtures and reject them. Native denial tests link only Foundation and
supply inputs that throw on access. Those prove a software boundary, not USB or
keyboard behavior. The test app shape fixture is not a valid signed executable;
the actual build separately verifies its Mach-O bundle and signature.

Upstream `package.py` and `source-snapshot.py` assumed omitted binaries and stale
1.0.2 metadata; they are replaced by source-only tests. Upstream
`models-v14.c`/`firmware-migration.c` need excluded firmware images and are not
run. The unchanged upstream `control-release.c` rejects release 0.10, which
the current `FlowControl.h` accepts (assertion at line 15). The unchanged
`localization-catalog.py` fails on baseline HTML text “Зона 1” absent from the
localization catalog. Both failures were observed and are reported as stale
exclusions, without claiming release compatibility or localization completeness.
Browser suites and GUI/bundle-specific native runtime suites are not accepted
by this bounded runner; all retained native suites must still compile on macOS. The runner prints every excluded category and fails on
failures in applicable checks. No claim of all upstream tests passing, UI
acceptance, firmware validation, notarization or hardware validation follows.

`build-dmg.sh` is optional packaging and is outside the default acceptance gate.
It must never copy omitted artwork or open an application automatically. A
locally signed build is not a reviewed public release. No push or publication
is part of these checks.
