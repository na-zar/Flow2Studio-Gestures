#include "gesture-config.h"

_Static_assert(sizeof(gc_config) == 80, "configuration layout changed");
_Static_assert(GC_ALTERNATE_DOWN + 1 == GC_SLOT_COUNT, "slot order changed");

/* Volatile scalar stores prevent loop idiom lowering to memcpy/memset even
 * in freestanding optimized builds. No struct assignment or zero aggregate.
 */
static void copy_bytes(void *out, const void *in, size_t length) {
    volatile uint8_t *dst = (volatile uint8_t *)out;
    const uint8_t *src = (const uint8_t *)in;
    for (size_t i = 0; i < length; ++i)
        dst[i] = src[i];
}

int gc_action_to_ordinal(uint16_t action, uint8_t *ordinal) {
    unsigned value;
    if (!ordinal)
        return 0;
    if (action <= 7)
        value = action;
    else if (action >= 9 && action <= 10)
        value = action - 1u;
    else if (action >= 68 && action <= 179)
        value = action - 58u;
    else if (action >= 288 && action <= 295)
        value = action - 166u;
    else if (action >= 320 && action <= 339)
        value = action - 190u;
    else
        return 0;
    *ordinal = (uint8_t)value;
    return 1;
}

int gc_ordinal_to_action(uint8_t ordinal, uint16_t *action) {
    unsigned value;
    if (!action || ordinal >= GC_ACTION_COUNT)
        return 0;
    if (ordinal <= 7)
        value = ordinal;
    else if (ordinal <= 9)
        value = ordinal + 1u;
    else if (ordinal <= 121)
        value = ordinal + 58u;
    else if (ordinal <= 129)
        value = ordinal + 166u;
    else
        value = ordinal + 190u;
    *action = (uint16_t)value;
    return 1;
}

static int boundaries_valid(unsigned profile, unsigned b1, unsigned b2) {
    return b1 >= 15 && b1 <= 85 && b2 >= 30 && b2 <= 85 && (profile != 3 || b2 >= b1 + 15);
}

int gc_valid(const gc_config *config) {
    if (!config || config->active_profile < 1 || config->active_profile > 3 ||
        (config->saved_mask & ~7u))
        return 0;
    for (unsigned p = 0; p < GC_PROFILE_COUNT; ++p)
        if (!boundaries_valid(p + 1, config->boundaries[p][0], config->boundaries[p][1]))
            return 0;
    for (unsigned i = 0; i < GC_ASSIGNMENT_COUNT; ++i)
        if (config->actions[i] >= GC_ACTION_COUNT)
            return 0;
    return 1;
}

static int index_of(unsigned profile, unsigned zone, unsigned fn, unsigned slot, unsigned *index) {
    if (profile < 1 || profile > GC_PROFILE_COUNT || zone >= profile || fn >= GC_FN_COUNT ||
        slot >= GC_SLOT_COUNT)
        return 0;
    /* Sum of preceding profile zone counts = profile*(profile-1)/2. */
    *index = 6u * profile * (profile - 1u) + (fn * profile + zone) * GC_SLOT_COUNT + slot;
    return 1;
}

int gc_defaults(gc_config *config) {
    gc_config next;
    if (!config)
        return 0;
    next.active_profile = 1;
    next.saved_mask = 0;
    for (unsigned p = 1; p <= GC_PROFILE_COUNT; ++p) {
        next.boundaries[p - 1][0] = (uint8_t)(p == 3 ? 25 : p == 2 ? 50 : 33);
        next.boundaries[p - 1][1] = (uint8_t)(p == 1 ? 67 : 75);
        for (unsigned fn = 0; fn < GC_FN_COUNT; ++fn)
            for (unsigned z = 0; z < p; ++z)
                for (unsigned slot = 0; slot < GC_SLOT_COUNT; ++slot) {
                    unsigned i;
                    (void)index_of(p, z, fn, slot, &i);
                    /* Public 9,10 become ordinals 8,9. */
                    next.actions[i] = (uint8_t)(slot == GC_SWIPE_UP     ? (fn ? 8 : 1)
                                                : slot == GC_SWIPE_DOWN ? (fn ? 9 : 2)
                                                                        : 0);
                }
    }
    copy_bytes(config, &next, sizeof next);
    return 1;
}

int gc_get(const gc_config *config, unsigned profile, unsigned zone, unsigned physical_fn,
           unsigned slot, uint16_t *action) {
    unsigned i;
    if (!action || !gc_valid(config) || !index_of(profile, zone, physical_fn, slot, &i))
        return 0;
    return gc_ordinal_to_action(config->actions[i], action);
}

int gc_set(gc_config *config, unsigned profile, unsigned zone, unsigned physical_fn, unsigned slot,
           uint16_t action) {
    unsigned i;
    uint8_t ordinal;
    if (!gc_valid(config) || !index_of(profile, zone, physical_fn, slot, &i) ||
        !gc_action_to_ordinal(action, &ordinal))
        return 0;
    config->actions[i] = ordinal;
    return 1;
}

int gc_resolve(const gc_config *config, unsigned profile, const ge_event *event, uint16_t *action) {
    unsigned slot;
    if (!event)
        return 0;
    switch (event->kind) {
    case GE_TAP:
        slot = GC_TAP;
        break;
    case GE_LONG_PRESS:
        slot = GC_LONG_PRESS;
        break;
    case GE_SWIPE_UP:
        slot = GC_SWIPE_UP;
        break;
    case GE_SWIPE_DOWN:
        slot = GC_SWIPE_DOWN;
        break;
    case GE_ALT_SWIPE_UP:
        slot = GC_ALTERNATE_UP;
        break;
    case GE_ALT_SWIPE_DOWN:
        slot = GC_ALTERNATE_DOWN;
        break;
    default:
        return 0;
    }
    return gc_get(config, profile, event->zone, event->fn, slot, action);
}

static uint32_t crc32(const uint8_t *bytes, size_t length) {
    uint32_t crc = UINT32_C(0xffffffff);
    for (size_t i = 0; i < length; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((0u - (crc & 1u)) & UINT32_C(0xedb88320));
    }
    return ~crc;
}

static uint32_t read_le(const uint8_t *bytes, unsigned count) {
    uint32_t value = 0;
    for (unsigned i = 0; i < count; ++i)
        value |= (uint32_t)bytes[i] << (8u * i);
    return value;
}

static void write_le(uint8_t *bytes, uint32_t value, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        bytes[i] = (uint8_t)(value >> (8u * i));
}

int gc_encode(const gc_config *config, uint8_t *out, size_t length) {
    uint8_t bytes[GC_SNAPSHOT_SIZE];
    if (!out || length != GC_SNAPSHOT_SIZE || !gc_valid(config))
        return 0;
    bytes[0] = 'G';
    bytes[1] = 'C';
    bytes[2] = 'F';
    bytes[3] = 'G';
    write_le(bytes + 4, GC_SCHEMA_VERSION, 2);
    write_le(bytes + 6, GC_SNAPSHOT_SIZE, 2);
    write_le(bytes + 8, GC_CAPABILITY_ID, 4);
    write_le(bytes + 12, GC_VOCABULARY_VERSION, 2);
    bytes[14] = GC_PROFILE_COUNT;
    bytes[15] = GC_FN_COUNT;
    bytes[16] = GC_SLOT_COUNT;
    bytes[17] = 1;
    bytes[18] = 2;
    bytes[19] = 3;
    bytes[20] = GC_ASSIGNMENT_COUNT;
    bytes[21] = 0;
    bytes[22] = 0;
    bytes[23] = 0;
    bytes[24] = config->active_profile;
    bytes[25] = config->saved_mask;
    for (unsigned p = 0; p < GC_PROFILE_COUNT; ++p)
        for (unsigned b = 0; b < 2; ++b)
            bytes[26 + p * 2 + b] = config->boundaries[p][b];
    for (unsigned i = 0; i < GC_ASSIGNMENT_COUNT; ++i)
        bytes[32 + i] = config->actions[i];
    write_le(bytes + 104, crc32(bytes, 104), 4);
    copy_bytes(out, bytes, sizeof bytes);
    return 1;
}

int gc_decode(gc_config *config, const uint8_t *bytes, size_t length) {
    gc_config next;
    if (!config || !bytes || length != GC_SNAPSHOT_SIZE)
        return 0;
    if (bytes[0] != 'G' || bytes[1] != 'C' || bytes[2] != 'F' || bytes[3] != 'G' ||
        read_le(bytes + 4, 2) != GC_SCHEMA_VERSION || read_le(bytes + 6, 2) != GC_SNAPSHOT_SIZE ||
        read_le(bytes + 8, 4) != GC_CAPABILITY_ID ||
        read_le(bytes + 12, 2) != GC_VOCABULARY_VERSION || bytes[14] != GC_PROFILE_COUNT ||
        bytes[15] != GC_FN_COUNT || bytes[16] != GC_SLOT_COUNT || bytes[17] != 1 ||
        bytes[18] != 2 || bytes[19] != 3 || bytes[20] != GC_ASSIGNMENT_COUNT || bytes[21] ||
        bytes[22] || bytes[23] || read_le(bytes + 104, 4) != crc32(bytes, 104))
        return 0;
    next.active_profile = bytes[24];
    next.saved_mask = bytes[25];
    for (unsigned p = 0; p < GC_PROFILE_COUNT; ++p)
        for (unsigned b = 0; b < 2; ++b)
            next.boundaries[p][b] = bytes[26 + p * 2 + b];
    for (unsigned i = 0; i < GC_ASSIGNMENT_COUNT; ++i)
        next.actions[i] = bytes[32 + i];
    if (!gc_valid(&next))
        return 0;
    copy_bytes(config, &next, sizeof next);
    return 1;
}

int gc_import_legacy(gc_config *config, const gc_legacy_snapshot *source) {
    gc_config next;
    if (!config || !source || source->source_schema != GC_LEGACY_SCHEMA ||
        source->provenance != (GC_LEGACY_RECOGNIZED | GC_LEGACY_COHERENT))
        return 0;
    (void)gc_defaults(&next);
    next.active_profile = source->active_profile;
    next.saved_mask = source->saved_mask;
    for (unsigned p = 1; p <= GC_PROFILE_COUNT; ++p) {
        const gc_legacy_profile *old = &source->profiles[p - 1];
        if (old->count != p)
            return 0;
        next.boundaries[p - 1][0] = old->b1;
        next.boundaries[p - 1][1] = old->b2;
        for (unsigned fn = 0; fn < GC_FN_COUNT; ++fn)
            for (unsigned z = 0; z < p; ++z) {
                if (!gc_set(&next, p, z, fn, GC_TAP, old->actions[fn][z * 3 + 1]) ||
                    !gc_set(&next, p, z, fn, GC_SWIPE_UP, old->actions[fn][z * 3]) ||
                    !gc_set(&next, p, z, fn, GC_SWIPE_DOWN, old->actions[fn][z * 3 + 2]))
                    return 0;
            }
    }
    if (!gc_valid(&next))
        return 0;
    copy_bytes(config, &next, sizeof next);
    return 1;
}
