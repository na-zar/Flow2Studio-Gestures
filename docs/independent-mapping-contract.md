# Independent mapping configuration and snapshot contract

Work item: flow-zt5. Implements the portable configuration/resolution portion of
[ADR 0003](adr/0003-independent-mappings.md). This module has no hardware IO,
executor, native bridge, storage backend, EEPROM writes or automatic migration.
The codec is a **host/wire snapshot format**, not an implemented device protocol
or an allocation in the existing 72 protected bytes. Onboard support is unproven.

## Stable UI and firmware coordinates

Profiles use their zone counts as IDs: **1, 2, 3**. Zones are zero-based and
strictly less than that profile ID. Physical Fn contexts are **0, 1**. Each
profile/zone/Fn tuple owns these six independent slots, in this stable order:

| Slot | Canonical UI/contract name | C constant | Event kind |
| --- | --- | --- | --- |
| 0 | `tap` | `GC_TAP` | `GE_TAP` |
| 1 | `longPress` | `GC_LONG_PRESS` | `GE_LONG_PRESS` |
| 2 | `swipeUp` | `GC_SWIPE_UP` | `GE_SWIPE_UP` |
| 3 | `swipeDown` | `GC_SWIPE_DOWN` | `GE_SWIPE_DOWN` |
| 4 | `alternateUp` | `GC_ALTERNATE_UP` | `GE_ALT_SWIPE_UP` |
| 5 | `alternateDown` | `GC_ALTERNATE_DOWN` | `GE_ALT_SWIPE_DOWN` |

Flatten in profile order 1,2,3, then physical Fn, then zone, then slot. Profile
action offsets are 0,12,36. Within a profile, index is
`profileOffset + physicalFn * profile * 6 + zone * 6 + slot`.
There are exactly `(1+2+3)*2*6 = 72` stored assignments; none is an alias.
The UI should retain this complete shape when navigating profiles and Fn.

`gc_resolve(config, latchedProfile, event, &publicAction)` takes the profile
latched by the caller for the contact and the event's latched zone/physical Fn.
It reads precisely that coordinate's event slot. It never toggles Fn, infers
the opposite bank or substitutes `active_profile` for the caller's profile.
Double tap has no action slot; recognition arms the next alternate swipe.
`GE_NONE`, unknown kinds and invalid coordinates return failure with the output
unchanged. Disabled action 0 is a successful resolution. Executing actions,
including action 7 scrolling, repeat cadence, macro lifecycle, contact
cancellation and profile-switch deferral, remains the executor's responsibility.

## Representation, defaults and validation

`gc_config` is caller-owned, **80 bytes, alignment 1** on the checked host and
Cortex-M3 targets. It contains active profile (offset 0), saved-profile mask
(offset 1), three pairs of boundaries (offset 2), and 72 one-byte action
ordinals (offset 8). It has no heap or global mutable state. API calls use
16-bit public action IDs. The internal ordinal vocabulary is dense:

| Public action IDs | Internal/wire ordinals | Conversion to ordinal |
| --- | --- | --- |
| 0..7 | 0..7 | unchanged |
| 9..10 | 8..9 | ID minus 1 |
| 68..179 | 10..121 | ID minus 58 |
| 288..295 | 122..129 | ID minus 166 |
| 320..339 | 130..149 | ID minus 190 |

These are all **150** existing IDs. Public ID 8 is invalid, while ordinal 8
means public ID 9. This dense encoding differs from the old schema-4 compact
bytes, which retained a hole at 8; do not copy legacy compact bytes into it.
Conversion functions reject invalid inputs without changing their outputs.

Defaults preserve ordinary legacy actions in every zone: Fn=0 swipe up/down
is public 1/2, Fn=1 is public 9/10. Tap, long press and both alternate slots
default to disabled public 0. Active profile defaults to 1; saved mask to 0.
Boundary pairs default to (33,67), (50,75), (25,75) for profiles 1,2,3.

The active profile must be 1..3. Saved mask bits 0,1,2 represent profiles
1,2,3; other bits are rejected. An active unsaved profile is allowed, matching
legacy default/profile-selection behavior. Both boundary bytes are preserved
for every profile, even when inactive for its zone count. For each pair,
`15 <= b1 <= 85` and `30 <= b2 <= 85`; profile 3 additionally requires
`b2 >= b1 + 15`. These are the existing stored percentage units, not the
recognizer's 1..50 sample-position units. Coordinate conversion is outside
this module. Shape cannot change at runtime.

`gc_get` and `gc_set` validate the whole configuration before access. An
invalid unrelated action, boundary or state byte therefore fails closed.
All APIs return 1 for success and 0 for invalid/null input. Failed setters,
imports, encoding, decoding and scalar conversions leave outputs unchanged.
The caller must supply correctly sized, live objects/buffers and serialize
concurrent access. Staged encode/decode permits overlapping input/output.
No function promises atomicity against concurrent readers or power loss.

## Schema 1 snapshot: exactly 108 bytes

Integers below are explicitly little endian. No C struct is serialized.

| Byte offsets, inclusive | Meaning |
| --- | --- |
| 0..3 | ASCII `GCFG` |
| 4..5 | Schema version, uint16 = 1 |
| 6..7 | Total snapshot length, uint16 = 108 |
| 8..11 | Capability identity, uint32 = `0x32374d49`, ASCII `IM72` |
| 12..13 | Action vocabulary version, uint16 = 1 |
| 14 | Profile count = 3 |
| 15 | Physical Fn count = 2 |
| 16 | Slot count = 6, in the stable order above |
| 17..19 | Zone count per profile = 1,2,3 |
| 20 | Total assignment count = 72 |
| 21 | Flags = 0 |
| 22..23 | Reserved = 0,0 |
| 24 | Active profile, 1..3 |
| 25 | Saved-profile mask, 0..7 |
| 26..31 | Boundary pairs for profiles 1,2,3 |
| 32..103 | 72 ordinals in the stable flattened order above |
| 104..107 | CRC32 of bytes 0..103, uint32 little endian |

CRC is CRC-32/ISO-HDLC (IEEE): reflected polynomial `0xedb88320`, initial
`0xffffffff`, reflected processing, final XOR `0xffffffff`. Standard check:
ASCII `123456789` produces `0xcbf43926`. The default snapshot's CRC is
`0x0c955872`, stored as `72 58 95 0c`, independently checked with Python
`zlib.crc32`. CRC detects accidental corruption; it is not authentication.

The caller-supplied length must equal 108 for both encode and decode. Short,
oversized and trailing-data inputs fail. Unknown versions, capability or
vocabulary identities, mismatched shape, nonzero flags/reserved bytes, invalid
configuration and bad CRC all fail, including structurally invalid snapshots
with a correctly recomputed CRC. Decoding stages and validates all 80 bytes
before committing them. Encoding validates and stages all 108 bytes before
writing the output. Canonical encoding is deterministic, with no padding or
ignored wire bytes.

The identity specifies the snapshot's semantic capability; it does not prove
a keyboard advertises it. Device identity, positive capability negotiation,
coherent revisions, recovered storage state and transport framing are future
integration requirements. In particular, legacy commands must not silently
overwrite independent settings. Future transactional storage may consume
this codec only after actual storage ownership and durability are established.

## Explicit legacy expansion precondition

`gc_import_legacy` accepts a **normalized schema-4 snapshot of all three
profiles**. The caller must first establish recognized source/model identity,
integrity of every meaningful saved record, coherent profile/state selection
and completed recovery. The caller supplies validated defaults for unsaved
profiles, preserving a coherent complete snapshot. It must not label unknown,
corrupt, partially recovered or mixed-revision bytes as valid. No automatic
loader, recovery, source authentication or EEPROM reader is implemented here.

The normalized `gc_legacy_snapshot` requires `source_schema=4` and provenance
exactly `GC_LEGACY_RECOGNIZED | GC_LEGACY_COHERENT` (3). Missing or unknown
provenance flags and other schema numbers are rejected. The flags are an
explicit caller attestation, **not evidence the importer can independently
verify**. Raw schema-2/3 images are not accepted as complete three-profile
snapshots. Each legacy profile's `count` must match its fixed 1/2/3 slot.

Legacy arrays hold public IDs in physical-Fn/zone/up,tap,down order. Import
preserves all 36 meaningful assignments, all three profiles, active profile,
saved mask and all six boundary bytes. Unused legacy array entries outside
the profile's zone count have no semantic assignment and are ignored. New
long/alternate slots are disabled 0, even when opposite-Fn tap/swipes are
assigned. Invalid meaningful actions, counts, flags or boundaries reject the
entire import with destination unchanged, including late failures. The source
remains untouched. This is a RAM expansion operation with **zero EEPROM
writes**; it does not establish safe on-device migration or rollback.

## Verification and measured bounds

Verified 2026-12-05 with Apple clang 21.0.0 (clang-2100.4.1.1), Darwin arm64
host. The standalone test reports **1,594,535 checks** for each of `-O0`, `-O2`
and `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`, using
`-std=c11 -Wall -Wextra -Werror -pedantic`:

```sh
clang -std=c11 -Wall -Wextra -Werror -pedantic -O2 \
  tests/gesture-config.c firmware/gesture-config.c -o /tmp/gesture-config
/tmp/gesture-config
```

Host `-O0` and `-O2` were also rerun with `-ffreestanding -fno-builtin`,
passing the same check count.

Tests exercise all 72 positions against every one of 150 action IDs, isolated
changes and a simultaneous unique assignment per position, exact codec round
trips, the entire uint16 public-ID domain, every uint8 ordinal, every possible
pair of boundary bytes in every profile, all profile/mask states, current-Fn
event resolution, all single-bit wire corruptions, all alternative header
bytes with repaired CRC, every invalid ordinal at every wire position,
truncation/trailing bytes, nulls, overlapping codec buffers, defaults, explicit
legacy provenance rejection, all 36 expanded fields, disabled new fields and
unchanged destination on failure. A separately expressed CRC algorithm and
Python/zlib default golden value check the CRC definition. Clang's static
analyzer also reports no diagnostics.

Cortex-M3 object checks use these options at `-O0`, `-O2` and `-Os`:

```sh
clang --target=arm-none-eabi -mcpu=cortex-m3 -mthumb -std=c11 \
  -ffreestanding -fno-builtin -Wall -Wextra -Werror -pedantic -Os \
  -fstack-usage -c firmware/gesture-config.c -o /tmp/gesture-config-arm.o
```

`llvm-nm --undefined-only` reports no symbols at all three levels, including
no libc/AEABI helpers. `llvm-size -A` shows no `.data` or `.bss` sections.
Record-layout inspection confirms `gc_config` size/alignment 80/1,
`gc_legacy_profile` 40/2, and `gc_legacy_snapshot` 124/2. Legacy C structs are
caller-side adapters, not wire layouts.

| Cortex-M3 build | `.text` bytes | `.ARM.exidx` bytes | Largest individual stack frame |
| --- | ---: | ---: | ---: |
| `-O0` | 2814 | 128 | 168 (`gc_encode`) |
| `-O2` | 3868 | 88 | 144 (`gc_encode`) |
| `-Os` | 1506 | 80 | 144 (`gc_import_legacy`) |

Stack-frame numbers come from compiler `.su` output; nested calls require
additional stack. Encoding stages 108 bytes and decoding/import stages an
80-byte configuration. The codec is not claimed to fit the overlay's current
RAM reservation. Code size varies by toolchain/options and these are object
section sizes, not linked firmware occupancy. Scalar volatile copy stores
avoid optimized memcpy/memset synthesis; there are no writable globals.

The target objects were compiled and inspected, not run on an MCU. Host tests
do not establish native/UI integration, on-device execution, executor behavior,
onboard saves, physical gesture quality, interruption safety, EEPROM ownership,
endurance or migration/recovery guarantees. Test/build registration and the
publishable-file inventory are left to integration; this bounded change does
not edit build scripts or the distribution allowlist.
