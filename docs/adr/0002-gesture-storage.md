# ADR 0002: onboard gestures within MODEL84's 72 protected bytes

Status: historical capacity investigation. The Fn-sharing product recommendation
below was **rejected by the user on 2026-12-05** and is superseded by
[ADR 0003](0003-independent-mappings.md). Capacity calculations and recovery
limitations remain evidence; sharing is not an authorized implementation path.

Date: 2026-12-05. Work item: delegated flow-18h design spike. This document and its host tests are the complete change; no runtime implementation, hardware access, flashing, Beads mutation, push, or PR is included.

## Recommendation and the decision it needs

This section records the earlier proposal, not the current product decision.

Ship the first gesture release using the **existing two touch-action banks in each of the existing three profiles**, with the schema-4 storage format unchanged. Add no independent persistent action fields. Long press accesses the existing alternate-bank tap; double tap arms the existing alternate-bank swipe pair. Gesture recognition and arming run onboard; Studio is unnecessary after settings are saved.

This has a proven format capacity of **36 independently assignable existing actions, three stored zone boundaries, three profiles, and zero additional independent advanced-action assignments**. Long and armed-swipe behavior is an alias of those assignments. It does not remove profiles, reduce the action vocabulary, overwrite physical-key Fn layers, or quietly store advanced settings only on the host.

The product decision is substantive: **accept long/armed gestures sharing the touch Fn assignments for v1, including the loss of independent long and alternate-swipe mappings, or defer persistence of independent advanced mappings.** The recommendation is to accept sharing. Existing mappings remain byte-for-byte intact; an existing Fn assignment can consequently become accessible through a new gesture. Studio must show that sharing explicitly before the new gesture firmware is enabled. This spike does not treat the recommendation as user approval.

Do not promise a persistent gesture enable toggle, per-profile timing controls, or separate long/double action slots. There is no allocated byte for them. For v1 the gesture policy and timing presets are firmware constants, and installing the gesture firmware enables that policy. A configurable toggle would need a separate format decision and compatibility plan.

## Exact first-release action contract

For the profile and zone captured at contact start, let `A[bank][zone][up,tap,down]` be the current assignments and let `f` be the physical Fn state captured at that contact. These are the two **touch** banks in `Config.actions`, not the OEM physical keymap Fn layers.

| Recognized event | Assignment / effect |
| --- | --- |
| Single tap | `A[f][zone][tap]`, after the double-tap window closes |
| Ordinary swipe | `A[f][zone][up/down]` |
| Long press | `A[f XOR 1][zone][tap]`, once; suppress the single-tap action |
| Double tap | No mapped output; arm one subsequent swipe in the same profile/zone |
| Armed swipe | `A[f XOR 1][zone][up/down]` for that whole contact, then consume the arm |

Thus without physical Fn, long press invokes Fn+tap and a double-tap-armed swipe invokes the Fn swipe pair. Holding physical Fn reverses the banks for those two advanced gestures. Keeping XOR semantics makes Fn a consistent bank modifier; choosing always-bank-1 instead would make the new gestures redundant while Fn is held. XOR is this ADR's concrete recommendation, still a product behavior choice rather than an implemented fact.

Arming is volatile, expires after a fixed firmware window, and is canceled on profile change, configuration apply, zone mismatch, sleep/disconnect, test mode, or recognizer reset. Consume it when the next qualifying swipe contact is recognized, not once per repeated swipe output. A single tap or long contact before that swipe cancels it. The first tap must not already have emitted when a double tap is recognized. Latch the selected profile, zone and bank for each contact; do not switch a repeating swipe's assignment midway. Timing values and physical false-positive acceptance belong to the independent engine/integration work, not this storage proof.

An unassigned target remains a no-op. The existing action-validity and event restrictions remain in force: for example, the current runtime suppresses action 7 (scrolling) in the tap path. This ADR does not claim every stored action is meaningful for every gesture, change scrolling semantics, or add new action IDs. Macro/profile-switch execution must retain the runtime's safe contact cancellation/deferred-dispatch rules.

## Evidence and protected address boundary

Source baseline inspected: commit `c3165c1`, the attributed source-only import. Primary evidence:

* `firmware/touch-model-84.h`: 90 positions, six holes (`61,78,79,80,82,83`), `NV_STRIDE=36`, `NV_PROTECTED=72`.
* `firmware/touch-model-68.h` and `touch-model-100.h`: each protects 80 bytes. Their larger logical hole sets do not expand MODEL84's budget.
* `firmware/touch-storage.inc`: `nv_index`, `nv_offset`, protected read/write wrappers, schema-3 legacy reader, schema-4 pack/unpack, redo/replay and migration.
* `firmware/touch-runtime.c`: two banks of nine actions, action validity, profile selection, `Touch` RAM bound, staged packet handling and response ABI.
* `mac/FlowTouchProtocol.h`, `mac/FlowTouchTransport.inc`, and `mac/FlowTransport.m`: current request/reply matching, two-bank staging, cache-import path and error wording.

The original upstream `firmware/prepare-touch-models.py` was inspected read-only at the pinned upstream revision. It derives holes from factory matrix zeros and physical geometry, then deliberately caps protection at 72/80 bytes. It locates OEM EEPROM wrappers; it does **not** prove power-loss atomicity of their raw implementation. No OEM image or patch bytes were read into or copied to this repository, and the derivation script was not run.

All offsets below are **logical protected-byte indices**, not a contiguous physical EEPROM region. On MODEL84:

```
cell = index / 2
physical(index) = 40 + floor(cell / 6) * 180
                    + holes[cell % 6] * 2 + (index % 2)
```

There are exactly 72 distinct protected addresses, within the six 180-byte keymap layers. Reads through the overlay hide those bytes as zeros; writes through it skip them. Keep this exact mapping and cap. An unoccupied-looking address elsewhere in the 4096-byte logical EEPROM, unused macro capacity, a firmware padding area, a larger RAM reservation, or a hole outside another model's protected prefix is not additional validated storage.

## Recommended worst-case byte layout: unchanged schema 4

| Logical indices, inclusive | Bytes | Contents |
| --- | ---: | --- |
| 0–1 | 2 | State word: high byte `0xA4`; low bits 0–1 active slot 0–2, bits 2–4 saved-slot mask, bits 5–7 zero |
| 2–9 | 8 | 1-zone profile: six compact action bytes + low 16 bits of CRC32 |
| 10–25 | 16 | 2-zone profile: twelve compact action bytes + `b1` + zero padding byte + checksum 2 bytes |
| 26–47 | 22 | 3-zone profile: eighteen compact action bytes + `b1,b2` + checksum 2 bytes |
| 48–69 | 22 | Shared redo payload, zero-filled beyond the target record's size |
| 70–71 | 2 | Redo commit tag / cleared marker |
| **Total** | **72** | **No free bytes** |

Action order is bank-major, then zone-major, then up/tap/down. Existing `compact_action` maps the 150 valid action IDs to one byte; value 8 and values above 150 are not valid assignments. It is not a seven-bit vocabulary. A profile's zone count is implied by its fixed slot. Only the active boundaries are stored: none for one zone, `b1` for two, `b1,b2` for three. The checksum is the low 16 bits of the implementation's reflected CRC32, **not a separately specified CRC-16 polynomial**.

The 2-zone padding byte cannot hold a general override. The three spare state bits are rejected by the current loader and cannot hold action IDs; using one silently changes backward compatibility. Commit-tag bits encode commit validity, slot, activation, and a 12-bit checksum-derived fingerprint. They are not free persistent settings.

## Alternatives evaluated

The following byte costs retain the existing record encodings and checksum protection. Independent extra records have a two-byte checksum and even length; redo is large enough for the largest record, not necessarily 22 bytes.

| Candidate | Worst-case bytes | Evaluation |
| --- | ---: | --- |
| Recommended reuse of touch Fn bank | 72 | Fits without migration; independently configurable advanced actions: 0 |
| Full long/up-alt/down-alt per zone, Fn bank and profile | 126 | Records `14+28+40`, state 2, redo 40, commit 2; reject on MODEL84 |
| One global long/up-alt/down-alt triplet, no Fn distinction | 78 | Existing 72 + record `3+1 padding+2 checksum`; does not fit unchanged format |
| One global triplet per Fn bank | 80 | Existing 72 + six actions + checksum 2; does not fit MODEL84 |
| Advanced actions shared across profiles but distinct for three zones and Fn banks | 92 | Existing 72 + eighteen actions + checksum 2; does not fit |
| Sparse advanced overrides, fixed capacity `K` | `74+2K`, for `1 <= K <= 10` | A selector/action pair per override + checksum 2; even one costs 76 bytes |
| Independently validated additional region | Unknown | No such region established; cannot assign it any capacity |

For the full format a profile of `n` zones has `12n` action bytes, `n-1` boundary bytes, checksum 2 and alignment to two bytes: record sizes 14, 28, 40. The total is `2+14+28+40+40+2=126`. Keeping a 22-byte redo for that format would leave the largest profile unjournaled. Sparse selectors can fit in one byte: 36 advanced positions (`long,alt-up,alt-down` × two banks × six zones across all profiles), with an unused selector as the empty sentinel; duplicate/out-of-range selectors would be rejected. Its shortfall is real even before adding version/count metadata. A delta journal can make small updates cheaper but must reject large edits or expose intermediate configurations; it does not preserve the present whole-profile commit contract for arbitrary saves.

### A shared triplet can fit after a full repack, but its migration is not solved here

It would be incorrect to conclude that *every* independent advanced-action design is information-theoretically impossible in 72 bytes. A concrete tighter encoding exists for the current finite vocabulary:

* Use dense action ordinals `0..149`, radix 150 rather than a byte per action.
* Two-zone `b1` has 71 legal values (`15..85`). Three-zone boundaries have 1596 legal pairs (`15 <= b1 <= 85`, `30 <= b2 <= 85`, `b2 >= b1+15`). Rank each legal boundary choice.
* For profile `n`, encode that boundary rank and `6n` action ordinals as one mixed-radix integer. Maximum value is `boundary_count[n] * 150**(6n) - 1`. This takes 44/93/141 bits, hence 6/12/18 bytes. Add the existing two-byte checksum and align: records **8/14/20** bytes.

An exact candidate layout is state `[0,2)`, profiles `[2,10)`, `[10,24)`, `[24,44)`, one global triplet record `[44,50)` (3 actions, padding, checksum), redo `[50,70)` (20 bytes), commit `[70,72)`. Total **72**. That triplet supplies one long and one alternate up/down mapping shared across all profiles, zones and Fn states; ordinary tap/up/down retain their existing independent assignments. It offers three independent advanced assignments, rather than v1's aliases. It cannot also supply distinct advanced Fn mappings: the six-action global record needs 8 instead of 6 bytes, giving 74.

The capacity test proves these size bounds and round trips, including all legal boundary ranks and rejection of out-of-range encoded values. It does not prove a C implementation's RAM/flash cost, a migration or rollback procedure, or raw-write durability. Encoding up to a 141-bit value also needs bounded multiword arithmetic; assuming native 64-bit arithmetic suffices would be wrong. Extending beyond 150 action IDs requires recalculating capacity and versioning the vocabulary.

Reject this repack for the first release. All three old profile encodings change, the third moves from offset 26 to 24, and its destination overlaps old records. The new global record overwrites part of the old third record and journal. A final-state codec is not an interruption-safe migration. One 20-byte redo cannot simply back up the old 22-byte largest record; an explicit phased loader/commit format or a verified external restore route would be required. Old schema-4 firmware would also interpret overlapping data incorrectly unless a new state/schema fence is established, and its replay runs before legacy loading. No safe in-place forward/reverse migration is claimed. If independent advanced mappings become mandatory, open a separate repack/migration implementation gate around this exact three-global-action scope; do not expand into per-zone promises.

An additional region is an alternative only after proving physical ownership, logical-to-physical translation, all OEM read/write/erase paths, separation from keymap/macros/radio state, factory-reset behavior, endurance and failure granularity on the exact pinned model. Extra bytes would need their own schema/model identity, integrity and journal, and a cross-region commit design if one UI save changes both regions. This research found no qualifying region. Do not spend the apparent eight spare bytes on 68/100 until an intentionally different product contract and protection audit exists.

## Atomicity contract and limits of the current implementation

For a serialized whole-profile save, the existing implementation does this:

1. Replay a previous valid committed redo before any new save/selection.
2. Clear commit `[70,72)` and verify readback.
3. Write and read back the full 22-byte zero-padded redo in two-byte units.
4. Publish the two-byte commit tag: high bit set, slot in bits 0–1, activate in bit 2, 12-bit checksum-derived fingerprint in bits 3–14.
5. Replay validates the fingerprint and target record checksum/values, then copies the target's 8/16/22 bytes to its home location.
6. Write state (saved flag and optional active slot), verify, then clear commit and verify.

**The commit-tag write is the logical commit point**, conditional on all preceding redo writes being durable. Before it, no home record is changed. After it, recovery must roll forward, possibly repeating home/state writes; it cannot promise that a failed call left the old persistent setting unchanged. Clearing the marker after the home/state writes completes cleanup, not the transaction's first commit. Only publish new live RAM settings after storage recovery/save succeeds; reset contact/armed state when applying.

The host model checks this contract under the following explicit assumptions:

* A raw aligned two-byte write is old-or-new atomic and durable before success returns. A failed write in this model changes nothing. Power loss does not alter unrelated bytes or previously acknowledged writes.
* Raw read success returns current data, and operations occur in program order. Every storage call is serialized, including key-triggered profile selection and host saves.
* Recovery runs before mappings are used or a new mutation is allowed. Recognizer state is not persisted.
* The image starts in a valid supported state and failures are interruptions of writes, not arbitrary data corruption or malicious modification.

The declarations of `A_RAW_WRITE` / `A_RAW_READ` and readback comparisons do not establish those guarantees. A two-byte logical update may cause an OEM page rewrite/compaction. Torn commit or state words and failure affecting an erase unit invalidate the proof. A CRC can detect many faults but is probabilistic: the commit fingerprint is only 12 bits, profiles retain only 16 checksum bits, and state has no checksum. Do not quote `1/4096` as a universal corruption guarantee or rely on a checksum as authentication. This layout cannot be called power-loss-safe on hardware until the underlying persistence contract is established and fault-tested.

Integration must address these existing gaps without claiming this ADR implemented fixes:

* `initialize()` ignores `nv_load()` failure; retain a recovery/error state and block mutation instead of treating IO failure as a fresh default configuration.
* `nv_state()` currently conflates read failure/unknown state with empty state. Distinguish supported-empty, recognized legacy, unknown-schema and IO failure before allowing initialization or migration.
* `nv_load()` can default an invalid saved profile, and `replay()` ignores an invalid nonzero commit. Surface corruption/unknown state and require recovery; do not silently overwrite evidence with defaults.
* After any ambiguous save failure, replay/resolve the pending commit before an early no-op return or another selection. In particular, `select_profile()` currently returns immediately when the requested profile is already active in RAM, before `nv_select()` can replay an uncertain activation.
* The current native save error says the previous assignment remains active. That can describe the immediate RAM state, but must not imply the old data is still durable after a commit-tag write. Report “save outcome unconfirmed” until a recovery-aware read resolves it.

If the raw guarantee cannot be proved, v1 can remain a host-tested engine/storage prototype. The scope recommendation does not authorize release or physical firmware installation.

## Migration, rollback and old-client protection

**Existing schema 4:** no migration. Read every saved profile, active slot and saved mask; preserve all raw profile bytes. Merely enabling the new engine must not rewrite mappings. Runtime arming does not write EEPROM. Every subsequent save uses the same compact format and journal. Profiles without a saved bit retain defaults; do not auto-save or auto-import host cached profiles during the upgrade.

**Recognized older schemas:** MODEL84's existing legacy path recognizes two 36-byte schema-3 banks. Existing migration first copies bank 1 to bank 0 when necessary, preserving a recoverable old bank outside the new redo until commit, then journals the loaded profile into its slot. This migrates the one legacy profile; it cannot recover three profiles that the old schema never stored. The host model exercises both old banks, all three zone counts and every modeled write cut during first migration/save. The MODEL68-only schema-2 40-byte-bank path is outside that test and must not be claimed validated. Treat legacy migration as a distinct prerequisite; do not mix it with speculative new encodings.

**Rollback to the inspected schema-4 runtime:** same state word, records, action IDs, addresses and commit format; saved profiles/keymaps require no reverse conversion. Resolve pending redo before a controlled downgrade and export all saved profiles with model/schema metadata. The older engine loses long/double behavior, retaining the original tap/swipe/Fn assignments. Firmware transport/install safety remains outside this storage design. Rollback further to schema 3, OEM firmware or another unknown EEPROM layout is **not** covered by this compatibility claim; retain a verified model-specific backup/restore procedure. A schema-3 reader cannot reconstruct all three schema-4 profiles.

**Old desktop client:** retaining the format does not by itself protect against a client that understands only up/tap/down and imports stale cached profiles. Protect mutations in firmware, not only by hiding controls in the new UI. The baseline accepts `LFT` request type 2, op 1 (stage), 2/5 (save), and 4 (select), with response ABI 3 / `TC2`. A new gesture runtime must explicitly intercept and reject those legacy mutation operations before any side effect. Legacy reads (ops 0/3) may remain available. Continue skipping all 72 protected bytes for generic keymap reads/writes, and audit reset/bulk paths before claiming they cannot bypass that wrapper. Rejecting old touch commands does not prevent a client from replacing the firmware; no such protection is claimed.

Use a distinct negotiated gesture protocol namespace and semantic ABI; for example reserve `0x18,'F','G','2'` with request type 3 and a separate response identity (the suggested namespace needs integration ownership, not blind forwarding into the OEM parser). Discover it through a known read-only `LFT` op-0 request, marking currently ignored request bytes 30–31 as `'F','G'`. The inspected baseline ignores those request bytes and returns ABI 3 / `TC2`; new firmware can answer that marked probe with a distinct capability identity (proposed ABI 4 / `TC3`). Send new namespace commands only after that positive discovery. Preserve ordinary unmarked legacy reads if compatibility is desired. Verify this probe on every supported baseline; do not assume other firmware safely ignores it.

The new capability reply must state storage schema 4, mapping policy `fn-alias-v1`, 3 profiles, 2 banks, 150 valid actions, 0 independent advanced slots, supported gestures, firmware timing policy and recovery status. Old `flow_touch_match` requires `LFT`, reply type `0x81`, ABI 3 and `TC2`; a new reply must not accidentally satisfy it. A protocol-only UI update or incrementing a version byte without rejecting old writes is insufficient.

## Proposed staged host transaction protocol

This is a required integration contract, not code in this spike. Keep one outstanding touch mutation per device. New commands must fit segmented 32-byte reports; do not expand the 72-byte persistent layout to store host tokens.

1. **CAPS / GET snapshot:** verify model, semantic ABI, exact mapping policy and recovery status. Read both banks coherently for the chosen slot, saved mask and active slot. Use a RAM generation tied to the current connection/session to detect intervening changes; do not mistake it for a durable revision or assume an unprovided device RNG. Refuse writes until storage is recovered. A reconnect discards prior staging and requires a new handshake/snapshot.
2. **BEGIN:** fresh nonzero transaction token, device/session identity, expected current generation, target profile/zone count, and activate/keep-active intent. Reserve the sole staging owner and a two-second absolute deadline. No persistent write and no live action change. A busy, stale or unknown-ABI request fails without resetting a different transaction's staging.
3. **STAGE bank 0 and bank 1:** include the same token/owner, slot and boundaries. Nine 9-bit action IDs fit the existing eleven action-payload bytes in each report. Require both banks, matching metadata, valid action IDs and bounds. Exact duplicate fragments are idempotent; conflicting duplicates are rejected. Do not silently replace a partial transaction when an unrelated token arrives.
4. **COMMIT:** verify owner/token, deadline, complete bank mask, expected generation and intended snapshot fingerprint. Recheck storage and serialize against every profile mutation. Pack the entire target profile, clear/write redo, publish tag, replay, and update live RAM only after persistence succeeds. Block/cancel gesture contacts during the transition. For keep-active, retain the existing contract: editing the currently active profile updates it live; editing another profile leaves the active selection unchanged.
5. **Reply / readback:** return the transaction token, resulting generation, saved mask, active slot and verified profile fingerprint. Read back both banks and relevant boundaries before declaring “saved onboard.” A non-activating save acknowledges the saved target and unchanged active slot separately. A durable commit discovered by recovery counts as the new configuration even if the original reply was lost.
6. **ABORT / timeout / disconnect:** discard uncommitted RAM staging and preserve persistent state. Once the redo tag is committed, ABORT cannot undo it; roll forward, then offer an explicit separate save of the previous configuration if requested.

A lost COMMIT reply means unknown outcome, not automatic failure or automatic retry. Reconnect/resolve and compare the full desired profile with the recovered saved target and active slot. A volatile recent-token cache can replay a response during the same session, but there is no room allocated for a persistent transaction ID; exactly-once host operations across reboot are not promised. Profile selection is an explicit serialized state-word transaction; it is not a shortcut around pending redo. A batch changing all three profiles is three profile transactions with visible partial completion, not one all-or-nothing operation. Do not pretend that staging all profiles in RAM makes the whole batch durable atomically.

## Verification and open gates

Reproduce from the repository root:

```
python3 tests/gesture-storage-capacity.py
cc -std=c11 -O1 -g -fsanitize=address,undefined tests/gesture-storage-model.c -o /tmp/flow-18h-gesture-storage-model
/tmp/flow-18h-gesture-storage-model
```

Observed in this spike: capacity checks and **5004** experimental radix round trips passed; **2512** cases against the actual included `touch-storage.inc` passed under AddressSanitizer/UndefinedBehaviorSanitizer. Those cases cover all 150 action IDs in each profile size, all 1596 legal three-zone boundary pairs, save cuts for all slots and activation modes, repeated interrupted replay, selection cuts, and schema-3 migration from either bank for each zone count. An additional deliberately torn state-word example confirms the limit: a bit mixture of active slot 2 and intended slot 1 can select slot 0 and pass state validation. This is a demonstrated counterexample outside the atomic-write model, not a safety claim for torn words. Non-protected bytes are checked unchanged during persistence operations. This is source-level evidence under the listed failure model, not firmware compilation, a protocol test, every possible data value/cut sequence, flash wear testing, or hardware acceptance. Host mocks duplicate the runtime's action-validation/default rules; they do not execute the ARM gesture runtime.

Before release: (1) user accepts the explicit Fn-sharing product scope; (2) integration implements the protocol fence/recovery states and checks the bounded `Touch` SRAM plus link size on every model; (3) pinned OEM persistence atomicity, durability, reset and wrapper coverage are established; (4) device tests validate gestures, settings retention and interrupted-save recovery. All remain open. Independent globally shared mappings have a demonstrated capacity alternative, but their migration/rollback is a separate unresolved gate. No guessed storage, automatic conversion, hardware readiness or user approval is implied.

Provenance: prepared in the dedicated T3 research child for flow-18h from the source baseline above, using shell reads, pure Python arithmetic/codec checks, and a C host model with compiler sanitizers. No independent reviewer was invoked; no hardware verification or user acceptance occurred in this child. The coordinating thread retains product and integration decisions.
