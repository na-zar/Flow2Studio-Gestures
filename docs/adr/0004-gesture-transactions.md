# ADR 0004: bounded independent-mapping session candidate

Date: 2026-12-05. Work: flow-9re.1. Status: implemented host prototype;
**not an exposed device ABI, onboard capability, or approved storage design**.

## Decision and evidence boundary

Use a separate, versioned 32-byte namespace for negotiating and staging the
existing schema-1 `GCFG` snapshot. Preserve the entire 108-byte snapshot and its
80-byte `gc_config`: all three profiles, both physical Fn contexts, all 72
assignments, all 150 action IDs, active profile, saved mask and boundaries.
There is no legacy three-action serialization or Fn sharing here.

The implementation consists only of `firmware/gesture-session.h/.c` and its
standalone host test. It does not include OEM callbacks/addresses, storage
allocation, USB routing, runtime/native/preview integration or device access.
No supported onboard-save claim follows from these tests or object builds.

Basis: [PRODUCT](../../PRODUCT.md), [ADR 0003](0003-independent-mappings.md),
[the existing snapshot contract](../independent-mapping-contract.md), and
[the pinned MODEL84 persistence research](../research/2026-12-05-persistence-84.md).
In particular, the existing raw read is an SRAM read; raw writes change RAM
before a potentially failed append; equality on retry can bypass physical IO;
and compaction erases a shared 64 KiB block before replacing its only snapshot.
None supplies this prototype's lower durability contract. No physical region
is established as safe, and this ADR allocates none.

## Exact candidate framing

All integers are little endian; no C struct is serialized. Request and reply
are **exactly 32 bytes**, including zero padding. This candidate supports only
the model identity 84, supplied by the caller; it does not identify hardware.
The new leading namespace byte is `0x19`, distinct from the current legacy
`0x18,'L','F','T'` frames. It is not a registered HID report ID.

| Offsets, inclusive | Request | Reply |
| --- | --- | --- |
| 0..3 | `0x19,'I','G','S'` | same |
| 4 | Protocol version = 1 | version = 1, including version errors |
| 5 | Operation, 1..8 | request operation OR `0x80` |
| 6 | Model = 84 | configured model = 84 |
| 7 | Flags = 0 | status code below |
| 8..11 | Session uint32 | echoed session; successful HELLO returns new session |
| 12..15 | Token uint32 | echoed token / HELLO attempt sequence |
| 16..19 | Expected volatile generation uint32 | current generation after processing |
| 20 | Payload length, 0..11 | payload length, 0..11 |
| 21..31 | Payload, zero padding after declared length | payload, zero padding |

A wrong-size request gets a canonical error with operation/session/token zero
(the operation byte is zero, not `0x80`, because no operation was parsed).
Other errors echo operation/session/token from the bounded input and report the
configured model/current generation. An error echo is not a validated identity.
Null pointers or wrong output capacity return API failure without a reply or
state change. Input/reply buffers may overlap each other, never the session.
All buffers must be live, adequately sized objects. Failed parsing never calls
a legacy parser, never calls the backend and never publishes configuration.
Clock accounting and expiry apply to every reply-producing request, including
wrong-size and malformed frames.

`gs_namespace_reserved` reserves **every input beginning `0x19`**, including
short, corrupt and future-version frames. A future transport must route this
reservation before legacy parsing and must never fall through to legacy on
rejection. `gs_legacy_mutation_blocked` always returns true, including for NULL.
It expresses the independent store's fence against legacy profile/settings,
reset and bulk mutations. **Neither predicate is installed in any OEM, reset,
bulk or native path.** The current device remains unchanged. A future router
also needs a complete legacy-writer inventory and enforced storage ownership;
this module alone cannot fence a direct OEM erase or SRAM write.

## Positive negotiation

CAPS and HELLO replies carry the same exact 11-byte shape:

| Payload index | Value |
| --- | --- |
| 0..3 | uint32 `0x32374d49`, ASCII `IM72` |
| 4 | GCFG schema 1 |
| 5 | action vocabulary 1 |
| 6 | profile count 3, fixed zone counts 1,2,3 by this schema |
| 7 | physical Fn context count 2 |
| 8 | slots per zone/context 6, canonical GC slot order |
| 9 | action vocabulary count 150 |
| 10 | complete snapshot length 108 |

`IM72` plus the exact schema/shape means `(1+2+3)*2*6 = 72` independent
assignments. The snapshot additionally checks the explicit zone vector and
assignment count. No interpretation as legacy action modes is allowed.

CAPS uses operation 1, empty payload, session/token/generation all zero. It is
read-only and works before negotiation. Status is CAP_UNAVAILABLE for a cached
config without storage, CAP_RECOVERY for recovery-required storage, or CAP_READY
for a supplied backend after validated recovery. READY describes this **trusted
backend model**, not a measured hardware capability.

HELLO uses operation 2, the exact 11-byte shape, session zero, current generation,
and a nonzero, strictly increasing client attempt sequence in the token field.
Every successful HELLO increments a device-side volatile session counter,
clears pending work and receipt replay, and requires new staging. Replaying the
same HELLO attempt is rejected; after losing its reply, the caller issues a
fresh attempt. A rejected HELLO does not replace a good session. Generation is
obtained from CAPS. Fresh HELLO is permitted in unavailable/recovery states for
read-only access; it cannot remove recovery-required status.

There is **no assumed RNG, hardware nonce, secret or authentication**. The
caller must use a fresh attempt sequence and match model, protocol, operation,
echoed attempt and current session/generation when consuming replies. A reply
from a previous session cannot finish a new session when these rules hold.
`gs_disconnect` discards negotiation/staging/replay and retains the monotonic
counters, config, generation and recovery state. A reconnect must then perform
fresh HELLO and BEGIN/staging. Counters do not wrap: session exhaustion refuses
HELLO; exhausted transaction tokens require a fresh session; an exhausted
HELLO sequence requires a new object/lifecycle policy.

A reboot/reinitialization can repeat these volatile identifiers. This is not
exactly-once execution, replay protection or freshness **across reboot**, nor
protection against a malicious host. An eventual transport must flush stale
queues, correlate responses and define reconnect/reboot identity, authentication
if required and a proven durable revision/receipt policy. CRC detects accidental
snapshot corruption; it is not authorization or a MAC. Frames themselves have
no additional CRC; a future transport must establish its integrity contract.

## Operations and finite states

All post-HELLO requests bind the configured model and exact negotiated session.
Transaction mutations additionally bind a nonzero token and BEGIN's expected
volatile generation. Tokens must increase within each session and are consumed
at BEGIN, even when work expires, conflicts, fails or is aborted. Generation
starts at 1, increments on justified publication and successful recovery, and
never wraps. It is an in-process revision, not a persistent revision.

| Operation | Payload | Behavior |
| --- | --- | --- |
| 1 CAPS | empty | unbound, read-only shape and capability status |
| 2 HELLO | exact 11-byte shape | fresh explicit negotiation/reset as above |
| 3 BEGIN | empty | admit one transaction at current generation; no backend IO |
| 4 FRAGMENT | one-byte offset, then 1..10 bytes | stage bytes within `[0,108)` |
| 5 COMMIT | empty | validate completeness, codec and backend outcome |
| 6 ABORT | empty | discard current token's staging; no publication |
| 7 READ | one-byte offset in `[0,108)` | return offset plus up to 10 cached snapshot bytes |
| 8 RECOVER | empty | explicit trusted recovery/readback while recovery-required |

READ and RECOVER use token zero and the current generation. They cannot use a
transaction token. READ always returns CACHED, even after a successful commit:
it reads the last justified live config, **not physical storage**. During an
unknown outcome, that cache remains the earlier config and may differ from
storage; CAPS explicitly reports recovery required. Reading all 108 bytes with
a coherent generation permits inspection, never a saved/durability claim.
RECOVER's lower callback must be a validated readback operation; it is not a
wire-fed replacement snapshot or an implicit retry of a write.

BEGIN enters STAGING from IDLE or a terminal state. A second token while staging
returns BUSY without replacing it. Identical BEGIN is idempotent only while
that transaction is still pending, and does not extend its deadline. There is
one 108-byte stage and a 14-byte per-byte completeness bitmap. Fragments may be
out of order, overlap or arrive more than once. Exact duplicates are accepted
without increasing coverage. Conflicting duplicates discard the entire stage
and enter CONFLICTED; check the whole fragment before storing any new bytes.
Out-of-bounds fragments do not partially store anything. Mixed tokens/sessions
and stale generations cannot contribute coverage or replace pending data.

BEGIN establishes a fixed 2000 ms budget. Each observation consumes the unsigned
uint32 delta from the previous observation, saturating at expiry; no sum can
wrap back into a valid interval. At 1999 ms commit admission is allowed; at
2000 ms it is EXPIRED. Traffic, duplicate BEGIN and duplicate fragments never
replenish the budget. Intermediate observations remain accounted for across
uint32 rollover. The caller supplies
a monotonic uint32 millisecond clock and calls `gs_tick` or a reply-producing `gs_handle` with gaps
less than one full 2^32-ms period; whole unobserved clock wraps cannot be
inferred. The timeout bounds **admission to the synchronous commit callback**,
not its execution duration; the backend must separately have bounded latency.
No timer, blocking wait or interrupt registration is installed here.

COMMIT first requires all 108 distinct bytes, then uses unchanged `gc_decode`
to validate magic/schema/identity/shape/reserved flags/length/configuration/CRC.
Incomplete or invalid snapshots make no backend call and leave live config
unchanged; they remain staged until abort/expiry or a new handshake. Conflicting
corrections require a fresh token rather than in-place replacement. With no
backend, even a fully valid transaction returns UNAVAILABLE and publishes
nothing. No-op detection occurs only after validated recovery with storage:
a complete snapshot equal to live returns NO_CHANGE, carries the existing
receipt, makes no write and leaves generation unchanged. It is not a new save.
The current implementation conservatively rejects commits at generation
exhaustion, including no-ops.

After a successful commit, FINISHED retains one volatile receipt bound to the
original session/token/expected generation. Repeated COMMIT returns
REPLAY_COMMITTED and the same receipt without another backend call. It reports
the incremented current generation. A completed no-op similarly replays
NO_CHANGE. New BEGIN or disconnect retires that receipt. No other token is
implicitly replayed, and no receipt survives reboot. ABORT/timeout/conflict are
terminal for their token. An UNCHANGED write failure is terminal FAILED; a
caller may explicitly begin a new transaction with a higher token. Duplicate
COMMIT after that failure never calls the backend again.

UNKNOWN enters UNCERTAIN plus recovery-required. All transaction mutations are
then refused, including duplicate COMMIT; CAPS, cached READ, HELLO and explicit
RECOVER remain available. Disconnect/HELLO cannot clear uncertainty. Successful
recovery stages and validates all readback bytes and a nonzero receipt before
publishing. It increments generation, clears recovery and discards negotiation;
the caller must perform fresh HELLO/staging. It can recover either the old or
the new snapshot without interpreting the prior ambiguous operation as saved.
Failed, corrupt, wrong-shape or receipt-less recovery keeps the old cache and
recovery-required status, with no partial publication.

Status bytes are fixed for this candidate:

| Code | Meaning | Code | Meaning |
| --- | --- | --- | --- |
| 0 | OK | 13 | UNAVAILABLE |
| 1 | BAD_FRAME | 14 | RECOVERY_REQUIRED |
| 2 | BAD_VERSION | 15 | WRITE_UNCHANGED |
| 3 | BAD_MODEL | 16 | COMMITTED |
| 4 | BAD_SHAPE | 17 | REPLAY_COMMITTED |
| 5 | BAD_SESSION | 18 | NO_CHANGE |
| 6 | BAD_TOKEN | 19 | EXHAUSTED |
| 7 | STALE_GENERATION | 20 | CAP_UNAVAILABLE |
| 8 | BUSY | 21 | CAP_READY |
| 9 | INCOMPLETE | 22 | CAP_RECOVERY |
| 10 | CONFLICT | 23 | CACHED |
| 11 | EXPIRED | 24 | RECOVERED |
| 12 | BAD_SNAPSHOT | | |

Only CAPS/successful HELLO return shape; READ returns cached bytes;
COMMITTED/REPLAY_COMMITTED/NO_CHANGE/RECOVERED return a four-byte nonzero
receipt. Other replies have empty payload. Every reply's generation is current,
not an unchecked echo of expected generation. Clients must correlate both the
request and the status-specific generation transition, and must not treat OK,
CACHED, NO_CHANGE or RECOVERED as an acknowledgement of a new save.

## API and exact lower assumptions

`gs_init(session, 84, cached_initial, NULL)` is the default constructor. It has
no storage capability, permits offline staging/cached reads and refuses every
commit. Invalid initialization leaves the destination unchanged. The caller
owns every byte, must treat the public state struct as private after init,
serialize calls/readers and avoid aliasing it with input/output/backend buffers.
Publication is a fully validated copy within that serialized context, not an
atomic operation against concurrent readers or power loss. No heap, writable
globals, libc, hardware addresses or storage allocation is used by the module.

Supplying both `gs_backend` callbacks initially enters recovery-required. Merely
providing pointers does not make initial cached data durable. The callbacks are
**modeled trusted contracts in tests**, not independently proven by the code:

- `write(context, model, session, token, generation, snapshot)` receives a complete
  valid canonical snapshot. UNCHANGED guarantees the previous durable state is
  unchanged, and does not authorize publication. COMMITTED with a nonzero
  receipt guarantees this exact snapshot has been durably published and will
  be recoverable under the backend's stated failure model. Only then is live
  configuration updated and generation incremented. UNKNOWN, an invalid enum,
  or COMMITTED without a receipt forces recovery. The session module cannot
  verify a dishonest or RAM-only success receipt.
- `recover(context, model, snapshot_out, receipt_out)` must return **exactly 1**
  only for a coherent, model-correct, independently validated durable snapshot
  and nonzero receipt. The session still decodes and checks every byte before
  publication. Other return values, bad CRC/shape/config or zero receipts cannot
  clear recovery. Output is initially zeroed. This is not OEM raw readback.
- Callbacks must finish synchronously within a specified finite latency, never
  reenter the module or mutate its memory, and never retain temporary pointers.
  A write failure must be classified honestly, including all uncertain physical
  completion and torn/partial operations. Ordinary BOOL success is insufficient.
- A real backend must prove physical identity/geometry, owned erase units,
  publication/tear granularity, durable completion and physical verification,
  ordering and serialization with every keymap/macro/settings/reset owner. It
  must retain a valid old or new recoverable source outside an erase unit while
  that unit is erased. Unknown/corrupt storage must remain fail-closed.

There is no proof here of fitted memory density, a spare erase unit, independent
physical readback, erase/program atomicity, power-cut recovery, migration from
schema 4, downgrade, updater/bootloader preservation or reset/bulk policy.
No EEPROM address, hardware nonce or RNG is assumed. These are integration
blockers before attaching a real backend or advertising onboard support.

## Verification and measured budget

Apple clang 21.0.0 (clang-2100.4.1.1), Darwin arm64 host. Eight deterministic
standalone suites cover default denial, capability states, exact negotiation,
malformed framing/header/flags/model/length/version, session/token/generation
binding, missing/duplicate/conflicting/overlapping fragments, full snapshots,
CRC and repaired-CRC shape/config rejection, deadline boundaries and wrap,
unchanged/unknown writes, lost ACK/replayed receipt, no-op policy, cached reads,
old/new recovery, bad readback/receipt, reconnect, fresh handshake and counter
exhaustion. Every missing byte is tested; all 150 ordinals pass through every
one of 72 assignment positions with varying active profiles and saved masks.
Exhaustive single-byte substitutions of CAPS and a fully staged COMMIT reject
noncanonical frames without a backend write or session mutation (apart from
clock accounting and intentional deadline expiry, tested separately). No backend call happens before
a complete valid transaction, or twice for a retained committed receipt.

Reproduce from the repository root; binaries/objects stay outside the repo:

```sh
clang -std=c11 -Wall -Wextra -Werror -pedantic -O0 \
  tests/gesture-session.c firmware/gesture-session.c firmware/gesture-config.c \
  -o /tmp/gesture-session-O0
/tmp/gesture-session-O0
# Repeat with -O2 and with:
# -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer

clang --target=arm-none-eabi -mcpu=cortex-m3 -mthumb -std=c11 \
  -ffreestanding -fno-builtin -Wall -Wextra -Werror -pedantic -Os \
  -fstack-usage -c firmware/gesture-session.c -o /tmp/gesture-session-arm.o
# Repeat at -O0/-O2, and for firmware/gesture-config.c.
```

All three host builds pass; Clang static analysis reports no diagnostics.
Cortex-M3 freestanding objects compile at O0/O2/Os. Session undefined symbols
are only `gc_valid`, `gc_encode`, `gc_decode`; the config objects have none.
There are no libc/AEABI helpers, writable global data or `.data`/`.bss` sections.
Compiler record layout gives **256 bytes, alignment 4** for `gs_session` on
Cortex-M3 (including its 80-byte live config, 108-byte stage, 14-byte coverage,
12-byte backend and metadata). Host session/backend sizes are 272/24 bytes.

| Cortex-M3 build | Session `.text` | Session `.ARM.exidx` | Config `.text` / `.ARM.exidx` | Largest session function stack frame |
| --- | ---: | ---: | ---: | ---: |
| O0 | 3038 | 144 | 2814 / 128 | 216 (dispatch/recover) |
| O2 | 7246 | 80 | 3868 / 88 | 320 (gs_handle) |
| Os | 2378 | 72 | 1506 / 80 | 216 (gs_handle) |

These are separate unlinked objects, including config functions unused by the
session. At Os the text sum is 3884 bytes, plus 152 bytes of exception tables,
before linking/placement and any transport/backend/executor. Function frames
are from `.su`, **not total call-chain stack bounds**: e.g. recovery additionally
calls codec validation, and any backend/interrupt stack is outside these numbers.
No existing touch-RAM reservation or flash placement is claimed to fit. A real
integration needs a linked memory/stack budget with callbacks and interrupts;
this bounded prototype does not allocate a device address.

Prepared in the flow-9re.1 implementation child, T3 Code / gpt-6.1-sol, using
shell/source reads, Clang host tests, ASan/UBSan, static analysis and Cortex-M3
object inspection. No subagent or independent reviewer was used. Coordinator
review and integrated checks/distribution-inventory updates remain separate
work; this child owns only the four files named above. No physical keyboard,
app/browser, firmware image, service/settings, tracker database, push or PR was
accessed/changed. Product independence is approved; storage allocation,
installation, physical support and acceptance remain unapproved/unproven.

## Coordinator integration, 2026-12-05

Registered all four prototype files explicitly in the source inventory; the C
files are also in the maintained clang-format scope. The root gate now compiles
and runs transaction traces at O0/O2 and with ASan/UBSan. The integrated quality,
portable/native suites and universal source-only app/ZIP inspection passed.
The rebase onto merged PR2 preserves the tested source tree. Independent exact
commit review and hosted CI remain the next acceptance gates. No backend,
transport routing, native UI capability or device support has been enabled.

## Independent review correction

The review at 0f060b6 found that elapsed time measured only from BEGIN could
alias after a full clock period despite valid intermediate observations.
Regression: BEGIN at absolute 0, tick at 1000, COMMIT at absolute 2^32 + 500
(now_ms=500). It now expires without a backend call. The regression covers
ticks, canonical CAPS observations and wrong-size malformed frame observations. Each observed delta
consumes a saturating remaining budget. Repeated BEGIN/fragment traffic cannot
renew it. The API still cannot infer an entire unobserved clock period.

The bounded received-byte count is uint8 (maximum108), and the remaining timer
is uint16 (maximum2000), guarded by static assertions. This uses previous
padding: Cortex-M3 session RAM remains256bytes, host272bytes. The table above
was remeasured after the correction; static analysis and O0/O2/sanitizer suites
pass, including fragmented deadline observations and the long-gap regression.
