# Repository setup

Repository: [na-zar/Flow2Studio-Gestures](https://github.com/na-zar/Flow2Studio-Gestures).
Settings below were applied and verified through GitHub REST API readback on
2026-12-05. Local contribution files still require normal PR integration.

## Applied settings

- Public visibility and the original MIT license remain unchanged.
- Description: “Independent, source-only MIT derivative of Flow2Studio for local Lofree Flow 2 configuration and touch-gesture development; advanced gestures remain host-tested.”
- Topics: `firmware-development`, `flow2`, `keyboard`, `keyboard-configurator`,
  `lofree`, `macos`, `mit-license`, `offline`, `touch-gestures`.
- Issues enabled; unused wiki disabled. The repository Projects setting remains
  enabled, but this does not mean a Projects board exists.
- Squash merge enabled; merge commits and rebase merge disabled. Automatic
  branch deletion disabled; all existing branches preserved.
- Main protected, including administrators: PR required; zero required
  approving reviews; no code-owner or last-push approval requirement.
- Required checks: `frontend`, `portable`, `macos`, bound to the GitHub Actions
  app (ID `15368`). Branches must be up to date before merging. All three checks
  were successful on main at setup time.
- Review conversations must be resolved. Linear history required. Force pushes
  and deletion of main prohibited. No bypass exception was configured.

The quality check is deliberately absent from required contexts until its
workflow exists and has run successfully. The maintainer will add it after
integration. Code ownership identifies the maintainer without requiring an
approval the solo owner cannot provide to their own PR.

Existing labels were preserved. These additional labels have descriptions:

| Label | Purpose |
| --- | --- |
| `area:frontend` | Offline preview and frontend configuration interface |
| `area:firmware` | Gesture core, storage research and future firmware integration |
| `area:tooling` | Builds, packaging, checks and repository maintenance |
| `area:native` | macOS application and native bridge |
| `area:docs` | Product contracts, evidence and contributor documentation |
| `status:blocked` | Waiting on a named dependency or decision |
| `priority:high` | Prioritize because it blocks the current development stage |
| `preview/nohardware` | Host or fixture evidence only; hardware behavior unverified |

Repository-local issue forms, PR guidance, CODEOWNERS, contribution and support
documents preserve the source-only boundary. No issue backlog or public comments
were posted as part of setup. Licensing rights to excluded OEM firmware are not
created by the repository's MIT license.

## Projects board: not created

The earlier `gh project list` attempt reported that the existing token lacks
`read:project`. Creating or editing a board requires `project` write permission.
No interactive authentication, token request, or repeat of the blocked operation
was attempted. Repository configuration can be complete while the board remains
blocked; this is not a claim that the GitHub project is fully set up.

Proposed board: **Flow2Studio Gestures**, linked only to this repository. Keep a
board grouped by Status and a table sorted by Priority. Start with draft items;
do not automatically publish the internal tracker as GitHub issues.

| Field | Proposed values |
| --- | --- |
| Status | Backlog, Ready, In progress, In review, Blocked, Done |
| Priority | High, Normal, Low |
| Area | Frontend, Firmware, Native, Tooling, Docs |

Future commands, only after separately authorized Projects access is available:

```sh
gh project create --owner na-zar --title "Flow2Studio Gestures" --format json
# Set project_number to the number returned by the preceding command.
gh project link "$project_number" --owner na-zar --repo na-zar/Flow2Studio-Gestures
gh project field-create "$project_number" --owner na-zar --name Priority \
  --data-type SINGLE_SELECT --single-select-options High,Normal,Low
gh project field-create "$project_number" --owner na-zar --name Area \
  --data-type SINGLE_SELECT --single-select-options Frontend,Firmware,Native,Tooling,Docs
```

Edit the built-in Status field and create the two views in Projects after that
authorization. The commands above are a future plan, not an execution record.

## Proposed milestones and draft backlog

These are planning drafts, not created GitHub milestones or issues:

| Stage | Draft work | Initial priority / area | Completion evidence |
| --- | --- | --- | --- |
| Repository quality | Integrate Biome, Ruff, clang-format and require the live quality check | High / Tooling | Pinned commands pass in CI; required-context readback |
| Independent persistence | Establish memory ownership, capacity, durability, migration and recovery | High / Firmware | Reviewed storage contract and bounded evidence; host models alone are insufficient |
| Native integration | Negotiate capabilities and preserve all 72 independent assignments | High / Native | Cross-language fixtures, stale/failure handling and truthful save state; depends on storage contract |
| Preview acceptance | Verify keyboard navigation, accessibility, narrow layouts and WKWebView offline behavior | Normal / Frontend | Actual browser/native observations, with remaining gaps recorded |
| Firmware decision | Prepare a concrete image, compatibility evidence, backup and recovery plan | High / Firmware | Separate informed decision before installation; physical acceptance remains a later gate |

Keep the existing three profiles and fully independent mappings. Neither a
green CI run nor a finished board establishes physical keyboard support,
power-loss safety, firmware authorization, or release acceptance.
