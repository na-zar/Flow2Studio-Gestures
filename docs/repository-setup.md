# Repository setup

Repository: [na-zar/Flow2Studio-Gestures](https://github.com/na-zar/Flow2Studio-Gestures).
Settings were applied and verified through GitHub API readback on 2026-12-05.

## Applied settings

- Public, with the original MIT attribution and retained dependency notices.
- Description: “Independent, source-only MIT derivative of Flow2Studio for local Lofree Flow 2 configuration and touch-gesture development; advanced gestures remain host-tested.”
- Topics: `firmware-development`, `flow2`, `keyboard`, `keyboard-configurator`,
  `lofree`, `macos`, `mit-license`, `offline`, `touch-gestures`.
- GitHub Issues, repository Projects and the unused wiki are disabled.
- Squash merging only, linear history required, automatic branch deletion off.
  Existing branches and worktrees are preserved.
- Main requires PRs and up-to-date `frontend`, `portable`, `macos`, and `quality`
  checks from the GitHub Actions app (ID `15368`), including for administrators.
- Review conversations must be resolved. Force pushes and main deletion are
  prohibited; no bypass exception was configured.
- Zero mandatory human approvals: the solo owner cannot approve their own PR.
  Independent agent review remains required process evidence. CODEOWNERS
  identifies `@na-zar` without an additional owner-approval requirement.

The quality job passed in hosted PR and push workflows before it was added to
required contexts. PR templates, contribution and support guidance preserve the
source-only boundary. Existing labels were preserved; these descriptive labels
also support PR classification:

| Label | Purpose |
| --- | --- |
| `area:frontend` | Offline preview and frontend configuration interface |
| `area:firmware` | Gesture core, storage research and future integration |
| `area:tooling` | Builds, packaging, checks and repository maintenance |
| `area:native` | macOS application and native bridge |
| `area:docs` | Product contracts, evidence and contributor documentation |
| `status:blocked` | Waiting on a named dependency or decision |
| `priority:high` | Blocks the current development stage |
| `priority:normal` | Normal-priority work |

## Beads is the sole tracker

The user reaffirmed on 2026-12-05 that all planning and task tracking stay in
**Beads**. Do not create GitHub Issues, Project draft items, duplicate milestones,
or a second task backlog. Use `docs/beads-map.json` and the embedded Dolt tracker
for status, dependencies, ownership and evidence. JSONL is interchange, not a
full database backup. Reference the relevant Beads task IDs in PR descriptions.

After Projects permission was authorized, an empty private Project number 3 was
created. The user clarified the tracking boundary before any items, issues,
repository links or views were added. The empty Project was closed; readback
confirmed `closed: true` and zero items. Repository Issues and Projects were
then disabled, and unused issue forms removed. Existing unrelated Projects
were not changed. No GitHub task backlog or public comments were created.

Repository configuration and green CI do not establish physical keyboard
support, power-loss safety, firmware authorization or release acceptance.
