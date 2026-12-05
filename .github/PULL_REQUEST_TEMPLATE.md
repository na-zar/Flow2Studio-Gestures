## Change

Beads task: `flow-…`

What problem does this solve, and what behavior changes?

## Verification

List the commands run and their results. Identify skipped checks and remaining
native, browser, or physical verification separately. Host tests and fixture
saves do not prove keyboard support or durable onboard saves.

## Before review

- [ ] Retained MIT attribution and dependency notices; no OEM/backup firmware, copied OEM patch bytes, unverified artwork, or private user data.
- [ ] Added or changed publishable files were deliberately reviewed in `scripts/distribution-files.json`.
- [ ] Preserved independent mappings for all profiles, zones, and physical Fn contexts where relevant; unsupported saves remain unavailable.
- [ ] Documented limitations. Firmware installation requires a separate informed decision about a concrete image and recovery plan.
