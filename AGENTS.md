# Working on Flow2Studio Gestures

Keep updates calm and concise. Prefer small decisions and clear progress.

## Scope and attribution

This is a source-only derivative of BagaT2K/Flow2Studio at
`ee11eeb92d925462991270da06c0dc09e1cbf0d9`. Preserve the MIT copyright and
all retained dependency notices. Do not add OEM firmware, copied OEM patch
bytes, unverified artwork, upstream Git history, or locally produced firmware
to Git or release artifacts.

Firmware installation and restore are deliberately unavailable. Software tests
and USB version strings do not establish hardware compatibility or permission
to flash. A concrete firmware proposal needs a separate informed user decision.

## Work and evidence

Use Beads as the sole tracker for tasks, dependencies, ownership, and evidence.
Do not mirror planning into GitHub Issues or Projects. GitHub is for source,
pull requests, reviews, checks, and repository documentation. Start with `bd ready`
and `docs/beads-map.json`. The embedded Dolt database is the tracker; JSONL is
interchange, not a complete database backup. Do not overwrite a live worker's
claim. Workers own bounded files and commit in separate worktrees. Review the
exact integrated commit independently before calling a stage accepted.

Read PRODUCT.md and DESIGN.md before UI work. Record substantial architecture
choices in docs/adr with dated primary sources. The current direction is
Linear's clarity and purposeful interaction, using shadcn/ui where it fits.
Do not infer an AI service requirement from an AI SDK documentation link.

## Verification

Run `bash scripts/check.sh` after integrating relevant changes. Follow its
documented macOS build option for release verification. Review and deliberately
update `scripts/distribution-files.json` for every publishable new file; never
replace the inventory with unrestricted recursion. Keep skipped or stale tests
visible. Report compilation, host simulations, app execution, and physical
keyboard acceptance as separate boundaries.

Do not launch or access attached hardware from tests. Never change unrelated
worktrees, running applications, credentials, or services.
