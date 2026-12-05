/* Portable independent assignments. No executor, device IO or persistence. */
#ifndef FLOW_GESTURE_CONFIG_H
#define FLOW_GESTURE_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include "gesture-engine.h"

enum {
    GC_PROFILE_COUNT = 3,
    GC_FN_COUNT = 2,
    GC_SLOT_COUNT = 6,
    GC_ACTION_COUNT = 150,
    GC_ASSIGNMENT_COUNT = 72,
    GC_SCHEMA_VERSION = 1,
    GC_VOCABULARY_VERSION = 1,
    GC_SNAPSHOT_SIZE = 108,
    GC_LEGACY_SCHEMA = 4,
    GC_LEGACY_RECOGNIZED = 1,
    GC_LEGACY_COHERENT = 2
};
#define GC_CAPABILITY_ID UINT32_C(0x32374d49) /* LE bytes "IM72" */

/* Stable wire/UI order: tap,longPress,swipeUp,swipeDown,alternateUp,alternateDown. */
typedef enum {
    GC_TAP,
    GC_LONG_PRESS,
    GC_SWIPE_UP,
    GC_SWIPE_DOWN,
    GC_ALTERNATE_UP,
    GC_ALTERNATE_DOWN
} gc_slot;

/* Caller owns storage; use API for edits. Profiles numbered 1..3 (zone count),
 * zones 0..profile-1 and physical Fn 0..1. Actions are dense ordinals 0..149,
 * not public action IDs and not the schema-4 compact representation.
 * Flat order: profile, physical Fn, zone, slot; profile offsets 0,12,36.
 * Boundaries are legacy percentage units, not ge_sample's 1..50 positions.
 */
typedef struct {
    uint8_t active_profile, saved_mask;
    uint8_t boundaries[GC_PROFILE_COUNT][2];
    uint8_t actions[GC_ASSIGNMENT_COUNT];
} gc_config;

/* Normalized caller-verified schema-4 snapshot, NOT a raw EEPROM image.
 * provenance must be RECOGNIZED|COHERENT, attesting source identity, integrity
 * and recovery checked by the caller. These flags cannot authenticate data.
 * Legacy action order is physical Fn, zone, up/tap/down (public action IDs).
 * Only the first count*3 entries per Fn context are meaningful.
 */
typedef struct {
    uint8_t count, b1, b2;
    uint16_t actions[GC_FN_COUNT][9];
} gc_legacy_profile;
typedef struct {
    uint8_t source_schema, provenance, active_profile, saved_mask;
    gc_legacy_profile profiles[GC_PROFILE_COUNT];
} gc_legacy_snapshot;

/* Functions return 1 on success, 0 on invalid/null input. All outputs remain
 * unchanged on failure, including disabled/no-event distinction in resolve.
 * No heap, writable globals, libc or device dependencies; no thread safety.
 */
int gc_action_to_ordinal(uint16_t action, uint8_t *ordinal);
int gc_ordinal_to_action(uint8_t ordinal, uint16_t *action);
int gc_defaults(gc_config *config);
int gc_valid(const gc_config *config);
int gc_get(const gc_config *config, unsigned profile, unsigned zone, unsigned physical_fn,
           unsigned slot, uint16_t *action);
int gc_set(gc_config *config, unsigned profile, unsigned zone, unsigned physical_fn, unsigned slot,
           uint16_t action);
/* Pass the contact's latched profile and event's latched zone/physical Fn.
 * Does not infer a profile, change Fn, execute actions or apply repeat policy.
 * GE_NONE/unknown events fail; a valid disabled slot succeeds with action 0.
 */
int gc_resolve(const gc_config *config, unsigned profile, const ge_event *event, uint16_t *action);
/* Exact 108-byte HOST/WIRE snapshot, little endian, CRC32/ISO-HDLC.
 * Version/capability/vocabulary/shape/flags and every field validated.
 * No hardware transport, EEPROM allocation, recovery or transaction semantics.
 * Staging before commit also permits input/output buffer overlap.
 */
int gc_encode(const gc_config *config, uint8_t *out, size_t length);
int gc_decode(gc_config *config, const uint8_t *bytes, size_t length);
int gc_import_legacy(gc_config *config, const gc_legacy_snapshot *source);

#endif
