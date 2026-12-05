/* Host-only contract checks; no devices, raw storage or OEM dependencies.
 * cc -std=c11 -Wall -Wextra -Werror -O2 tests/gesture-config.c \
 *    firmware/gesture-config.c -o /tmp/gesture-config && /tmp/gesture-config
 */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/gesture-config.h"

static unsigned checks;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        assert(x);                                                                                 \
        ++checks;                                                                                  \
    } while (0)

/* Independent specification in public-ID order, not production conversion. */
static int public_valid(unsigned id) {
    return (id <= 10 && id != 8) || (id >= 68 && id <= 179) || (id >= 288 && id <= 295) ||
           (id >= 320 && id <= 339);
}
static unsigned public_at(unsigned ordinal) {
    unsigned count = 0;
    for (unsigned id = 0; id <= 339; ++id)
        if (public_valid(id) && count++ == ordinal)
            return id;
    assert(0);
    return 0;
}
static unsigned offset(unsigned p, unsigned z, unsigned fn, unsigned slot) {
    const unsigned start[] = {0, 12, 36};
    return start[p - 1] + fn * p * 6 + z * 6 + slot;
}
static uint16_t get(const gc_config *c, unsigned p, unsigned z, unsigned fn, unsigned slot) {
    uint16_t id = 65535;
    CHECK(gc_get(c, p, z, fn, slot, &id));
    return id;
}
static void roundtrip(const gc_config *c) {
    gc_config result;
    uint8_t a[GC_SNAPSHOT_SIZE], b[GC_SNAPSHOT_SIZE];
    CHECK(gc_encode(c, a, sizeof a));
    memset(&result, 0xa5, sizeof result);
    CHECK(gc_decode(&result, a, sizeof a));
    CHECK(memcmp(c, &result, sizeof result) == 0);
    CHECK(gc_encode(&result, b, sizeof b));
    CHECK(memcmp(a, b, sizeof a) == 0);
}
static void rejected_wire(const uint8_t *b, size_t length) {
    gc_config out, before;
    memset(&out, 0xa5, sizeof out);
    before = out;
    CHECK(!gc_decode(&out, b, length));
    CHECK(memcmp(&out, &before, sizeof out) == 0);
}
/* Independent MSB-first CRC algorithm, reversed byte bits, IEEE polynomial. */
static uint32_t reflect(uint32_t value, unsigned bits) {
    uint32_t result = 0;
    for (unsigned i = 0; i < bits; ++i) {
        result = (result << 1) | (value & 1);
        value >>= 1;
    }
    return result;
}
static uint32_t reference_crc(const uint8_t *b, size_t length) {
    uint32_t value = UINT32_MAX;
    for (size_t i = 0; i < length; ++i) {
        value ^= reflect(b[i], 8) << 24;
        for (unsigned j = 0; j < 8; ++j)
            value = (value << 1) ^ ((value & UINT32_C(0x80000000)) ? UINT32_C(0x04c11db7) : 0);
    }
    return ~reflect(value, 32);
}
static void repair_crc(uint8_t *b) {
    uint32_t crc = reference_crc(b, 104);
    for (unsigned i = 0; i < 4; ++i)
        b[104 + i] = (uint8_t)(crc >> (i * 8));
}

static void test_vocabulary(void) {
    unsigned ordinal = 0;
    for (unsigned id = 0; id <= UINT16_MAX; ++id) {
        uint8_t compact = 0xff;
        CHECK(gc_action_to_ordinal((uint16_t)id, &compact) == public_valid(id));
        if (public_valid(id)) {
            uint16_t restored = 0xffff;
            CHECK(compact == ordinal++);
            CHECK(gc_ordinal_to_action(compact, &restored));
            CHECK(restored == id);
        } else
            CHECK(compact == 0xff);
    }
    CHECK(ordinal == 150);
    for (unsigned v = 0; v <= UINT8_MAX; ++v) {
        uint16_t id = 0xffff;
        CHECK(gc_ordinal_to_action((uint8_t)v, &id) == (v < 150));
        CHECK(id == (v < 150 ? public_at(v) : 0xffff));
    }
    CHECK(!gc_action_to_ordinal(0, NULL));
    CHECK(!gc_ordinal_to_action(0, NULL));
}

static void test_defaults_and_isolation(void) {
    gc_config base, c;
    unsigned positions = 0;
    CHECK(gc_defaults(&base));
    CHECK(gc_valid(&base));
    CHECK(sizeof base == 80);
    CHECK(base.active_profile == 1 && base.saved_mask == 0);
    CHECK(base.boundaries[0][0] == 33 && base.boundaries[0][1] == 67);
    CHECK(base.boundaries[1][0] == 50 && base.boundaries[1][1] == 75);
    CHECK(base.boundaries[2][0] == 25 && base.boundaries[2][1] == 75);
    for (unsigned p = 1; p <= 3; ++p)
        for (unsigned fn = 0; fn < 2; ++fn)
            for (unsigned z = 0; z < p; ++z)
                for (unsigned s = 0; s < 6; ++s) {
                    unsigned i = offset(p, z, fn, s);
                    unsigned expected = s == GC_SWIPE_UP     ? (fn ? 9 : 1)
                                        : s == GC_SWIPE_DOWN ? (fn ? 10 : 2)
                                                             : 0;
                    CHECK(get(&base, p, z, fn, s) == expected);
                    CHECK(i == positions++);
                    for (unsigned ordinal = 0; ordinal < 150; ++ordinal) {
                        c = base;
                        CHECK(gc_set(&c, p, z, fn, s, (uint16_t)public_at(ordinal)));
                        CHECK(get(&c, p, z, fn, s) == public_at(ordinal));
                        for (unsigned j = 0; j < 72; ++j)
                            CHECK(c.actions[j] == (j == i ? ordinal : base.actions[j]));
                        CHECK(memcmp(&c, &base, 8) == 0);
                        roundtrip(&c);
                    }
                }
    CHECK(positions == 72);
    /* All 72 live at once, unique IDs, independently resolved in each Fn. */
    c = base;
    for (unsigned p = 1; p <= 3; ++p)
        for (unsigned fn = 0; fn < 2; ++fn)
            for (unsigned z = 0; z < p; ++z)
                for (unsigned s = 0; s < 6; ++s)
                    CHECK(gc_set(&c, p, z, fn, s, (uint16_t)public_at(offset(p, z, fn, s))));
    const uint8_t events[] = {GE_TAP,        GE_LONG_PRESS,   GE_SWIPE_UP,
                              GE_SWIPE_DOWN, GE_ALT_SWIPE_UP, GE_ALT_SWIPE_DOWN};
    for (unsigned p = 1; p <= 3; ++p)
        for (unsigned fn = 0; fn < 2; ++fn)
            for (unsigned z = 0; z < p; ++z)
                for (unsigned s = 0; s < 6; ++s) {
                    ge_event event = {events[s], (uint8_t)z, (uint8_t)fn};
                    uint16_t id = 0xffff;
                    CHECK(gc_resolve(&c, p, &event, &id));
                    CHECK(id == public_at(offset(p, z, fn, s)));
                    /* Opposite Fn tap/up/down are distinct from advanced slots. */
                    if (s == GC_LONG_PRESS || s >= GC_ALTERNATE_UP)
                        CHECK(id != get(&c, p, z, fn ^ 1, s == GC_LONG_PRESS ? GC_TAP : s - 2));
                }
    roundtrip(&c);
    for (unsigned mask = 0; mask < 8; ++mask)
        for (unsigned p = 1; p <= 3; ++p) {
            c.active_profile = (uint8_t)p;
            c.saved_mask = (uint8_t)mask;
            roundtrip(&c);
        }
}

static void bad_access(gc_config *c, unsigned p, unsigned z, unsigned fn, unsigned s) {
    gc_config before = *c;
    uint16_t id = 0xdead;
    CHECK(!gc_get(c, p, z, fn, s, &id));
    CHECK(id == 0xdead);
    CHECK(!gc_set(c, p, z, fn, s, 68));
    CHECK(memcmp(c, &before, sizeof before) == 0);
}
static void test_validation(void) {
    gc_config c, before;
    CHECK(gc_defaults(&c));
    before = c;
    const unsigned bad[] = {3, 4, 255, 256, UINT_MAX};
    bad_access(&c, 0, 0, 0, 0);
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        if (bad[i] > 3)
            bad_access(&c, bad[i], 0, 0, 0);
        bad_access(&c, 3, bad[i], 0, 0);
        bad_access(&c, 3, 0, bad[i], 0);
        if (bad[i] >= 6)
            bad_access(&c, 3, 0, 0, bad[i]);
    }
    bad_access(&c, 1, 1, 0, 0);
    bad_access(&c, 2, 2, 0, 0);
    bad_access(&c, 1, 0, 2, 0);
    bad_access(&c, 1, 0, 0, 6);
    for (unsigned id = 0; id <= UINT16_MAX; ++id)
        if (!public_valid(id)) {
            CHECK(!gc_set(&c, 1, 0, 0, GC_TAP, (uint16_t)id));
            CHECK(memcmp(&c, &before, sizeof c) == 0);
        }
    uint16_t action = 0xbeef;
    CHECK(!gc_defaults(NULL));
    CHECK(!gc_valid(NULL));
    CHECK(!gc_get(NULL, 1, 0, 0, 0, &action));
    CHECK(action == 0xbeef);
    CHECK(!gc_get(&c, 1, 0, 0, 0, NULL));
    CHECK(!gc_set(NULL, 1, 0, 0, 0, 0));
    CHECK(!gc_resolve(&c, 1, NULL, &action));
    for (unsigned kind = 0; kind <= 255; ++kind) {
        ge_event e = {(uint8_t)kind, 0, 0};
        if (kind == GE_NONE || kind > GE_ALT_SWIPE_DOWN) {
            CHECK(!gc_resolve(&c, 1, &e, &action));
            CHECK(action == 0xbeef);
        }
    }
    ge_event e = {GE_LONG_PRESS, 0, 0};
    CHECK(gc_resolve(&c, 1, &e, &action));
    CHECK(action == 0);
    e.fn = 2;
    action = 0xbeef;
    CHECK(!gc_resolve(&c, 1, &e, &action));
    CHECK(action == 0xbeef);
    e.fn = 0;
    e.zone = 1;
    CHECK(!gc_resolve(&c, 1, &e, &action));
    CHECK(action == 0xbeef);
    e.zone = 0;
    CHECK(!gc_resolve(&c, 0, &e, &action));
    CHECK(action == 0xbeef);
    CHECK(!gc_resolve(&c, 1, &e, NULL));
    for (unsigned v = 0; v <= 255; ++v) {
        c = before;
        c.active_profile = (uint8_t)v;
        CHECK(gc_valid(&c) == (v >= 1 && v <= 3));
        c = before;
        c.saved_mask = (uint8_t)v;
        CHECK(gc_valid(&c) == (v <= 7));
    }
    for (unsigned p = 1; p <= 3; ++p)
        for (unsigned b1 = 0; b1 <= 255; ++b1)
            for (unsigned b2 = 0; b2 <= 255; ++b2) {
                c = before;
                c.boundaries[p - 1][0] = (uint8_t)b1;
                c.boundaries[p - 1][1] = (uint8_t)b2;
                int valid =
                    b1 >= 15 && b1 <= 85 && b2 >= 30 && b2 <= 85 && (p < 3 || b2 >= b1 + 15);
                CHECK(gc_valid(&c) == valid);
            }
    c = before;
    c.actions[71] = 150;
    CHECK(!gc_valid(&c));
    bad_access(&c, 1, 0, 0, 0);
    CHECK(!gc_resolve(&c, 1, &e, &action));
    CHECK(action == 0xbeef);
}

static void test_codec(void) {
    gc_config c, invalid;
    uint8_t wire[GC_SNAPSHOT_SIZE], changed[GC_SNAPSHOT_SIZE + 1], output[GC_SNAPSHOT_SIZE];
    CHECK(gc_defaults(&c));
    CHECK(gc_encode(&c, wire, sizeof wire));
    const uint8_t header[] = {'G', 'C', 'F', 'G', 1, 0, 108, 0, 'I', 'M', '7', '2',
                              1,   0,   3,   2,   6, 1, 2,   3, 72,  0,   0,   0};
    CHECK(memcmp(wire, header, sizeof header) == 0);
    /* Independently generated with Python struct.pack + zlib.crc32. */
    const uint8_t golden_crc[] = {0x72, 0x58, 0x95, 0x0c};
    CHECK(memcmp(wire + 104, golden_crc, 4) == 0);
    CHECK(reference_crc((const uint8_t *)"123456789", 9) == UINT32_C(0xcbf43926));
    CHECK(reference_crc(wire, 104) == UINT32_C(0x0c955872));
    for (unsigned i = 0; i < 72; ++i)
        CHECK(wire[32 + i] == c.actions[i]);
    for (size_t length = 0; length <= GC_SNAPSHOT_SIZE + 1; ++length)
        if (length != GC_SNAPSHOT_SIZE) {
            /* Exact allocations expose accidental reads beyond truncated input. */
            uint8_t truncated[length ? length : 1];
            memset(truncated, 0, sizeof truncated);
            memcpy(truncated, wire, length < sizeof wire ? length : sizeof wire);
            rejected_wire(truncated, length);
            memset(output, 0xa5, sizeof output);
            CHECK(!gc_encode(&c, output, length));
            for (unsigned i = 0; i < sizeof output; ++i)
                CHECK(output[i] == 0xa5);
        }
    rejected_wire(NULL, GC_SNAPSHOT_SIZE);
    CHECK(!gc_decode(NULL, wire, sizeof wire));
    CHECK(!gc_encode(&c, NULL, sizeof wire));
    memset(output, 0xa5, sizeof output);
    CHECK(!gc_encode(NULL, output, sizeof output));
    for (unsigned i = 0; i < sizeof output; ++i)
        CHECK(output[i] == 0xa5);
    /* Every individual wire bit, including every checksum bit. */
    for (unsigned i = 0; i < GC_SNAPSHOT_SIZE; ++i)
        for (unsigned bit = 0; bit < 8; ++bit) {
            memcpy(changed, wire, sizeof wire);
            changed[i] ^= (uint8_t)(1u << bit);
            rejected_wire(changed, GC_SNAPSHOT_SIZE);
        }
    /* Valid CRC cannot smuggle a different identity, shape, version or flag. */
    for (unsigned i = 0; i < 24; ++i)
        for (unsigned v = 0; v <= 255; ++v)
            if (v != wire[i]) {
                memcpy(changed, wire, sizeof wire);
                changed[i] = (uint8_t)v;
                repair_crc(changed);
                rejected_wire(changed, GC_SNAPSHOT_SIZE);
            }
    for (unsigned i = 32; i < 104; ++i)
        for (unsigned ordinal = 150; ordinal <= 255; ++ordinal) {
            memcpy(changed, wire, sizeof wire);
            changed[i] = (uint8_t)ordinal;
            repair_crc(changed);
            rejected_wire(changed, GC_SNAPSHOT_SIZE);
        }
    for (unsigned field = 0; field < 8; ++field)
        for (unsigned v = 0; v <= 255; ++v) {
            invalid = c;
            ((uint8_t *)&invalid)[field] = (uint8_t)v;
            memcpy(changed, wire, sizeof wire);
            changed[24 + field] = (uint8_t)v;
            repair_crc(changed);
            if (!gc_valid(&invalid)) {
                rejected_wire(changed, GC_SNAPSHOT_SIZE);
                memset(output, 0xa5, sizeof output);
                CHECK(!gc_encode(&invalid, output, sizeof output));
                for (unsigned i = 0; i < sizeof output; ++i)
                    CHECK(output[i] == 0xa5);
            } else
                roundtrip(&invalid);
        }
    /* Validate the paired-boundary constraint, not merely each byte's range. */
    memcpy(changed, wire, sizeof wire);
    changed[30] = 70;
    changed[31] = 84;
    repair_crc(changed);
    rejected_wire(changed, GC_SNAPSHOT_SIZE);
    invalid = c;
    invalid.actions[71] = 255;
    memset(output, 0xa5, sizeof output);
    CHECK(!gc_encode(&invalid, output, sizeof output));
    for (unsigned i = 0; i < sizeof output; ++i)
        CHECK(output[i] == 0xa5);
    /* Staging supports deliberate in-place encode/decode. */
    union {
        gc_config config;
        uint8_t bytes[GC_SNAPSHOT_SIZE];
    } overlap;
    overlap.config = c;
    CHECK(gc_encode(&overlap.config, overlap.bytes, sizeof overlap.bytes));
    CHECK(memcmp(overlap.bytes, wire, sizeof wire) == 0);
    CHECK(gc_decode(&overlap.config, overlap.bytes, sizeof overlap.bytes));
    CHECK(memcmp(&overlap.config, &c, sizeof c) == 0);
}

static gc_legacy_snapshot legacy(unsigned salt) {
    gc_legacy_snapshot s;
    /* Deliberately invalid UNUSED entries must not become live mappings. */
    memset(&s, 0xff, sizeof s);
    s.source_schema = 4;
    s.provenance = 3;
    s.active_profile = 3;
    s.saved_mask = 5;
    for (unsigned p = 1; p <= 3; ++p) {
        s.profiles[p - 1].count = (uint8_t)p;
        s.profiles[p - 1].b1 = (uint8_t)(p == 3 ? 30 : p == 2 ? 60 : 34);
        s.profiles[p - 1].b2 = (uint8_t)(p == 3 ? 80 : p == 2 ? 70 : 68);
        for (unsigned fn = 0; fn < 2; ++fn)
            for (unsigned i = 0; i < p * 3; ++i)
                s.profiles[p - 1].actions[fn][i] =
                    (uint16_t)public_at((salt + p * 17 + fn * 9 + i) % 150);
    }
    return s;
}
static void rejected_legacy(const gc_legacy_snapshot *s) {
    gc_config out, before;
    memset(&out, 0xa5, sizeof out);
    before = out;
    CHECK(!gc_import_legacy(&out, s));
    CHECK(memcmp(&out, &before, sizeof out) == 0);
}
static void test_legacy(void) {
    gc_config c;
    gc_legacy_snapshot s = legacy(0), invalid;
    CHECK(!gc_import_legacy(NULL, &s));
    rejected_legacy(NULL);
    for (unsigned salt = 0; salt < 150; ++salt) {
        s = legacy(salt);
        CHECK(gc_import_legacy(&c, &s));
        CHECK(c.active_profile == s.active_profile && c.saved_mask == s.saved_mask);
        unsigned preserved = 0, disabled = 0;
        for (unsigned p = 1; p <= 3; ++p) {
            CHECK(c.boundaries[p - 1][0] == s.profiles[p - 1].b1);
            CHECK(c.boundaries[p - 1][1] == s.profiles[p - 1].b2);
            for (unsigned fn = 0; fn < 2; ++fn)
                for (unsigned z = 0; z < p; ++z) {
                    CHECK(get(&c, p, z, fn, GC_TAP) == s.profiles[p - 1].actions[fn][z * 3 + 1]);
                    CHECK(get(&c, p, z, fn, GC_SWIPE_UP) == s.profiles[p - 1].actions[fn][z * 3]);
                    CHECK(get(&c, p, z, fn, GC_SWIPE_DOWN) ==
                          s.profiles[p - 1].actions[fn][z * 3 + 2]);
                    preserved += 3;
                    for (unsigned slot = 0; slot < 6; ++slot)
                        if (slot == GC_LONG_PRESS || slot >= GC_ALTERNATE_UP) {
                            CHECK(get(&c, p, z, fn, slot) == 0);
                            ++disabled;
                        }
                }
        }
        CHECK(preserved == 36 && disabled == 36);
        roundtrip(&c);
    }
    s = legacy(0);
    for (unsigned mask = 0; mask < 8; ++mask)
        for (unsigned p = 1; p <= 3; ++p) {
            s.saved_mask = (uint8_t)mask;
            s.active_profile = (uint8_t)p;
            CHECK(gc_import_legacy(&c, &s));
            CHECK(c.active_profile == p && c.saved_mask == mask);
            roundtrip(&c);
        }
    for (unsigned v = 0; v <= 255; ++v) {
        invalid = s;
        invalid.source_schema = (uint8_t)v;
        if (v != 4)
            rejected_legacy(&invalid);
        invalid = s;
        invalid.provenance = (uint8_t)v;
        if (v != 3)
            rejected_legacy(&invalid);
        invalid = s;
        invalid.active_profile = (uint8_t)v;
        if (v < 1 || v > 3)
            rejected_legacy(&invalid);
        invalid = s;
        invalid.saved_mask = (uint8_t)v;
        if (v > 7)
            rejected_legacy(&invalid);
    }
    for (unsigned p = 1; p <= 3; ++p) {
        for (unsigned v = 0; v <= 255; ++v)
            if (v != p) {
                invalid = s;
                invalid.profiles[p - 1].count = (uint8_t)v;
                rejected_legacy(&invalid);
            }
        invalid = s;
        invalid.profiles[p - 1].b1 = 14;
        rejected_legacy(&invalid);
        invalid = s;
        invalid.profiles[p - 1].b2 = 86;
        rejected_legacy(&invalid);
        for (unsigned fn = 0; fn < 2; ++fn)
            for (unsigned i = 0; i < p * 3; ++i) {
                invalid = s;
                invalid.profiles[p - 1].actions[fn][i] = 8;
                rejected_legacy(&invalid);
                invalid = s;
                invalid.profiles[p - 1].actions[fn][i] = 65535;
                rejected_legacy(&invalid);
            }
    }
    invalid = s;
    invalid.profiles[2].b1 = 70;
    invalid.profiles[2].b2 = 84;
    rejected_legacy(&invalid);
    CHECK(memcmp(&s, &invalid, sizeof s) != 0);
    invalid = s;
    CHECK(gc_import_legacy(&c, &s));
    CHECK(memcmp(&s, &invalid, sizeof s) == 0);
}

int main(void) {
    test_vocabulary();
    test_defaults_and_isolation();
    test_validation();
    test_codec();
    test_legacy();
    printf("Passed %u checks: 72 independent positions x 150 IDs, strict 108-byte codec, "
           "legacy expansion, unchanged outputs on failure. gc_config=%zu bytes. "
           "Host only; no hardware, persistence or executor integration.\n",
           checks, sizeof(gc_config));
    return 0;
}
