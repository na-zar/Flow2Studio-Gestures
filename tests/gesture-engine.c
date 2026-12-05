#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/gesture-engine.h"

static unsigned checks;
static void expect(ge_event e, ge_kind kind, unsigned zone, unsigned fn, int line) {
    ++checks;
    if (e.kind != kind || (kind != GE_NONE && (e.zone != zone || e.fn != fn))) {
        fprintf(stderr, "line %d: got {%u,%u,%u}, expected {%u,%u,%u}\n", line, e.kind, e.zone,
                e.fn, (unsigned)kind, zone, fn);
        assert(0);
    }
}
#define E(call, kind, zone, fn) expect((call), (kind), (zone), (fn), __LINE__)
#define S(s, t, p) E(ge_sample((s), (t), (p), 0, 0), GE_NONE, 0, 0)
#define T(s, t) E(ge_tick((s), (t), 0, 0), GE_NONE, 0, 0)

static ge_state fresh(void) {
    ge_state s = {0};
    ge_config c = ge_defaults();
    assert(ge_init(&s, &c));
    return s;
}

static void tap(ge_state *s, uint32_t at) {
    S(s, at, 25);
    S(s, at + 20, 25);
}

static void arm(ge_state *s, uint32_t at) {
    tap(s, at);
    tap(s, at + 100);
    T(s, at + 166); /* Second last = at+120; inferred release = at+166. */
}

static void held(ge_state *s, uint32_t at, uint32_t duration, ge_kind final) {
    uint32_t i;
    S(s, at, 25);
    for (i = 20; i < duration; i += 20)
        S(s, at + i, 25);
    E(ge_sample(s, at + duration, 25, 0, 0), final, 0, 0);
}

static void test_configuration(void) {
    ge_state s = fresh(), before = s;
    ge_config c = ge_defaults();
    assert(sizeof(ge_state) == 36 && sizeof(ge_config) == 12 && sizeof(ge_event) == 3);
    assert(c.gap_ms == 45 && c.double_ms == 275 && c.arm_ms == 2000);
    assert(!ge_config_valid(NULL) && !ge_init(&s, NULL));
#define BAD(field, value)                                                                          \
    do {                                                                                           \
        c = ge_defaults();                                                                         \
        c.field = (value);                                                                         \
        assert(!ge_config_valid(&c));                                                              \
        assert(!ge_init(&s, &c));                                                                  \
        assert(memcmp(&s, &before, sizeof s) == 0);                                                \
    } while (0)
    BAD(gap_ms, 0);
    BAD(gap_ms, 1001);
    BAD(tap_min_ms, 0);
    BAD(tap_min_ms, 650);
    BAD(long_ms, 45);
    BAD(long_ms, 60001);
    BAD(double_ms, 45);
    BAD(double_ms, 60001);
    BAD(arm_ms, 45);
    BAD(arm_ms, 60001);
    BAD(drift_units, 8);
    BAD(swipe_units, 0);
    BAD(swipe_units, 50);
#undef BAD
    c = ge_defaults();
    c.gap_ms = 1;
    c.tap_min_ms = 1;
    c.long_ms = c.double_ms = c.arm_ms = 2;
    c.drift_units = 0;
    c.swipe_units = 1;
    assert(ge_config_valid(&c));
    c.gap_ms = 1000;
    c.long_ms = c.double_ms = c.arm_ms = 60000;
    c.tap_min_ms = 59999;
    c.drift_units = 48;
    c.swipe_units = 49;
    assert(ge_config_valid(&c));
    c = ge_defaults();
    c.gap_ms = 10;
    c.tap_min_ms = 5;
    c.long_ms = 100;
    c.double_ms = 50;
    c.arm_ms = 200;
    c.drift_units = 2;
    c.swipe_units = 3;
    assert(ge_init(&s, &c));
    S(&s, 0, 20);
    S(&s, 5, 20);
    T(&s, 49);
    E(ge_tick(&s, 55, 0, 0), GE_TAP, 0, 0);
    S(&s, 100, 20);
    E(ge_sample(&s, 110, 23, 0, 0), GE_SWIPE_DOWN, 0, 0);
    assert(ge_init(&s, &c));
    S(&s, 0, 20);
    for (unsigned i = 10; i < 100; i += 10)
        S(&s, i, 20);
    E(ge_sample(&s, 100, 20, 0, 0), GE_LONG_PRESS, 0, 0);
}

static void test_tap_and_gap_boundaries(uint32_t base) {
    ge_state s = fresh();
    tap(&s, base);
    T(&s, base + 65); /* Gap exactly 45 is still contact. */
    T(&s, base + 66);
    T(&s, base + 294);
    E(ge_tick(&s, base + 295, 0, 0), GE_TAP, 0, 0);
    T(&s, base + 5000);
    s = fresh();
    S(&s, base, 25);
    S(&s, base + 19, 25);
    T(&s, base + 1000); /* Below minimum measured duration. */
    s = fresh();
    tap(&s, base);
    E(ge_tick(&s, base + 10000, 0, 0), GE_TAP, 0, 0);
    T(&s, base + 10001); /* Delayed tick delivers at most once. */
    s = fresh();
    S(&s, base, 25); /* One sample cannot make a tap or long press. */
    T(&s, base + 10000);
    s = fresh();
    S(&s, base, 25);
    S(&s, base + 45, 25);
    T(&s, base + 320 - 1);
    E(ge_tick(&s, base + 320, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    S(&s, base, 25);
    S(&s, base + 46, 25);
    T(&s, base + 1000); /* 46 splits two invalid one-sample contacts. */
}

static void test_long_and_silence(uint32_t base) {
    ge_state s = fresh();
    held(&s, base, 649, GE_NONE);
    T(&s, base + 650);
    T(&s, base + 694); /* Fresh ticks never make long. */
    E(ge_tick(&s, base + 924, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    held(&s, base, 650, GE_LONG_PRESS);
    S(&s, base + 650, 25);
    S(&s, base + 690, 40);
    T(&s, base + 1000);
    T(&s, base + 5000);
    s = fresh();
    tap(&s, base);
    E(ge_tick(&s, base + 650, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    held(&s, base, 640, GE_NONE);
    T(&s, base + 650); /* Threshold crossed by tick, then a live sample. */
    E(ge_sample(&s, base + 660, 25, 0, 0), GE_LONG_PRESS, 0, 0);
    s = fresh();
    held(&s, base, 640, GE_NONE);
    S(&s, base + 686, 25); /* >45 gap: this is a new contact, never long. */
    T(&s, base + 1000);    /* New second candidate absorbs first; no late tap. */
}

static void test_double_and_arm(uint32_t base) {
    ge_state s = fresh();
    arm(&s, base);
    S(&s, base + 200, 25);
    E(ge_sample(&s, base + 220, 17, 0, 0), GE_ALT_SWIPE_UP, 0, 0);
    S(&s, base + 240, 40);
    T(&s, base + 286);
    S(&s, base + 300, 25);
    E(ge_sample(&s, base + 320, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    T(&s, base + 1000);
    s = fresh();
    arm(&s, base);
    S(&s, base + 200, 25);
    E(ge_sample(&s, base + 220, 33, 0, 0), GE_ALT_SWIPE_DOWN, 0, 0);
    s = fresh();
    arm(&s, base);
    S(&s, base + 2140, 25);
    E(ge_sample(&s, base + 2165, 33, 0, 0), GE_ALT_SWIPE_DOWN, 0, 0);
    s = fresh();
    arm(&s, base);
    S(&s, base + 2140, 25);
    E(ge_sample(&s, base + 2166, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    s = fresh();
    arm(&s, base);
    T(&s, base + 2166);
    S(&s, base + 2200, 25);
    E(ge_sample(&s, base + 2220, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    s = fresh();
    tap(&s, base);
    tap(&s, base + 100);
    T(&s, base + 10000); /* Missing release tick must not extend arm. */
    S(&s, base + 10001, 25);
    E(ge_sample(&s, base + 10021, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    s = fresh();
    tap(&s, base);
    tap(&s, base + 294); /* Second starts 274 after first last: accepted. */
    T(&s, base + 360);
    S(&s, base + 400, 25);
    E(ge_sample(&s, base + 420, 17, 0, 0), GE_ALT_SWIPE_UP, 0, 0);
    s = fresh();
    tap(&s, base);
    E(ge_sample(&s, base + 295, 25, 0, 0), GE_TAP, 0, 0);
    S(&s, base + 315, 25);
    E(ge_tick(&s, base + 590, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    arm(&s, base);
    tap(&s, base + 200);
    T(&s, base + 500); /* Armed taps leave arm intact. */
    S(&s, base + 600, 25);
    E(ge_sample(&s, base + 620, 17, 0, 0), GE_ALT_SWIPE_UP, 0, 0);
    s = fresh();
    arm(&s, base);
    held(&s, base + 200, 650, GE_NONE);
    T(&s, base + 900);
    S(&s, base + 1000, 25);
    E(ge_sample(&s, base + 1020, 17, 0, 0), GE_ALT_SWIPE_UP, 0, 0);
}

static void test_second_tap_policy(void) {
    ge_state s = fresh();
    tap(&s, 0);
    held(&s, 100, 650, GE_LONG_PRESS);
    T(&s, 1000);
    S(&s, 1100, 25);
    E(ge_sample(&s, 1120, 17, 0, 0), GE_SWIPE_UP, 0, 0);
    s = fresh();
    tap(&s, 0);
    S(&s, 100, 25);
    E(ge_sample(&s, 120, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    T(&s, 1000); /* Failed double never resurrects the first tap. */
    s = fresh();
    tap(&s, 0);
    S(&s, 100, 25);
    S(&s, 119, 25);
    T(&s, 1000); /* Too-short second contact discards pair. */
    s = fresh();
    tap(&s, 0);
    held(&s, 100, 649, GE_NONE);
    T(&s, 795);
    S(&s, 800, 25);
    E(ge_sample(&s, 820, 17, 0, 0), GE_ALT_SWIPE_UP, 0, 0);
}

static void test_drift_swipe(void) {
    ge_state s = fresh();
    S(&s, 0, 25);
    S(&s, 20, 32);
    T(&s, 66);
    E(ge_tick(&s, 295, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    S(&s, 0, 25);
    S(&s, 20, 21);
    S(&s, 40, 29);
    S(&s, 60, 25);
    T(&s, 1000); /* Peak-to-peak 8 cancels tap despite net displacement zero. */
    s = fresh();
    S(&s, 0, 25);
    S(&s, 20, 21);
    S(&s, 40, 29);
    for (unsigned i = 60; i <= 660; i += 20)
        S(&s, i, 25);
    T(&s, 1000); /* Movement latch also excludes long press. */
    s = fresh();
    S(&s, 0, 25);
    S(&s, 20, 28);
    S(&s, 40, 32);
    E(ge_sample(&s, 60, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    S(&s, 80, 1);
    S(&s, 100, 50);
    T(&s, 1000);
    s = fresh();
    S(&s, 0, 50);
    E(ge_sample(&s, 0, 1, 0, 0), GE_SWIPE_UP, 0, 0);
    s = fresh();
    held(&s, 0, 640, GE_NONE);
    E(ge_sample(&s, 650, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    T(&s, 1000); /* Swipe takes precedence at long threshold. */
}

static void test_cancel_and_context(void) {
    ge_state s;
    /* Cancel before/after inferred release, at deadline, and while armed. */
    for (unsigned stage = 0; stage < 4; ++stage) {
        s = fresh();
        tap(&s, 0);
        if (stage == 1)
            T(&s, 66);
        if (stage == 2)
            T(&s, 294);
        if (stage == 3) {
            tap(&s, 100);
            T(&s, 166);
        }
        ge_cancel(&s);
        T(&s, 2000);
        T(&s, 2001);
        S(&s, 2100, 25);
        E(ge_sample(&s, 2120, 33, 0, 0), GE_SWIPE_DOWN, 0, 0);
    }
    s = fresh();
    tap(&s, 0);
    ge_cancel(&s);
    for (unsigned i = 40; i <= 1040; i += 20)
        S(&s, i, 25);
    T(&s, 2000);
    tap(&s, 2100);
    E(ge_tick(&s, 2395, 0, 0), GE_TAP, 0, 0);
    for (unsigned mode = 0; mode < 2; ++mode) {
        unsigned z = mode ? 0 : 1, f = mode ? 1 : 0;
        for (unsigned stage = 0; stage < 3; ++stage) {
            s = fresh();
            tap(&s, 0);
            if (stage == 1)
                T(&s, 66);
            if (stage == 2) {
                tap(&s, 100);
                T(&s, 166);
            }
            E(ge_tick(&s, 275, z, f), GE_NONE, z, f);
            E(ge_tick(&s, 1000, z, f), GE_NONE, z, f);
        }
        s = fresh();
        tap(&s, 0);
        E(ge_sample(&s, 40, 25, z, f), GE_NONE, z, f);
        for (unsigned i = 60; i <= 800; i += 20)
            E(ge_sample(&s, i, 25, z, f), GE_NONE, z, f);
        E(ge_tick(&s, 900, z, f), GE_NONE, z, f);
        E(ge_sample(&s, 1000, 25, z, f), GE_NONE, z, f);
        E(ge_sample(&s, 1020, 33, z, f), GE_SWIPE_DOWN, z, f);
        s = fresh();
        arm(&s, 0);
        E(ge_sample(&s, 200, 25, z, f), GE_NONE, z, f);
        E(ge_sample(&s, 220, 33, z, f), GE_NONE, z, f);
        E(ge_tick(&s, 1000, z, f), GE_NONE, z, f);
        s = fresh();
        tap(&s, 0);
        E(ge_sample(&s, 1000, 25, z, f), GE_NONE, z, f);
        E(ge_tick(&s, 2000, z, f), GE_NONE, z, f);
    }
    s = fresh();
    E(ge_sample(&s, 0, 30, 2, 1), GE_NONE, 2, 1);
    E(ge_sample(&s, 20, 22, 2, 1), GE_SWIPE_UP, 2, 1);
    s = fresh();
    E(ge_sample(&s, 0, 30, 2, 1), GE_NONE, 2, 1);
    E(ge_sample(&s, 20, 30, 2, 1), GE_NONE, 2, 1);
    E(ge_tick(&s, 295, 2, 1), GE_TAP, 2, 1);
    s = fresh();
    tap(&s, 0);
    ge_config c = ge_defaults();
    assert(ge_init(&s, &c));
    T(&s, 1000);
}

static void test_invalid_and_absent_ticks(void) {
    ge_state s;
    const uint8_t invalid[] = {0, 51, 255};
    for (unsigned i = 0; i < sizeof invalid; ++i) {
        s = fresh();
        tap(&s, 0);
        S(&s, 40, invalid[i]);
        S(&s, 60, 25);
        S(&s, 80, 33);
        T(&s, 1000);
    }
    s = fresh();
    tap(&s, 0);
    E(ge_tick(&s, 295, 3, 0), GE_NONE, 0, 0);
    T(&s, 1000);
    s = fresh();
    tap(&s, 0);
    E(ge_sample(&s, 40, 25, 0, 2), GE_NONE, 0, 0);
    T(&s, 1000);
    s = fresh();
    tap(&s, 0);
    E(ge_sample(&s, 1000, 25, 0, 0), GE_TAP, 0, 0);
    S(&s, 1020, 25);
    E(ge_tick(&s, 1295, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    tap(&s, 0);
    tap(&s, 100); /* No ticks at all before swipe. */
    S(&s, 200, 25);
    E(ge_sample(&s, 220, 17, 0, 0), GE_ALT_SWIPE_UP, 0, 0);
    s = fresh();
    held(&s, 0, 650, GE_LONG_PRESS); /* No ticks during hold. */
}

static void test_boundary_sweeps(void) {
    for (uint32_t duration = 0; duration <= 50; ++duration) {
        ge_state s = fresh();
        S(&s, 0, 25);
        if (duration)
            S(&s, duration, 25);
        E(ge_tick(&s, 1000, 0, 0), duration >= 20 && duration <= 45 ? GE_TAP : GE_NONE, 0, 0);
    }
    for (unsigned displacement = 0; displacement <= 24; ++displacement) {
        ge_state s = fresh();
        S(&s, 0, 25);
        E(ge_sample(&s, 20, (uint8_t)(25 + displacement), 0, 0),
          displacement >= 8 ? GE_SWIPE_DOWN : GE_NONE, 0, 0);
        E(ge_tick(&s, 295, 0, 0), displacement < 8 ? GE_TAP : GE_NONE, 0, 0);
    }
    for (uint32_t second = 66; second <= 310; ++second) {
        ge_state s = fresh();
        tap(&s, 0);
        E(ge_sample(&s, second, 25, 0, 0), second < 295 ? GE_NONE : GE_TAP, 0, 0);
        S(&s, second + 20, 25);
        T(&s, second + 66);
        S(&s, second + 100, 25);
        E(ge_sample(&s, second + 120, 33, 0, 0), second < 295 ? GE_ALT_SWIPE_DOWN : GE_SWIPE_DOWN,
          0, 0);
    }
    for (uint32_t now = 2160; now <= 2170; ++now) {
        ge_state s = fresh();
        arm(&s, 0);
        S(&s, now - 20, 25);
        E(ge_sample(&s, now, 33, 0, 0), now < 2166 ? GE_ALT_SWIPE_DOWN : GE_SWIPE_DOWN, 0, 0);
    }
}

static void test_armed_expiry_contact_and_metadata(void) {
    ge_state s = fresh();
    arm(&s, 0);
    /* A contact begun under the arm stays ineligible for tap/long after expiry. */
    held(&s, 2100, 650, GE_NONE);
    T(&s, 4000);
    tap(&s, 4100);
    E(ge_tick(&s, 4395, 0, 0), GE_TAP, 0, 0);
    s = fresh();
    E(ge_sample(&s, 0, 25, 2, 1), GE_NONE, 2, 1);
    for (unsigned i = 20; i < 650; i += 20)
        E(ge_sample(&s, i, 25, 2, 1), GE_NONE, 2, 1);
    E(ge_sample(&s, 650, 25, 2, 1), GE_LONG_PRESS, 2, 1);
    E(ge_tick(&s, 1000, 2, 1), GE_NONE, 2, 1);
    s = fresh();
    for (unsigned at = 0; at <= 100; at += 100) {
        E(ge_sample(&s, at, 25, 1, 1), GE_NONE, 1, 1);
        E(ge_sample(&s, at + 20, 25, 1, 1), GE_NONE, 1, 1);
    }
    E(ge_tick(&s, 166, 1, 1), GE_NONE, 1, 1);
    E(ge_sample(&s, 200, 25, 1, 1), GE_NONE, 1, 1);
    E(ge_sample(&s, 220, 17, 1, 1), GE_ALT_SWIPE_UP, 1, 1);
    /* Cancellation itself also survives rollover and accepts a new context. */
    s = fresh();
    tap(&s, UINT32_MAX - 30);
    ge_cancel(&s);
    S(&s, 9, 25);
    S(&s, 29, 25);
    T(&s, 1000);
    E(ge_sample(&s, 1100, 25, 1, 1), GE_NONE, 1, 1);
    E(ge_sample(&s, 1120, 25, 1, 1), GE_NONE, 1, 1);
    E(ge_tick(&s, 1395, 1, 1), GE_TAP, 1, 1);
}

int main(void) {
    test_configuration();
    test_tap_and_gap_boundaries(0);
    test_long_and_silence(0);
    test_double_and_arm(0);
    /* Every timer-bearing path is repeated across uint32_t rollover. */
    test_tap_and_gap_boundaries(UINT32_MAX - 40);
    test_long_and_silence(UINT32_MAX - 640);
    test_double_and_arm(UINT32_MAX - 150);
    test_second_tap_policy();
    test_drift_swipe();
    test_cancel_and_context();
    test_invalid_and_absent_ticks();
    test_boundary_sweeps();
    test_armed_expiry_contact_and_metadata();
    printf("Passed %u event checks; sizeof(state)=%zu, config=%zu, event=%zu\n", checks,
           sizeof(ge_state), sizeof(ge_config), sizeof(ge_event));
    return 0;
}
