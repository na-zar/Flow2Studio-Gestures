/* Deterministic trusted-backend model; no physical persistence evidence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/gesture-session.h"

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "line %d: %s\n", __LINE__, #x);                                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

typedef struct {
    uint8_t durable[GC_SNAPSHOT_SIZE];
    unsigned writes, reads;
    gs_store_outcome outcome;
    int read_ok, corrupt_read, zero_receipt, persist_unknown;
    uint32_t receipt, model, session, token, generation;
} store;

typedef struct {
    gs_session s;
    store disk;
    gc_config initial, wanted;
    uint8_t wire[GC_SNAPSHOT_SIZE], reply[GS_FRAME_SIZE];
    uint32_t sid, token, generation, now, hello;
} fixture;

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(v >> (8 * i));
}

static gs_write_result write_model(void *context, uint16_t model, uint32_t session, uint32_t token,
                                   uint32_t generation, const uint8_t *bytes) {
    store *d = context;
    gs_write_result r;
    ++d->writes;
    d->model = model;
    d->session = session;
    d->token = token;
    d->generation = generation;
    if (d->outcome == GS_STORE_COMMITTED ||
        (d->outcome == GS_STORE_UNKNOWN && d->persist_unknown)) {
        memcpy(d->durable, bytes, GC_SNAPSHOT_SIZE);
        ++d->receipt;
    }
    r.outcome = d->outcome;
    r.receipt = d->zero_receipt ? 0 : d->receipt;
    return r;
}

static int read_model(void *context, uint16_t model, uint8_t *bytes, uint32_t *receipt) {
    store *d = context;
    ++d->reads;
    CHECK(model == GS_MODEL84);
    memcpy(bytes, d->durable, GC_SNAPSHOT_SIZE);
    if (d->corrupt_read)
        bytes[104] ^= 1;
    *receipt = d->zero_receipt ? 0 : d->receipt;
    return d->read_ok;
}

static void frame(uint8_t *f, unsigned op, uint32_t sid, uint32_t token, uint32_t generation,
                  const uint8_t *p, unsigned length) {
    memset(f, 0, GS_FRAME_SIZE);
    f[0] = GS_NAMESPACE;
    f[1] = 'I';
    f[2] = 'G';
    f[3] = 'S';
    f[4] = GS_VERSION;
    f[5] = (uint8_t)op;
    f[6] = GS_MODEL84;
    put32(f + 8, sid);
    put32(f + 12, token);
    put32(f + 16, generation);
    f[20] = (uint8_t)length;
    if (p && length <= GS_PAYLOAD_SIZE)
        memcpy(f + 21, p, length);
}

static gs_status call(fixture *t, unsigned op, uint32_t sid, uint32_t token, uint32_t generation,
                      const uint8_t *p, unsigned length) {
    uint8_t f[GS_FRAME_SIZE];
    frame(f, op, sid, token, generation, p, length);
    CHECK(gs_handle(&t->s, f, sizeof f, t->now, t->reply, sizeof t->reply));
    CHECK(t->reply[0] == GS_NAMESPACE && t->reply[4] == GS_VERSION);
    CHECK(t->reply[5] == (op | 0x80u));
    CHECK(t->reply[6] == GS_MODEL84 && t->reply[20] <= GS_PAYLOAD_SIZE);
    CHECK(get32(t->reply + 12) == token);
    CHECK(get32(t->reply + 16) == t->s.generation);
    return (gs_status)t->reply[7];
}

static gs_status op(fixture *t, unsigned operation) {
    return call(t, operation, t->sid, t->token, t->generation, NULL, 0);
}

static gs_status caps(fixture *t) {
    return call(t, GS_CAPS, 0, 0, 0, NULL, 0);
}

static void hello(fixture *t, gs_status expected) {
    uint8_t shape[GS_PAYLOAD_SIZE];
    (void)caps(t);
    memcpy(shape, t->reply + 21, sizeof shape);
    CHECK(get32(shape) == GC_CAPABILITY_ID);
    CHECK(shape[4] == 1 && shape[5] == 1 && shape[6] == 3 && shape[7] == 2 && shape[8] == 6 &&
          shape[9] == 150 && shape[10] == 108);
    CHECK(call(t, GS_HELLO, 0, ++t->hello, t->s.generation, shape, sizeof shape) == expected);
    t->sid = get32(t->reply + 8);
    t->generation = t->s.generation;
    CHECK(t->sid && t->s.negotiated);
}

static gs_status recover_now(fixture *t) {
    gs_status status = call(t, GS_RECOVER, t->sid, 0, t->s.generation, NULL, 0);
    if (status == GS_RECOVERED) {
        CHECK(!t->s.negotiated);
        t->generation = t->s.generation;
        CHECK(get32(t->reply + 21) == t->disk.receipt);
    }
    return status;
}

static void init(fixture *t, int backend) {
    gs_backend b;
    memset(t, 0, sizeof *t);
    CHECK(gc_defaults(&t->initial));
    memcpy(&t->wanted, &t->initial, sizeof t->wanted);
    t->wanted.active_profile = 3;
    t->wanted.saved_mask = 5;
    t->wanted.boundaries[0][0] = 44;
    for (unsigned i = 0; i < GC_ASSIGNMENT_COUNT; ++i)
        t->wanted.actions[i] = (uint8_t)(i + 70);
    CHECK(gc_encode(&t->wanted, t->wire, sizeof t->wire));
    CHECK(gc_encode(&t->initial, t->disk.durable, sizeof t->disk.durable));
    t->disk.outcome = GS_STORE_COMMITTED;
    t->disk.read_ok = 1;
    t->disk.receipt = 100;
    b.context = &t->disk;
    b.write = write_model;
    b.recover = read_model;
    CHECK(gs_init(&t->s, GS_MODEL84, &t->initial, backend ? &b : NULL));
    CHECK(gs_legacy_mutation_blocked(&t->s));
    CHECK(caps(t) == (backend ? GS_CAP_RECOVERY : GS_CAP_UNAVAILABLE));
    hello(t, backend ? GS_CAP_RECOVERY : GS_CAP_UNAVAILABLE);
    if (backend) {
        CHECK(op(t, GS_BEGIN) == GS_RECOVERY_REQUIRED);
        CHECK(recover_now(t) == GS_RECOVERED);
        hello(t, GS_CAP_READY);
    }
}

static gs_status piece(fixture *t, unsigned offset, unsigned n) {
    uint8_t p[GS_PAYLOAD_SIZE];
    CHECK(n > 0 && n <= 10 && offset + n <= GC_SNAPSHOT_SIZE);
    p[0] = (uint8_t)offset;
    memcpy(p + 1, t->wire + offset, n);
    return call(t, GS_FRAGMENT, t->sid, t->token, t->generation, p, n + 1);
}

static void begin(fixture *t) {
    ++t->token;
    CHECK(op(t, GS_BEGIN) == GS_OK);
}

static void stage(fixture *t) {
    for (unsigned at = 0; at < GC_SNAPSHOT_SIZE; at += 10) {
        unsigned n = GC_SNAPSHOT_SIZE - at;
        if (n > 10)
            n = 10;
        CHECK(piece(t, at, n) == GS_OK);
    }
    CHECK(t->s.received == GC_SNAPSHOT_SIZE);
}

static void unchanged(fixture *t) {
    CHECK(!memcmp(&t->s.live, &t->initial, sizeof t->initial));
}

static void denial_and_parser(void) {
    fixture t;
    uint8_t f[GS_FRAME_SIZE], reply[GS_FRAME_SIZE], shape[GS_PAYLOAD_SIZE];
    gs_session before;
    init(&t, 0);
    CHECK(caps(&t) == GS_CAP_UNAVAILABLE);
    CHECK(call(&t, GS_READ, t.sid, 0, t.generation, (const uint8_t[]){0}, 1) == GS_CACHED);
    CHECK(!memcmp(t.reply + 22, "GCFG", 4));
    CHECK(recover_now(&t) == GS_UNAVAILABLE);
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_UNAVAILABLE);
    CHECK(!t.disk.writes);
    unchanged(&t);
    CHECK(op(&t, GS_ABORT) == GS_OK);
    CHECK(gc_encode(&t.initial, t.wire, sizeof t.wire));
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_UNAVAILABLE); /* Cached equality is no proof. */
    CHECK(gs_legacy_mutation_blocked(NULL));
    CHECK(gs_namespace_reserved((const uint8_t[]){GS_NAMESPACE}, 1));
    CHECK(!gs_namespace_reserved(NULL, 1));
    CHECK(!gs_namespace_reserved((const uint8_t[]){0x18}, 1));
    CHECK(!gs_namespace_reserved((const uint8_t[]){GS_NAMESPACE}, 0));
    memcpy(&before, &t.s, sizeof before);
    CHECK(!gs_init(&t.s, 68, &t.initial, NULL));
    CHECK(!memcmp(&t.s, &before, sizeof before));
    CHECK(!gs_init(NULL, 84, &t.initial, NULL));
    CHECK(!gs_init(&t.s, 84, NULL, NULL));
    {
        gs_backend b = {NULL, write_model, NULL};
        CHECK(!gs_init(&t.s, 84, &t.initial, &b));
        b.write = NULL;
        b.recover = read_model;
        CHECK(!gs_init(&t.s, 84, &t.initial, &b));
    }
    frame(f, GS_CAPS, 0, 0, 0, NULL, 0);
    for (unsigned n = 0; n < 70; ++n) {
        uint8_t large[70] = {0};
        memcpy(large, f, sizeof f);
        CHECK(gs_handle(&t.s, large, n, 0, reply, sizeof reply));
        CHECK(reply[7] == (n == GS_FRAME_SIZE ? GS_CAP_UNAVAILABLE : GS_BAD_FRAME));
    }
    CHECK(!gs_handle(NULL, f, sizeof f, 0, reply, sizeof reply));
    CHECK(!gs_handle(&t.s, NULL, sizeof f, 0, reply, sizeof reply));
    CHECK(!gs_handle(&t.s, f, sizeof f, 0, NULL, sizeof reply));
    CHECK(!gs_handle(&t.s, f, sizeof f, 0, reply, sizeof reply - 1));
    CHECK(!memcmp(&t.s, &before, sizeof before));
    /* Every noncanonical CAPS byte is rejected, never legacy-dispatched. */
    for (unsigned at = 0; at < GS_FRAME_SIZE; ++at) {
        uint8_t original = f[at];
        for (unsigned value = 0; value <= 255; ++value) {
            if (value == original)
                continue;
            f[at] = (uint8_t)value;
            CHECK(gs_handle(&t.s, f, sizeof f, 0, reply, sizeof reply));
            CHECK(reply[7] != GS_OK && reply[7] != GS_COMMITTED && reply[7] != GS_CAP_READY &&
                  reply[7] != GS_CAP_UNAVAILABLE);
            CHECK(!memcmp(&t.s, &before, sizeof before));
        }
        f[at] = original;
    }
    CHECK(caps(&t) == GS_CAP_UNAVAILABLE);
    memcpy(shape, t.reply + 21, sizeof shape);
    for (unsigned i = 0; i < sizeof shape; ++i) {
        shape[i] ^= 1;
        CHECK(call(&t, GS_HELLO, 0, t.hello + 1, t.generation, shape, sizeof shape) ==
              GS_BAD_SHAPE);
        shape[i] ^= 1;
    }
    CHECK(call(&t, GS_HELLO, 0, t.hello, t.generation, shape, sizeof shape) == GS_BAD_TOKEN);
    CHECK(call(&t, GS_HELLO, 1, t.hello + 1, t.generation, shape, sizeof shape) == GS_BAD_SESSION);
    CHECK(call(&t, GS_HELLO, 0, t.hello + 1, t.generation + 1, shape, sizeof shape) ==
          GS_STALE_GENERATION);
    /* Input/output overlap is supported. */
    CHECK(gs_handle(&t.s, f, sizeof f, 0, f, sizeof f));
    CHECK(f[7] == GS_CAP_UNAVAILABLE && !t.disk.writes);
}

static void staging_and_binding(void) {
    fixture t;
    uint8_t p[GS_PAYLOAD_SIZE] = {0};
    init(&t, 1);
    CHECK(op(&t, GS_BEGIN) == GS_BAD_TOKEN);
    begin(&t);
    CHECK(op(&t, GS_COMMIT) == GS_INCOMPLETE);
    CHECK(piece(&t, 10, 10) == GS_OK);
    CHECK(piece(&t, 10, 10) == GS_OK && t.s.received == 10);
    CHECK(op(&t, GS_BEGIN) == GS_OK && t.s.received == 10);
    CHECK(call(&t, GS_BEGIN, t.sid, t.token + 1, t.generation, NULL, 0) == GS_BUSY);
    CHECK(call(&t, GS_FRAGMENT, t.sid + 1, t.token, t.generation, p, 2) == GS_BAD_SESSION);
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token + 1, t.generation, p, 2) == GS_BAD_TOKEN);
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token, t.generation + 1, p, 2) == GS_STALE_GENERATION);
    CHECK(t.s.received == 10 && !t.disk.writes);
    p[0] = 107;
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token, t.generation, p, 3) == GS_BAD_FRAME);
    p[0] = 108;
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token, t.generation, p, 2) == GS_BAD_FRAME);
    p[0] = 0;
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token, t.generation, p, 1) == GS_BAD_FRAME);
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token, t.generation, p, 12) == GS_BAD_FRAME);
    CHECK(t.s.received == 10);
    /* Overlap conflict includes new prefix bytes: discard entire transaction. */
    p[0] = 8;
    memcpy(p + 1, t.wire + 8, 10);
    p[4] ^= 1;
    CHECK(call(&t, GS_FRAGMENT, t.sid, t.token, t.generation, p, sizeof p) == GS_CONFLICT);
    CHECK(t.s.received == 0 && t.s.transaction == GS_CONFLICTED);
    CHECK(op(&t, GS_COMMIT) == GS_CONFLICT);
    CHECK(op(&t, GS_BEGIN) == GS_BAD_TOKEN);
    unchanged(&t);
    CHECK(!t.disk.writes);
    begin(&t);
    for (unsigned at = GC_SNAPSHOT_SIZE; at-- > 0;) {
        CHECK(piece(&t, at, 1) == GS_OK);
        if (at)
            CHECK(op(&t, GS_COMMIT) == GS_INCOMPLETE);
    }
    CHECK(t.s.received == GC_SNAPSHOT_SIZE && !t.disk.writes);
    CHECK(op(&t, GS_ABORT) == GS_OK);
    CHECK(op(&t, GS_COMMIT) == GS_BAD_TOKEN && !t.disk.writes);
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_COMMITTED);
    CHECK(t.disk.writes == 1 && t.disk.model == 84 && t.disk.session == t.sid &&
          t.disk.token == t.token && t.disk.generation == t.generation);
    CHECK(!memcmp(&t.s.live, &t.wanted, sizeof t.wanted));
    CHECK(!memcmp(t.disk.durable, t.wire, sizeof t.wire));
    CHECK(t.s.generation == t.generation + 1);
    CHECK(op(&t, GS_COMMIT) == GS_REPLAY_COMMITTED); /* Lost ACK. */
    CHECK(get32(t.reply + 21) == t.disk.receipt && t.disk.writes == 1);
    CHECK(call(&t, GS_COMMIT, t.sid, t.token, t.s.generation, NULL, 0) == GS_STALE_GENERATION);
    CHECK(op(&t, GS_BEGIN) == GS_STALE_GENERATION);
    t.generation = t.s.generation;
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_NO_CHANGE && t.disk.writes == 1);
    CHECK(t.s.generation == t.generation);
    CHECK(op(&t, GS_COMMIT) == GS_NO_CHANGE && t.disk.writes == 1);
    /* A new token retires the one-entry replay receipt. */
    begin(&t);
    CHECK(call(&t, GS_COMMIT, t.sid, t.token - 1, t.generation - 1, NULL, 0) == GS_BAD_TOKEN);
}

static void deadlines(void) {
    const uint32_t starts[] = {0, 12345, UINT32_MAX - 1000, UINT32_MAX};
    for (unsigned i = 0; i < sizeof starts / sizeof starts[0]; ++i) {
        fixture t;
        init(&t, 1);
        t.now = starts[i];
        begin(&t);
        stage(&t);
        t.now = starts[i] + 1999;
        CHECK(op(&t, GS_BEGIN) == GS_OK && t.s.remaining_ms == 1);
        CHECK(piece(&t, 0, 10) == GS_OK);
        CHECK(op(&t, GS_COMMIT) == GS_COMMITTED);
        init(&t, 1);
        t.now = starts[i];
        begin(&t);
        stage(&t);
        t.now = starts[i] + 1999;
        CHECK(op(&t, GS_BEGIN) == GS_OK);
        CHECK(piece(&t, 0, 10) == GS_OK);
        CHECK(caps(&t) == GS_CAP_READY);
        t.now = starts[i] + 2000;
        CHECK(op(&t, GS_COMMIT) == GS_EXPIRED && !t.disk.writes);
        CHECK(piece(&t, 0, 10) == GS_EXPIRED);
        CHECK(op(&t, GS_BEGIN) == GS_BAD_TOKEN);
        unchanged(&t);
        begin(&t);
        stage(&t);
        t.now += 2001;
        gs_tick(&t.s, t.now);
        CHECK(t.s.transaction == GS_TIMED_OUT && !t.s.received);
        CHECK(op(&t, GS_COMMIT) == GS_EXPIRED);
    }
    /* Regression: elapsed time from BEGIN alone aliases after a whole wrap,
     * even when each observation gap is strictly less than the clock period. */
    fixture t;
    for (unsigned observer = 0; observer < 3; ++observer) {
        uint8_t invalid[GS_FRAME_SIZE] = {0};
        init(&t, 1);
        begin(&t);
        stage(&t);
        if (observer == 0)
            gs_tick(&t.s, 1000);
        else if (observer == 1) {
            t.now = 1000;
            CHECK(caps(&t) == GS_CAP_READY);
        } else {
            CHECK(gs_handle(&t.s, invalid, sizeof invalid - 1, 1000, t.reply, sizeof t.reply));
            CHECK(t.reply[7] == GS_BAD_FRAME);
        }
        CHECK(t.s.remaining_ms == 1000);
        t.now = 500; /* Absolute 2^32 + 500; preceding gap is 2^32 - 500. */
        CHECK(op(&t, GS_COMMIT) == GS_EXPIRED && !t.disk.writes);
        CHECK(t.s.transaction == GS_TIMED_OUT && !t.s.received && !t.s.remaining_ms);
        unchanged(&t);
    }
    /* Frequent observations and repeated BEGINs consume one fixed budget. */
    init(&t, 1);
    t.now = UINT32_MAX - 1000;
    begin(&t);
    stage(&t);
    for (unsigned i = 0; i < 19; ++i) {
        t.now += 100;
        CHECK(op(&t, GS_BEGIN) == GS_OK);
        CHECK(t.s.remaining_ms == 1900 - i * 100);
    }
    t.now += 100;
    CHECK(op(&t, GS_COMMIT) == GS_EXPIRED && !t.disk.writes);
    unchanged(&t);
    gs_tick(NULL, 123);
    gs_disconnect(NULL);
}

static void malformed_mutations(void) {
    fixture t;
    uint8_t f[GS_FRAME_SIZE];
    gs_session before;
    init(&t, 1);
    begin(&t);
    stage(&t);
    memcpy(&before, &t.s, sizeof before);
    frame(f, GS_COMMIT, t.sid, t.token, t.generation, NULL, 0);
    for (unsigned at = 0; at < GS_FRAME_SIZE; ++at) {
        uint8_t original = f[at];
        if (at == 5)
            continue; /* Another valid operation is a separate request. */
        for (unsigned value = 0; value <= 255; ++value) {
            if (value == original)
                continue;
            f[at] = (uint8_t)value;
            CHECK(gs_handle(&t.s, f, sizeof f, 0, t.reply, sizeof t.reply));
            CHECK(t.reply[7] != GS_OK && t.reply[7] != GS_COMMITTED &&
                  t.reply[7] != GS_REPLAY_COMMITTED && t.reply[7] != GS_NO_CHANGE);
            CHECK(!t.disk.writes && !memcmp(&before, &t.s, sizeof before));
        }
        f[at] = original;
    }
    for (unsigned operation = 0; operation <= 255; ++operation) {
        if (operation >= GS_CAPS && operation <= GS_RECOVER)
            continue;
        f[5] = (uint8_t)operation;
        CHECK(gs_handle(&t.s, f, sizeof f, 0, t.reply, sizeof t.reply));
        CHECK(t.reply[7] == GS_BAD_FRAME && !t.disk.writes);
        CHECK(!memcmp(&before, &t.s, sizeof before));
    }
}

static void repair_crc(uint8_t *bytes) {
    /* Independent bit-by-bit CRC with explicit polynomial branch. */
    uint32_t c = UINT32_MAX;
    for (unsigned i = 0; i < 104; ++i) {
        c ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            c = (c & 1u) ? (c >> 1) ^ UINT32_C(0xedb88320) : c >> 1;
    }
    put32(bytes + 104, ~c);
}

static void snapshot_validation(void) {
    fixture t;
    /* Every byte corruption; header/config corruption also with repaired CRC. */
    for (unsigned i = 0; i < GC_SNAPSHOT_SIZE; ++i) {
        init(&t, 1);
        t.wire[i] ^= 0x80;
        begin(&t);
        stage(&t);
        CHECK(op(&t, GS_COMMIT) == GS_BAD_SNAPSHOT && !t.disk.writes);
        unchanged(&t);
    }
    for (unsigned i = 0; i < 24; ++i) {
        init(&t, 1);
        t.wire[i] ^= 1;
        repair_crc(t.wire);
        begin(&t);
        stage(&t);
        CHECK(op(&t, GS_COMMIT) == GS_BAD_SNAPSHOT && !t.disk.writes);
        unchanged(&t);
    }
    for (unsigned i = 24; i < 104; ++i) {
        init(&t, 1);
        t.wire[i] = 255;
        repair_crc(t.wire);
        begin(&t);
        stage(&t);
        CHECK(op(&t, GS_COMMIT) == GS_BAD_SNAPSHOT && !t.disk.writes);
        unchanged(&t);
    }
    /* Every missing byte prevents any storage call, even missing CRC bytes. */
    for (unsigned missing = 0; missing < GC_SNAPSHOT_SIZE; ++missing) {
        init(&t, 1);
        begin(&t);
        for (unsigned i = 0; i < GC_SNAPSHOT_SIZE; ++i)
            if (i != missing)
                CHECK(piece(&t, i, 1) == GS_OK);
        CHECK(op(&t, GS_COMMIT) == GS_INCOMPLETE && !t.disk.writes);
        unchanged(&t);
    }
    /* Every ordinal vocabulary value survives every independent slot. */
    init(&t, 1);
    for (unsigned ordinal = 0; ordinal < GC_ACTION_COUNT; ++ordinal) {
        for (unsigned i = 0; i < GC_ASSIGNMENT_COUNT; ++i)
            t.wanted.actions[i] = (uint8_t)((ordinal + i) % GC_ACTION_COUNT);
        t.wanted.active_profile = (uint8_t)(ordinal % 3 + 1);
        t.wanted.saved_mask = (uint8_t)(ordinal % 8);
        CHECK(gc_encode(&t.wanted, t.wire, sizeof t.wire));
        begin(&t);
        stage(&t);
        CHECK(op(&t, GS_COMMIT) == GS_COMMITTED);
        CHECK(!memcmp(&t.s.live, &t.wanted, sizeof t.wanted));
        t.generation = t.s.generation;
    }
    CHECK(t.disk.writes == 150);
}

static void backend_failures_and_recovery(void) {
    fixture t;
    init(&t, 1);
    begin(&t);
    stage(&t);
    t.disk.outcome = GS_STORE_UNCHANGED;
    CHECK(op(&t, GS_COMMIT) == GS_WRITE_UNCHANGED);
    unchanged(&t);
    CHECK(t.s.generation == t.generation && t.disk.writes == 1);
    CHECK(op(&t, GS_COMMIT) == GS_WRITE_UNCHANGED && t.disk.writes == 1);
    CHECK(caps(&t) == GS_CAP_READY);
    /* Caller may explicitly start a NEW transaction after unchanged failure. */
    t.disk.outcome = GS_STORE_COMMITTED;
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_COMMITTED && t.disk.writes == 2);
    for (unsigned persisted = 0; persisted < 2; ++persisted) {
        init(&t, 1);
        begin(&t);
        stage(&t);
        t.disk.outcome = GS_STORE_UNKNOWN;
        t.disk.persist_unknown = (int)persisted;
        CHECK(op(&t, GS_COMMIT) == GS_RECOVERY_REQUIRED);
        unchanged(&t);
        CHECK(t.s.generation == t.generation);
        CHECK(op(&t, GS_COMMIT) == GS_RECOVERY_REQUIRED && t.disk.writes == 1);
        CHECK(op(&t, GS_BEGIN) == GS_RECOVERY_REQUIRED);
        CHECK(piece(&t, 0, 10) == GS_RECOVERY_REQUIRED);
        CHECK(caps(&t) == GS_CAP_RECOVERY);
        CHECK(call(&t, GS_READ, t.sid, 0, t.generation, (const uint8_t[]){24}, 1) == GS_CACHED);
        CHECK(t.reply[22] == t.initial.active_profile); /* Last justified cache. */
        gs_disconnect(&t.s);
        CHECK(t.s.recovery_required);
        hello(&t, GS_CAP_RECOVERY);
        CHECK(op(&t, GS_COMMIT) == GS_RECOVERY_REQUIRED && t.disk.writes == 1);
        CHECK(op(&t, GS_BEGIN) == GS_RECOVERY_REQUIRED);
        t.disk.read_ok = 0;
        CHECK(recover_now(&t) == GS_RECOVERY_REQUIRED);
        unchanged(&t);
        t.disk.read_ok = 2; /* Only exact 1 attests successful readback. */
        CHECK(recover_now(&t) == GS_RECOVERY_REQUIRED);
        unchanged(&t);
        t.disk.read_ok = 1;
        t.disk.corrupt_read = 1;
        CHECK(recover_now(&t) == GS_RECOVERY_REQUIRED);
        unchanged(&t);
        t.disk.corrupt_read = 0;
        t.disk.zero_receipt = 1;
        CHECK(recover_now(&t) == GS_RECOVERY_REQUIRED);
        unchanged(&t);
        t.disk.zero_receipt = 0;
        {
            uint8_t durable[GC_SNAPSHOT_SIZE];
            memcpy(durable, t.disk.durable, sizeof durable);
            t.disk.durable[21] = 1;
            repair_crc(t.disk.durable);
            CHECK(recover_now(&t) == GS_RECOVERY_REQUIRED);
            unchanged(&t);
            memcpy(t.disk.durable, durable, sizeof durable);
        }
        CHECK(recover_now(&t) == GS_RECOVERED);
        CHECK(!memcmp(&t.s.live, persisted ? &t.wanted : &t.initial, sizeof t.initial));
        CHECK(t.s.generation == t.generation); /* recover_now updates client. */
        CHECK(op(&t, GS_COMMIT) == GS_BAD_SESSION);
        hello(&t, GS_CAP_READY);
        CHECK(op(&t, GS_COMMIT) == GS_BAD_TOKEN && t.disk.writes == 1);
    }
    /* Even a claimed commit without a receipt is ambiguous, as is unknown enum. */
    for (unsigned invalid = 0; invalid < 2; ++invalid) {
        init(&t, 1);
        begin(&t);
        stage(&t);
        if (invalid)
            t.disk.outcome = (gs_store_outcome)99;
        else
            t.disk.zero_receipt = 1;
        CHECK(op(&t, GS_COMMIT) == GS_RECOVERY_REQUIRED);
        unchanged(&t);
        CHECK(t.disk.writes == 1);
    }
}

static void reconnect_and_reads(void) {
    fixture t;
    uint8_t old[GS_FRAME_SIZE], bytes[GC_SNAPSHOT_SIZE];
    uint32_t old_sid;
    init(&t, 1);
    begin(&t);
    stage(&t);
    frame(old, GS_COMMIT, t.sid, t.token, t.generation, NULL, 0);
    old_sid = t.sid;
    gs_disconnect(&t.s);
    CHECK(!t.s.negotiated && !t.s.received && !t.disk.writes);
    CHECK(gs_handle(&t.s, old, sizeof old, 0, t.reply, sizeof t.reply));
    CHECK(t.reply[7] == GS_BAD_SESSION);
    hello(&t, GS_CAP_READY);
    CHECK(t.sid > old_sid);
    CHECK(gs_handle(&t.s, old, sizeof old, 0, t.reply, sizeof t.reply));
    CHECK(t.reply[7] == GS_BAD_SESSION && !t.disk.writes);
    /* HELLO while staging is an explicit reset with a fresh sequence/session. */
    begin(&t);
    CHECK(piece(&t, 0, 10) == GS_OK);
    old_sid = t.sid;
    hello(&t, GS_CAP_READY);
    CHECK(t.sid > old_sid && !t.s.received && t.s.transaction == GS_IDLE);
    for (unsigned at = 0; at < GC_SNAPSHOT_SIZE; at += 10) {
        uint8_t offset = (uint8_t)at;
        unsigned n = GC_SNAPSHOT_SIZE - at;
        if (n > 10)
            n = 10;
        CHECK(call(&t, GS_READ, t.sid, 0, t.generation, &offset, 1) == GS_CACHED);
        CHECK(t.reply[20] == n + 1 && t.reply[21] == at);
        memcpy(bytes + at, t.reply + 22, n);
    }
    CHECK(!memcmp(bytes, t.disk.durable, sizeof bytes));
    CHECK(call(&t, GS_READ, t.sid, 0, t.generation, (const uint8_t[]){108}, 1) == GS_BAD_FRAME);
    CHECK(call(&t, GS_READ, t.sid, 1, t.generation, (const uint8_t[]){0}, 1) == GS_BAD_TOKEN);
    CHECK(call(&t, GS_READ, t.sid, 0, t.generation + 1, (const uint8_t[]){0}, 1) ==
          GS_STALE_GENERATION);
    CHECK(recover_now(&t) == GS_BAD_FRAME); /* Cannot reset a ready session. */
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_COMMITTED);
    CHECK(op(&t, GS_COMMIT) == GS_REPLAY_COMMITTED);
    gs_disconnect(&t.s);
    hello(&t, GS_CAP_READY);
    CHECK(gs_handle(&t.s, old, sizeof old, 0, t.reply, sizeof t.reply));
    CHECK(t.reply[7] == GS_BAD_SESSION && t.disk.writes == 1);
}

static void exhaustion(void) {
    fixture t;
    init(&t, 1);
    t.s.generation = UINT32_MAX;
    t.generation = UINT32_MAX;
    begin(&t);
    stage(&t);
    CHECK(op(&t, GS_COMMIT) == GS_EXHAUSTED && !t.disk.writes);
    unchanged(&t);
    init(&t, 1);
    t.s.session = UINT32_MAX;
    CHECK(caps(&t) == GS_CAP_READY);
    {
        uint8_t shape[GS_PAYLOAD_SIZE];
        memcpy(shape, t.reply + 21, sizeof shape);
        CHECK(call(&t, GS_HELLO, 0, t.hello + 1, t.generation, shape, sizeof shape) ==
              GS_EXHAUSTED);
    }
    init(&t, 1);
    t.token = UINT32_MAX - 1;
    begin(&t);
    CHECK(op(&t, GS_ABORT) == GS_OK);
    CHECK(call(&t, GS_BEGIN, t.sid, 1, t.generation, NULL, 0) == GS_BAD_TOKEN);
    CHECK(call(&t, GS_BEGIN, t.sid, UINT32_MAX, t.generation, NULL, 0) == GS_BAD_TOKEN);
    init(&t, 1);
    t.s.recovery_required = 1;
    t.s.generation = UINT32_MAX;
    {
        unsigned reads = t.disk.reads;
        CHECK(recover_now(&t) == GS_EXHAUSTED && t.disk.reads == reads);
    }
}

int main(void) {
    denial_and_parser();
    staging_and_binding();
    deadlines();
    snapshot_validation();
    malformed_mutations();
    backend_failures_and_recovery();
    reconnect_and_reads();
    exhaustion();
    puts("gesture-session: 8 deterministic suites passed (trusted backend model only)");
    printf("host sizes: session=%zu config=%zu backend=%zu\n", sizeof(gs_session),
           sizeof(gc_config), sizeof(gs_backend));
    return 0;
}
