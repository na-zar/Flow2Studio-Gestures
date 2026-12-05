#include "gesture-session.h"

_Static_assert(GC_SCHEMA_VERSION == 1 && GC_VOCABULARY_VERSION == 1 && GC_PROFILE_COUNT == 3 &&
                   GC_FN_COUNT == 2 && GC_SLOT_COUNT == 6 && GC_ACTION_COUNT == 150 &&
                   GC_ASSIGNMENT_COUNT == 72 && GC_SNAPSHOT_SIZE == 108,
               "renegotiate changed snapshot contract");

_Static_assert(GC_SNAPSHOT_SIZE <= UINT8_MAX && GS_TIMEOUT_MS <= UINT16_MAX,
               "bounded timer and coverage counters must fit");

static void copy_bytes(void *out, const void *in, size_t length) {
    volatile uint8_t *dst = (volatile uint8_t *)out;
    const uint8_t *src = (const uint8_t *)in;
    for (size_t i = 0; i < length; ++i)
        dst[i] = src[i];
}

static void clear_bytes(void *out, size_t length) {
    volatile uint8_t *dst = (volatile uint8_t *)out;
    for (size_t i = 0; i < length; ++i)
        dst[i] = 0;
}

static uint32_t read_le(const uint8_t *p, unsigned n) {
    uint32_t value = 0;
    for (unsigned i = 0; i < n; ++i)
        value |= (uint32_t)p[i] << (8u * i);
    return value;
}

static void write_le(uint8_t *p, uint32_t value, unsigned n) {
    for (unsigned i = 0; i < n; ++i)
        p[i] = (uint8_t)(value >> (8u * i));
}

static int equal(const uint8_t *a, const uint8_t *b, unsigned length) {
    for (unsigned i = 0; i < length; ++i)
        if (a[i] != b[i])
            return 0;
    return 1;
}

static void shape(uint8_t *p) {
    write_le(p, GC_CAPABILITY_ID, 4);
    p[4] = GC_SCHEMA_VERSION;
    p[5] = GC_VOCABULARY_VERSION;
    p[6] = GC_PROFILE_COUNT;
    p[7] = GC_FN_COUNT;
    p[8] = GC_SLOT_COUNT;
    p[9] = GC_ACTION_COUNT;
    p[10] = GC_SNAPSHOT_SIZE;
}

static void discard(gs_session *s, gs_transaction_state state) {
    s->transaction = (uint8_t)state;
    s->received = 0;
    s->remaining_ms = 0;
    clear_bytes(s->snapshot, sizeof s->snapshot);
    clear_bytes(s->coverage, sizeof s->coverage);
}

int gs_init(gs_session *s, uint16_t model, const gc_config *initial, const gs_backend *backend) {
    if (!s || model != GS_MODEL84 || !gc_valid(initial) ||
        (backend && (!backend->write || !backend->recover)))
        return 0;
    clear_bytes(s, sizeof *s);
    copy_bytes(&s->live, initial, sizeof s->live);
    s->model = model;
    s->generation = 1;
    if (backend) {
        s->backend.context = backend->context;
        s->backend.write = backend->write;
        s->backend.recover = backend->recover;
        s->has_backend = 1;
        s->recovery_required = 1;
    }
    return 1;
}

void gs_disconnect(gs_session *s) {
    if (!s)
        return;
    s->negotiated = 0;
    s->last_token = 0;
    s->receipt = 0;
    discard(s, GS_IDLE);
}

void gs_tick(gs_session *s, uint32_t now_ms) {
    if (!s || s->transaction != GS_STAGING)
        return;
    uint32_t elapsed = now_ms - s->observed_ms;
    s->observed_ms = now_ms;
    if (elapsed >= s->remaining_ms)
        discard(s, GS_TIMED_OUT);
    else
        s->remaining_ms = (uint16_t)(s->remaining_ms - elapsed);
}

int gs_namespace_reserved(const uint8_t *frame, size_t length) {
    return frame && length && frame[0] == GS_NAMESPACE;
}

int gs_legacy_mutation_blocked(const gs_session *s) {
    (void)s;
    return 1;
}

static gs_status capabilities(const gs_session *s) {
    return s->recovery_required ? GS_CAP_RECOVERY
           : s->has_backend     ? GS_CAP_READY
                                : GS_CAP_UNAVAILABLE;
}

static gs_status fragment(gs_session *s, const uint8_t *p, unsigned length) {
    unsigned offset = p[0], count = length - 1;
    if (offset >= GC_SNAPSHOT_SIZE || count > GC_SNAPSHOT_SIZE - offset)
        return GS_BAD_FRAME;
    /* Check the whole fragment before any store, including overlapping ranges. */
    for (unsigned i = 0; i < count; ++i) {
        unsigned at = offset + i;
        if ((s->coverage[at / 8] & (1u << (at % 8))) && s->snapshot[at] != p[i + 1]) {
            discard(s, GS_CONFLICTED);
            return GS_CONFLICT;
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        unsigned at = offset + i;
        uint8_t mask = (uint8_t)(1u << (at % 8));
        if (!(s->coverage[at / 8] & mask))
            ++s->received;
        s->coverage[at / 8] |= mask;
        s->snapshot[at] = p[i + 1];
    }
    return GS_OK;
}

static gs_status commit(gs_session *s) {
    gc_config next;
    gs_write_result result;
    if (s->received != GC_SNAPSHOT_SIZE)
        return GS_INCOMPLETE;
    if (!gc_decode(&next, s->snapshot, sizeof s->snapshot))
        return GS_BAD_SNAPSHOT;
    if (!s->has_backend)
        return GS_UNAVAILABLE;
    if (s->generation == UINT32_MAX)
        return GS_EXHAUSTED;
    if (equal((const uint8_t *)&next, (const uint8_t *)&s->live, sizeof next)) {
        s->receipt = s->durable_receipt;
        s->completion = GS_NO_CHANGE;
        discard(s, GS_FINISHED);
        return GS_NO_CHANGE;
    }
    result = s->backend.write(s->backend.context, s->model, s->session, s->last_token,
                              s->generation, s->snapshot);
    if (result.outcome == GS_STORE_UNCHANGED) {
        discard(s, GS_FAILED);
        return GS_WRITE_UNCHANGED;
    }
    if (result.outcome != GS_STORE_COMMITTED || !result.receipt) {
        s->recovery_required = 1;
        discard(s, GS_UNCERTAIN);
        return GS_RECOVERY_REQUIRED;
    }
    copy_bytes(&s->live, &next, sizeof next);
    ++s->generation;
    s->receipt = result.receipt;
    s->durable_receipt = result.receipt;
    s->completion = GS_COMMITTED;
    discard(s, GS_FINISHED);
    return GS_COMMITTED;
}

static gs_status recover(gs_session *s) {
    uint8_t bytes[GC_SNAPSHOT_SIZE];
    gc_config next;
    uint32_t receipt = 0;
    if (!s->has_backend)
        return GS_UNAVAILABLE;
    if (!s->recovery_required)
        return GS_BAD_FRAME;
    if (s->generation == UINT32_MAX)
        return GS_EXHAUSTED;
    /* A broken callback failing to fill all outputs cannot expose stack data. */
    clear_bytes(bytes, sizeof bytes);
    if (s->backend.recover(s->backend.context, s->model, bytes, &receipt) != 1 || !receipt ||
        !gc_decode(&next, bytes, sizeof bytes))
        return GS_RECOVERY_REQUIRED;
    copy_bytes(&s->live, &next, sizeof next);
    ++s->generation;
    s->durable_receipt = receipt;
    s->recovery_required = 0;
    gs_disconnect(s); /* Fresh negotiation required, even if recovered old data. */
    s->receipt = receipt;
    return GS_RECOVERED;
}

static gs_status dispatch(gs_session *s, const uint8_t *f, uint32_t now, uint8_t *out) {
    uint32_t sid = read_le(f + 8, 4), token = read_le(f + 12, 4);
    uint32_t generation = read_le(f + 16, 4);
    unsigned op = f[5], length = f[20];
    if (f[0] != GS_NAMESPACE || f[1] != 'I' || f[2] != 'G' || f[3] != 'S')
        return GS_BAD_FRAME;
    if (f[4] != GS_VERSION)
        return GS_BAD_VERSION;
    if (f[6] != s->model)
        return GS_BAD_MODEL;
    if (f[7] || length > GS_PAYLOAD_SIZE || op < GS_CAPS || op > GS_RECOVER)
        return GS_BAD_FRAME;
    for (unsigned i = 21 + length; i < GS_FRAME_SIZE; ++i)
        if (f[i])
            return GS_BAD_FRAME;
    if ((op == GS_HELLO && length != GS_PAYLOAD_SIZE) ||
        (op == GS_FRAGMENT && (length < 2 || length > GS_PAYLOAD_SIZE)) ||
        (op == GS_READ && length != 1) ||
        (op != GS_HELLO && op != GS_FRAGMENT && op != GS_READ && length))
        return GS_BAD_FRAME;
    if (op == GS_CAPS) {
        if (sid || token || generation)
            return GS_BAD_FRAME;
        shape(out + 21);
        out[20] = GS_PAYLOAD_SIZE;
        return capabilities(s);
    }
    if (op == GS_HELLO) {
        uint8_t wanted[GS_PAYLOAD_SIZE];
        shape(wanted);
        if (!equal(f + 21, wanted, sizeof wanted))
            return GS_BAD_SHAPE;
        if (sid)
            return GS_BAD_SESSION;
        if (!token || token <= s->hello_sequence)
            return GS_BAD_TOKEN;
        if (generation != s->generation)
            return GS_STALE_GENERATION;
        if (s->session == UINT32_MAX)
            return GS_EXHAUSTED;
        gs_disconnect(s);
        ++s->session;
        s->hello_sequence = token;
        s->negotiated = 1;
        write_le(out + 8, s->session, 4);
        shape(out + 21);
        out[20] = GS_PAYLOAD_SIZE;
        return capabilities(s);
    }
    if (!s->negotiated || !sid || sid != s->session)
        return GS_BAD_SESSION;
    if (op == GS_READ || op == GS_RECOVER) {
        if (token)
            return GS_BAD_TOKEN;
        if (generation != s->generation)
            return GS_STALE_GENERATION;
        if (op == GS_RECOVER) {
            gs_status status = recover(s);
            if (status == GS_RECOVERED) {
                write_le(out + 21, s->receipt, 4);
                out[20] = 4;
            }
            return status;
        }
        if (f[21] >= GC_SNAPSHOT_SIZE)
            return GS_BAD_FRAME;
        {
            uint8_t bytes[GC_SNAPSHOT_SIZE];
            unsigned count = GC_SNAPSHOT_SIZE - f[21];
            if (count > 10)
                count = 10;
            (void)gc_encode(&s->live, bytes, sizeof bytes);
            out[21] = f[21];
            copy_bytes(out + 22, bytes + f[21], count);
            out[20] = (uint8_t)(count + 1);
        }
        return GS_CACHED; /* Never labeled durable readback. */
    }
    if (s->recovery_required)
        return GS_RECOVERY_REQUIRED;
    if (!token)
        return GS_BAD_TOKEN;
    if (op == GS_BEGIN) {
        if (generation != s->generation)
            return GS_STALE_GENERATION;
        if (s->transaction == GS_STAGING) {
            if (token != s->last_token)
                return GS_BUSY;
            return GS_OK; /* A repeated BEGIN never replenishes the timer. */
        }
        if (token <= s->last_token)
            return GS_BAD_TOKEN;
        s->last_token = token;
        s->transaction_generation = generation;
        s->receipt = 0;
        discard(s, GS_STAGING);
        s->observed_ms = now;
        s->remaining_ms = GS_TIMEOUT_MS;
        return GS_OK;
    }
    if (token != s->last_token)
        return GS_BAD_TOKEN;
    if (generation != s->transaction_generation)
        return GS_STALE_GENERATION;
    if (s->transaction == GS_FINISHED && op == GS_COMMIT) {
        write_le(out + 21, s->receipt, 4);
        out[20] = 4;
        return s->completion == GS_COMMITTED ? GS_REPLAY_COMMITTED : GS_NO_CHANGE;
    }
    if (generation != s->generation)
        return GS_STALE_GENERATION;
    if (s->transaction == GS_TIMED_OUT)
        return GS_EXPIRED;
    if (s->transaction == GS_CONFLICTED)
        return GS_CONFLICT;
    if (s->transaction == GS_FAILED)
        return GS_WRITE_UNCHANGED;
    if (s->transaction != GS_STAGING)
        return GS_BAD_TOKEN;
    if (op == GS_ABORT) {
        discard(s, GS_ABORTED);
        return GS_OK;
    }
    if (op == GS_FRAGMENT)
        return fragment(s, f + 21, length);
    if (op == GS_COMMIT) {
        gs_status status = commit(s);
        if (status == GS_COMMITTED || status == GS_NO_CHANGE) {
            write_le(out + 21, s->receipt, 4);
            out[20] = 4;
        }
        return status;
    }
    return GS_BAD_FRAME;
}

int gs_handle(gs_session *s, const uint8_t *request, size_t length, uint32_t now_ms, uint8_t *reply,
              size_t reply_length) {
    uint8_t f[GS_FRAME_SIZE], out[GS_FRAME_SIZE];
    gs_status status;
    if (!s || !request || !reply || reply_length != GS_FRAME_SIZE)
        return 0;
    clear_bytes(out, sizeof out);
    out[0] = GS_NAMESPACE;
    out[1] = 'I';
    out[2] = 'G';
    out[3] = 'S';
    out[4] = GS_VERSION;
    out[6] = (uint8_t)s->model;
    gs_tick(s, now_ms);
    if (length != GS_FRAME_SIZE)
        status = GS_BAD_FRAME;
    else {
        copy_bytes(f, request, sizeof f);
        out[5] = (uint8_t)(f[5] | 0x80u);
        copy_bytes(out + 8, f + 8, 8);
        status = dispatch(s, f, now_ms, out);
    }
    out[7] = (uint8_t)status;
    write_le(out + 16, s->generation, 4);
    copy_bytes(reply, out, sizeof out);
    return 1;
}
