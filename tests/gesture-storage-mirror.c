/* Counterexample harness against the included legacy storage helper.
 * Raw reads observe RAM. A failed raw write changes RAM but not backing bytes.
 * This models the identified mirror-first behavior, not complete SPI execution.
 * Expected result demonstrates missing durability; it is not a passing save.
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
static u8 memory[4096], physical[4096];
static int writes, fail_write;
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
    memcpy(memory + offset, buffer, length);
    writes++;
    if (fail_write)
        return 0;
    memcpy(physical + offset, buffer, length);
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

int main(void) {
    memset(memory, 0, sizeof memory);
    memset(physical, 0, sizeof physical);
    const u8 desired[2] = {0x11, 0x22};
    u32 address = address_of(0);
    fail_write = 1;
    assert(!nv_write_bytes(desired, 0, 2));
    assert(memory[address] == desired[0] && memory[address + 1] == desired[1]);
    assert(physical[address] == 0 && physical[address + 1] == 0);
    int attempted = writes;
    fail_write = 0;
    assert(nv_write_bytes(desired, 0, 2));
    assert(writes == attempted); /* Same-data mirror comparison skips backing IO. */
    assert(physical[address] == 0 && physical[address + 1] == 0);
    memcpy(memory, physical, sizeof memory); /* Reboot reload, not a hardware read. */
    assert(memory[address] != desired[0] && memory[address + 1] != desired[1]);
    puts("Confirmed legacy counterexample: changed RAM after failed write; identical retry reports "
         "success without backing IO; reboot loses value. Host mirror model only, no physical "
         "durability claim.");
    return 0;
}
