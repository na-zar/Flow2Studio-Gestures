/* Standalone gesture recognition; no hardware, action dispatch or storage. */
#ifndef FLOW_GESTURE_ENGINE_H
#define FLOW_GESTURE_ENGINE_H

#include <stdint.h>

typedef struct {
    uint16_t gap_ms, tap_min_ms, long_ms, double_ms, arm_ms;
    uint8_t drift_units, swipe_units;
} ge_config;

typedef enum {
    GE_NONE,
    GE_TAP,
    GE_LONG_PRESS,
    GE_SWIPE_UP,
    GE_SWIPE_DOWN,
    GE_ALT_SWIPE_UP,
    GE_ALT_SWIPE_DOWN
} ge_kind;

typedef struct {
    uint8_t kind, zone, fn;
} ge_event;

/* Caller owns storage. Fields are private; use ge_init to (re)configure. */
typedef struct {
    uint32_t start, last, pending_at, arm_at;
    ge_config config;
    uint8_t flags, zone, fn, anchor, min, max;
} ge_state;

ge_config ge_defaults(void);
int ge_config_valid(const ge_config *config);
/* Invalid config returns zero without changing state. Successful init resets. */
int ge_init(ge_state *state, const ge_config *config);
/* Drops pending/armed recognition; drains an active contact until its gap. */
void ge_cancel(ge_state *state);
/* Positions 1..50, zones 0..2, Fn 0..1. Invalid input cancels and drains. */
ge_event ge_sample(ge_state *state, uint32_t now, uint8_t position, uint8_t zone, uint8_t fn);
/* Tick may infer release, expire arms or deliver taps; never long presses. */
ge_event ge_tick(ge_state *state, uint32_t now, uint8_t zone, uint8_t fn);

#endif
