# Tracking and recovery

Beads 1.3.4 uses an embedded Dolt database for this project. Serialize database
writes through the coordinator. Workers report results without competing
database writes. The task map is docs/beads-map.json.

The public remote is
`git+https://github.com/na-zar/Flow2Studio-Gestures.git`. Beads stores Dolt data
under the separate `refs/dolt/data` Git ref. A normal source push and a committed
`.beads/issues.jsonl` snapshot do not establish database sync.

After a coordinator checkpoint:

```sh
bd export -o .beads/issues.jsonl
bd dolt push
bd backup sync
```

The last command requires a configured Dolt-native backup destination. This
coordinator has a separate local filesystem backup; an off-machine backup
restore drill has not been completed. JSONL is interchange and task migration,
not a complete backup preserving database branches, history, and working sets.

## Tested fresh-clone recovery

On 2026-12-05, a disposable clone was initialized from the actual Dolt remote:

```sh
bd --sandbox init \
  --remote git+https://github.com/na-zar/Flow2Studio-Gestures.git \
  --prefix flow --non-interactive --skip-agents --skip-hooks
bd --readonly list --all --json
```

The recovered 10 tasks matched the coordinator's title, status, assignee,
description, notes, and dependency fields. The inspected remote data ref was
`4eef1e42677369802572e35932b55dc49d3c1c8b`. This proves recovery of that task
snapshot through the remote; it is not a claim that every database table or
backup/restore scenario was independently verified. The sandbox initialization
did not push the disposable clone back to the source or data remote.

For a new coordinator, inspect the current tasks and ownership before mutation.
Do not reinitialize a live database, import stale JSONL over it, or force a
remote history reset. Consult the installed version's help and current tagged
maintainer documentation before changing the storage or synchronization mode.
