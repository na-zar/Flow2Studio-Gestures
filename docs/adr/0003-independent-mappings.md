# ADR 0003: fully independent mappings, with persistence as an evidence gate

Date: 2026-12-05. Product decision accepted; physical storage architecture open.

## Decision

The user explicitly chose: "i want fully independent mappings, let's do it
properly". This rejects ADR 0002's proposed Fn-sharing release scope.

Keep all three profiles, their independent boundaries, and separate normal/Fn
contexts. Each zone/context has six assignments: tap, long press, ordinary up,
ordinary down, alternate up, alternate down. Double tap arms the alternate
swipe pair; it is not an alias to the physical Fn bank. Across one-, two-, and
three-zone profiles there are 72 action assignments. Do not silently reduce
profiles, vocabulary, Fn independence, or advanced mappings to fit storage.

Gesture recognition and mapping resolution remain separate. Profile, zone,
physical Fn and selected swipe bank must remain latched for a contact. Keep
repeat/scroll/macro execution policy explicit; a recognition event is not a
replacement for the existing executor's contact lifecycle.

## Capacity and ownership

The existing 84-key reservation is 72 distributed protected bytes, fully used
by schema 4. The comparable expanded whole-profile records plus redo require
126 bytes. That is a bound for the evaluated format, not a proof that every
possible encoding or persistence algorithm is impossible in 72 bytes.

With the existing 150-action vocabulary and all legal stored boundaries, the
independent assignments have `150^72 * 71 * 1596` possible payloads. A dense
encoding needs at least 538 bits, or 68 bytes, before active-profile state,
schema identity, integrity, transaction and migration metadata. Two complete
payload snapshots need at least 136 bytes. The largest three-zone profile
alone requires at least 34 payload bytes. Compact final-state capacity is not
an interruption-safe update or migration proof.

Investigate the actual EEPROM translation, physical flash/journal ownership,
erase and program behavior, reset/bulk operations, bootloader/update footprint,
and compatibility with all preserved keymaps and macros. Normalized firmware
zero padding is not evidence of unused physical storage. A related 68-key
teardown or similar MCU part number does not establish this 84-key board.

Any additional region needs provenance, pinned-image evidence and a complete
ownership/reachability analysis. Keep uncertain firmware material local. Public
reports and scripts may contain authored logic, offsets and hashes; no copied
OEM firmware or machine-byte patches belong in the source repository.

## Delivery while storage is investigated

- Implement a portable independent configuration/action resolver and host codec
  with exact bounds, legacy expansion, validation, round trips and isolation
  tests. A host/wire format is not an EEPROM allocation.
- Let the explicit offline UI preview model independent mappings and preserve
  every value across profile, zone and Fn navigation. It must not silently
  fall back to legacy three-action serialization.
- Define capability/version negotiation before native integration. New mappings
  require a positive independent-mapping capability, the complete supported
  shape, a recovered storage state, device identity and coherent revisions.
  Legacy mutation commands must not silently overwrite expanded settings.
- Design transaction, interruption, migration and rollback behavior against the
  established storage contract. Simulations must state atomicity, durability
  and erase assumptions; unknown/corrupt storage must fail closed.
- Keep live onboard saves unavailable until the full path is supported. If the
  full product combination cannot be supported safely, bring concrete evidence
  and alternatives to the user. Do not choose sharing on their behalf.

## Authorization and acceptance

Research and implementation are authorized. This decision neither authorizes
attached-hardware access from tests nor firmware flashing. A concrete image,
compatibility evidence and recovery plan still require a separate informed
decision. Host/UI tests, firmware compilation, app execution and physical
acceptance remain separate evidence boundaries.
