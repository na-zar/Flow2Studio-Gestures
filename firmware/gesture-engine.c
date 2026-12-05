#include "gesture-engine.h"

enum {
    ACTIVE = 1,
    BLOCKED = 2,
    MOVED = 4,
    FIRED = 8,
    SECOND = 16,
    PENDING = 32,
    ARMED = 64,
    ARM_CONTACT = 128
};

ge_config ge_defaults(void) {
    ge_config c;
    c.gap_ms = 45;
    c.tap_min_ms = 20;
    c.long_ms = 650;
    c.double_ms = 275;
    c.arm_ms = 2000;
    c.drift_units = 7;
    c.swipe_units = 8;
    return c;
}

int ge_config_valid(const ge_config *c) {
    return c && c->gap_ms && c->gap_ms <= 1000 && c->tap_min_ms && c->tap_min_ms < c->long_ms &&
           c->long_ms > c->gap_ms && c->long_ms <= 60000 && c->double_ms > c->gap_ms &&
           c->double_ms <= 60000 && c->arm_ms > c->gap_ms && c->arm_ms <= 60000 &&
           c->drift_units < c->swipe_units && c->swipe_units <= 49;
}

int ge_init(ge_state *s, const ge_config *c) {
    if (!ge_config_valid(c))
        return 0;
    /* Scalar copies avoid a compiler-generated freestanding memcpy helper. */
    s->config.gap_ms = c->gap_ms;
    s->config.tap_min_ms = c->tap_min_ms;
    s->config.long_ms = c->long_ms;
    s->config.double_ms = c->double_ms;
    s->config.arm_ms = c->arm_ms;
    s->config.drift_units = c->drift_units;
    s->config.swipe_units = c->swipe_units;
    s->start = s->last = s->pending_at = s->arm_at = 0;
    s->flags = s->zone = s->fn = s->anchor = s->min = s->max = 0;
    return 1;
}

void ge_cancel(ge_state *s) {
    s->flags = (s->flags & ACTIVE) ? ACTIVE | BLOCKED : 0;
}

static ge_event event(const ge_state *s, ge_kind kind) {
    ge_event e;
    e.kind = (uint8_t)kind;
    e.zone = s->zone;
    e.fn = s->fn;
    return e;
}

static int context_changed(const ge_state *s, uint8_t zone, uint8_t fn) {
    return zone > 2 || fn > 1 ||
           (s->flags && !(s->flags & BLOCKED) && (zone != s->zone || fn != s->fn));
}

static void release(ge_state *s) {
    uint32_t duration = s->last - s->start;
    if (!(s->flags & (BLOCKED | MOVED | FIRED | ARM_CONTACT)) && duration >= s->config.tap_min_ms &&
        duration < s->config.long_ms) {
        if (s->flags & SECOND) {
            s->flags |= ARMED;
            /* Logical inferred release, independent of when tick is called. */
            s->arm_at = s->last + s->config.gap_ms + 1u;
        } else {
            s->flags |= PENDING;
            s->pending_at = s->last;
        }
    }
    s->flags &= PENDING | ARMED;
}

static ge_event advance(ge_state *s, uint32_t now) {
    if ((s->flags & ACTIVE) && now - s->last > s->config.gap_ms)
        release(s);
    if ((s->flags & ARMED) && now - s->arm_at >= s->config.arm_ms)
        s->flags &= (uint8_t)~ARMED;
    if ((s->flags & PENDING) && now - s->pending_at >= s->config.double_ms) {
        s->flags &= (uint8_t)~PENDING;
        return event(s, GE_TAP);
    }
    return event(s, GE_NONE);
}

ge_event ge_tick(ge_state *s, uint32_t now, uint8_t zone, uint8_t fn) {
    if (context_changed(s, zone, fn))
        ge_cancel(s);
    return advance(s, now);
}

ge_event ge_sample(ge_state *s, uint32_t now, uint8_t p, uint8_t zone, uint8_t fn) {
    ge_event e;
    int delta;
    if (p < 1 || p > 50 || context_changed(s, zone, fn)) {
        ge_cancel(s);
        /* Suppress the remainder even if mismatch happened while idle/armed. */
        s->flags = ACTIVE | BLOCKED;
        s->last = now;
        return event(s, GE_NONE);
    }
    e = advance(s, now);
    if (!(s->flags & ACTIVE)) {
        if (s->flags & PENDING) {
            s->flags &= (uint8_t)~PENDING;
            s->flags |= SECOND;
        }
        if (s->flags & ARMED)
            s->flags |= ARM_CONTACT;
        s->flags |= ACTIVE;
        s->start = s->last = now;
        s->anchor = s->min = s->max = p;
        s->zone = zone;
        s->fn = fn;
        return e;
    }
    s->last = now;
    if (s->flags & (BLOCKED | FIRED))
        return e;
    if (p < s->min)
        s->min = p;
    if (p > s->max)
        s->max = p;
    if (s->max - s->min > s->config.drift_units)
        s->flags |= MOVED;
    delta = (int)p - (int)s->anchor;
    if (delta >= s->config.swipe_units || delta <= -(int)s->config.swipe_units) {
        ge_kind kind = delta < 0 ? GE_SWIPE_UP : GE_SWIPE_DOWN;
        if (s->flags & ARMED)
            kind = delta < 0 ? GE_ALT_SWIPE_UP : GE_ALT_SWIPE_DOWN;
        s->flags &= (uint8_t)~ARMED;
        s->flags |= FIRED;
        return event(s, kind);
    }
    if (!(s->flags & (MOVED | ARM_CONTACT)) && now - s->start >= s->config.long_ms) {
        s->flags |= FIRED;
        return event(s, GE_LONG_PRESS);
    }
    return e;
}
