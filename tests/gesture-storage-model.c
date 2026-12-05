/* Host-only fault model of the actual storage implementation; no OEM image.
 * Every successful raw two-byte write is assumed atomic and durable. Failure
 * occurs before a write, stays latched, then reboot restores working IO.
 * This deliberately does not model torn words, erase pages or read failures.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned short u16;
#include "../firmware/touch-model-84.h"
typedef struct {
    u8 count, b1, b2;
    u16 actions[2][9];
} Config;
static struct {
    Config config, profiles[3];
    u32 nvSequence, nvBank, nvSchema, savedProfiles;
} T;
static u8 memory[4096];
static int writes, cut = -1, committed;
static unsigned cases;
static u32 address_of(u32 index) {
    static const u8 holes[] = {HOLES_VALUES};
    u32 cell = index / 2;
    return 40 + (cell / HOLES_COUNT) * POSITIONS * 2 + holes[cell % HOLES_COUNT] * 2 + (index & 1);
}
static int mock_A_RAW_READ(u32 offset, void *buffer, u32 length) {
    assert(offset <= sizeof memory && length <= sizeof memory - offset);
    memcpy(buffer, memory + offset, length);
    return 1;
}
static int mock_A_RAW_WRITE(u32 offset, const void *buffer, u32 length) {
    assert(offset <= sizeof memory && length <= sizeof memory - offset);
    if (cut >= 0 && writes >= cut)
        return 0;
    memcpy(memory + offset, buffer, length);
    writes++;
    if (offset == address_of(70) && length == 2 && (((const u8 *)buffer)[1] & 0x80))
        committed = 1;
    return 1;
}
#define FN(address, return_type, args) mock_##address
static u32 read32(const u8 *p) {
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}
static u32 bit_read(const u8 *p, u32 index) {
    u32 bit = index * 9, byte = bit / 8;
    return ((u32)p[byte] | (u32)p[byte + 1] << 8) >> (bit % 8) & 511;
}
static int action_valid(u32 id) {
    return (id <= 10 && id != 8) || (id >= 68 && id <= 179) || (id >= 288 && id <= 295) ||
           (id >= 320 && id <= 339);
}
static void defaults(volatile Config *c, u32 count) {
    c->count = count;
    c->b1 = count == 3 ? 25 : count == 2 ? 50 : 33;
    c->b2 = count > 1 ? 75 : 67;
    for (u32 m = 0; m < 2; m++)
        for (u32 z = 0; z < 3; z++) {
            c->actions[m][z * 3] = m ? 9 : 1;
            c->actions[m][z * 3 + 1] = 0;
            c->actions[m][z * 3 + 2] = m ? 10 : 2;
        }
}
static void copy_config(volatile Config *dst, const volatile Config *src) {
    dst->count = src->count;
    dst->b1 = src->b1;
    dst->b2 = src->b2;
    for (u32 m = 0; m < 2; m++)
        for (u32 i = 0; i < 9; i++)
            dst->actions[m][i] = src->actions[m][i];
}
#include "../firmware/touch-storage.inc"

static void reset_ram(void) {
    memset(&T, 0, sizeof T);
    for (u32 slot = 0; slot < 3; slot++)
        defaults(&T.profiles[slot], slot + 1);
    copy_config(&T.config, &T.profiles[0]);
}
static Config sample(u32 count, u32 salt) {
    Config c;
    defaults(&c, count);
    c.b1 = count == 3 ? 30 : count == 2 ? 60 : 33;
    c.b2 = count == 3 ? 80 : count == 2 ? 75 : 67;
    u32 valid[150], n = 0;
    for (u32 id = 0; id <= 339; id++)
        if (action_valid(id))
            valid[n++] = id;
    assert(n == 150);
    for (u32 m = 0; m < 2; m++)
        for (u32 i = 0; i < count * 3; i++)
            c.actions[m][i] = valid[(salt + m * 19 + i * 7) % 150];
    return c;
}
static int equal(const Config *a, const Config *b) {
    if (a->count != b->count || (a->count > 1 && a->b1 != b->b1) ||
        (a->count > 2 && a->b2 != b->b2))
        return 0;
    for (u32 m = 0; m < 2; m++)
        for (u32 i = 0; i < a->count * 3; i++)
            if (a->actions[m][i] != b->actions[m][i])
                return 0;
    return 1;
}
static void non_touch_unchanged(const u8 *before) {
    for (u32 address = 0; address < sizeof memory; address++)
        if (nv_index(address) < 0)
            assert(memory[address] == before[address]);
}
static void seed(Config profiles[3]) {
    memset(memory, 0x5a, sizeof memory);
    for (u32 i = 0; i < 72; i++)
        memory[address_of(i)] = 0;
    reset_ram();
    cut = -1;
    writes = 0;
    for (u32 slot = 0; slot < 3; slot++) {
        profiles[slot] = sample(slot + 1, slot * 11);
        assert(nv_save(&profiles[slot], 1));
    }
    reset_ram();
    assert(nv_load());
    assert((nv_state() & 3) == 2);
}
static void test_existing_record_bounds(void) {
    for (u32 id = 0; id <= 339; id++)
        if (action_valid(id)) {
            assert(expand_action(compact_action(id)) == id);
            for (u32 count = 1; count <= 3; count++) {
                Config c = sample(count, 0), decoded;
                for (u32 m = 0; m < 2; m++)
                    for (u32 i = 0; i < count * 3; i++)
                        c.actions[m][i] = id;
                u8 packed[22];
                profile_pack(&c, packed);
                assert(profile_unpack(&decoded, count - 1, packed));
                assert(equal(&c, &decoded));
                cases++;
            }
        }
    for (u32 b1 = 15; b1 <= 85; b1++)
        for (u32 b2 = 30; b2 <= 85; b2++)
            if (b2 >= b1 + 15) {
                Config c = sample(3, 7), decoded;
                c.b1 = b1;
                c.b2 = b2;
                u8 packed[22];
                profile_pack(&c, packed);
                assert(profile_unpack(&decoded, 2, packed));
                assert(equal(&c, &decoded));
                cases++;
            }
}
static void test_save_cuts(void) {
    Config old[3];
    seed(old);
    u8 before[4096];
    memcpy(before, memory, sizeof memory);
    for (u32 slot = 0; slot < 3; slot++)
        for (int activate = 0; activate <= 1; activate++) {
            Config next = sample(slot + 1, 99 + slot);
            memcpy(memory, before, sizeof memory);
            reset_ram();
            assert(nv_load());
            writes = 0;
            cut = -1;
            assert(nv_save(&next, activate));
            int total = writes;
            for (int boundary = 0; boundary <= total; boundary++) {
                memcpy(memory, before, sizeof memory);
                reset_ram();
                cut = -1;
                assert(nv_load());
                writes = 0;
                committed = 0;
                cut = boundary;
                (void)nv_save(&next, activate);
                int must_commit = committed;
                cut = -1;
                reset_ram();
                assert(nv_load());
                for (u32 other = 0; other < 3; other++)
                    assert(equal(&T.profiles[other],
                                 other == slot && must_commit ? &next : &old[other]));
                assert((nv_state() & 3) == (must_commit && activate ? slot : 2));
                assert(T.savedProfiles == 7);
                u8 marker[2];
                assert(nv_read_bytes(marker, 70, 2));
                assert(marker[0] == 0 && marker[1] == 0);
                non_touch_unchanged(before);
                cases++;
            }
        }
}
static void test_replay_cuts(void) {
    Config old[3];
    seed(old);
    u8 initial[4096];
    memcpy(initial, memory, sizeof memory);
    for (u32 slot = 0; slot < 3; slot++)
        for (int activate = 0; activate <= 1; activate++) {
            memcpy(memory, initial, sizeof memory);
            Config next = sample(slot + 1, 121);
            u8 bytes[22];
            profile_pack(&next, bytes);
            u32 state = nv_state();
            assert(nv_write_bytes(bytes, 48, 22));
            assert(nv_word(70, journal_tag(bytes, slot, activate)));
            u8 prepared[4096];
            memcpy(prepared, memory, sizeof memory);
            writes = 0;
            assert(replay(&state));
            int total = writes;
            for (int boundary = 0; boundary <= total; boundary++) {
                memcpy(memory, prepared, sizeof memory);
                reset_ram();
                writes = 0;
                cut = boundary;
                (void)nv_load();
                cut = -1;
                reset_ram();
                assert(nv_load());
                for (u32 other = 0; other < 3; other++)
                    assert(equal(&T.profiles[other], other == slot ? &next : &old[other]));
                assert((nv_state() & 3) == (activate ? slot : 2));
                non_touch_unchanged(initial);
                cases++;
            }
        }
}
static void test_select_cuts(void) {
    Config old[3];
    seed(old);
    u8 before[4096];
    memcpy(before, memory, sizeof memory);
    for (u32 slot = 0; slot < 3; slot++)
        for (int boundary = 0; boundary <= 1; boundary++) {
            memcpy(memory, before, sizeof memory);
            reset_ram();
            cut = -1;
            assert(nv_load());
            writes = 0;
            cut = boundary;
            (void)nv_select(slot + 1);
            cut = -1;
            reset_ram();
            assert(nv_load());
            assert((nv_state() & 3) == (boundary ? slot : 2));
            for (u32 other = 0; other < 3; other++)
                assert(equal(&T.profiles[other], &old[other]));
            non_touch_unchanged(before);
            cases++;
        }
}
static void test_v3_migration_cuts(void) {
    for (u32 bank = 0; bank < 2; bank++)
        for (u32 count = 1; count <= 3; count++) {
            memset(memory, 0x5a, sizeof memory);
            for (u32 i = 0; i < 72; i++)
                memory[address_of(i)] = 0;
            Config old = sample(count, 21), next = sample(count, 113);
            u8 record[36] = {0};
            record[0] = 'F';
            record[1] = 'T';
            record[2] = 3;
            record[3] = MODEL;
            record[4] = 37;
            record[6] = old.count;
            record[7] = old.b1;
            record[8] = old.b2;
            for (u32 i = 0; i < 18; i++)
                for (u32 bit = 0; bit < 9; bit++) {
                    u32 at = i * 9 + bit;
                    record[9 + at / 8] |= ((old.actions[i / 9][i % 9] >> bit) & 1) << (at % 8);
                }
            u32 crc = checksum(record, 30);
            for (u32 i = 0; i < 4; i++)
                record[30 + i] = crc >> (i * 8);
            record[34] = 'O';
            record[35] = 'K';
            cut = -1;
            assert(nv_write_bytes(record, bank * 36, 36));
            u8 before[4096];
            memcpy(before, memory, sizeof memory);
            reset_ram();
            assert(nv_load());
            assert(T.nvSchema == 3 && equal(&T.config, &old));
            writes = 0;
            assert(nv_save(&next, 1));
            int total = writes;
            for (int boundary = 0; boundary <= total; boundary++) {
                memcpy(memory, before, sizeof memory);
                reset_ram();
                cut = -1;
                assert(nv_load());
                writes = 0;
                cut = boundary;
                (void)nv_save(&next, 1);
                cut = -1;
                reset_ram();
                assert(nv_load());
                assert(equal(&T.config, &old) || equal(&T.config, &next));
                assert(T.savedProfiles == (1u << (count - 1)));
                non_touch_unchanged(before);
                cases++;
            }
        }
}
static void test_torn_state_counterexample(void) {
    Config old[3];
    seed(old);
    /* Outside the fault model: old active=2 (10), desired active=1 (01).
     * A torn low-byte bit mixture can become active=0 (00), still valid.
     * This deliberately demonstrates why the atomic-word premise is required.
     */
    memory[address_of(0)] = (memory[address_of(0)] & ~3u) | 0;
    reset_ram();
    assert(nv_load());
    assert(equal(&T.config, &old[0]));
    cases++;
}
int main(void) {
    test_existing_record_bounds();
    test_save_cuts();
    test_replay_cuts();
    test_select_cuts();
    test_v3_migration_cuts();
    test_torn_state_counterexample();
    printf("Passed %u source-storage cases: action/boundary round trips, all modeled "
           "save/replay/select/v3-migration cuts; keymap bytes unchanged. Also confirmed a "
           "torn-state counterexample. Atomic durable two-byte writes assumed; no hardware, "
           "torn-word safety or v2 migration proof.\n",
           cases);
    return 0;
}
