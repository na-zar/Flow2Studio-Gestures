/* Host-tested protocol candidate. Not a device ABI or a storage driver. */
#ifndef FLOW_GESTURE_SESSION_H
#define FLOW_GESTURE_SESSION_H

#include "gesture-config.h"

enum {
    GS_FRAME_SIZE = 32,
    GS_VERSION = 1,
    GS_MODEL84 = 84,
    GS_NAMESPACE = 0x19,
    GS_PAYLOAD_SIZE = 11,
    GS_TIMEOUT_MS = 2000,
    GS_COVERAGE_SIZE = (GC_SNAPSHOT_SIZE + 7) / 8
};

typedef enum {
    GS_CAPS = 1,
    GS_HELLO,
    GS_BEGIN,
    GS_FRAGMENT,
    GS_COMMIT,
    GS_ABORT,
    GS_READ,
    GS_RECOVER
} gs_operation;

typedef enum {
    GS_OK = 0,
    GS_BAD_FRAME,
    GS_BAD_VERSION,
    GS_BAD_MODEL,
    GS_BAD_SHAPE,
    GS_BAD_SESSION,
    GS_BAD_TOKEN,
    GS_STALE_GENERATION,
    GS_BUSY,
    GS_INCOMPLETE,
    GS_CONFLICT,
    GS_EXPIRED,
    GS_BAD_SNAPSHOT,
    GS_UNAVAILABLE,
    GS_RECOVERY_REQUIRED,
    GS_WRITE_UNCHANGED,
    GS_COMMITTED,
    GS_REPLAY_COMMITTED,
    GS_NO_CHANGE,
    GS_EXHAUSTED,
    GS_CAP_UNAVAILABLE,
    GS_CAP_READY,
    GS_CAP_RECOVERY,
    GS_CACHED,
    GS_RECOVERED
} gs_status;

typedef enum {
    GS_STORE_UNCHANGED = 0,
    GS_STORE_COMMITTED = 1,
    GS_STORE_UNKNOWN = 2
} gs_store_outcome;

typedef struct {
    gs_store_outcome outcome;
    uint32_t receipt; /* nonzero only for justified durable completion */
} gs_write_result;

/* TRUSTED lower contracts, not verified by this module:
 * write: UNCHANGED preserves prior durable state; COMMITTED + nonzero receipt
 * means the exact complete snapshot is durably recoverable; anything ambiguous
 * must be UNKNOWN. No RAM equality shortcut may establish COMMITTED.
 * recover: exactly 1 attests a coherent, model-correct, physically validated
 * durable snapshot and nonzero receipt. Failure must return 0 (no publication).
 * Must serialize all owners, preserve unrelated data and remain bounded.
 * Neither callback may reenter, mutate session memory or retain stack pointers.
 */
typedef struct {
    void *context;
    gs_write_result (*write)(void *context, uint16_t model, uint32_t session, uint32_t token,
                             uint32_t expected_generation,
                             const uint8_t snapshot[GC_SNAPSHOT_SIZE]);
    int (*recover)(void *context, uint16_t model, uint8_t snapshot[GC_SNAPSHOT_SIZE],
                   uint32_t *receipt);
} gs_backend;

typedef enum {
    GS_IDLE = 0,
    GS_STAGING,
    GS_TIMED_OUT,
    GS_CONFLICTED,
    GS_FINISHED,
    GS_FAILED,
    GS_UNCERTAIN,
    GS_ABORTED
} gs_transaction_state;

/* Caller-owned implementation state; initialize via gs_init, then treat as
 * private. No heap/globals/IO. Serialize calls and external config publication.
 * initial is a cached config, not an attestation of durable storage.
 */
typedef struct {
    gc_config live;
    gs_backend backend;
    uint32_t generation, session, hello_sequence, last_token;
    uint32_t transaction_generation, observed_ms, receipt, durable_receipt;
    uint16_t model, remaining_ms;
    uint8_t received, negotiated, recovery_required, has_backend, transaction, completion;
    uint8_t snapshot[GC_SNAPSHOT_SIZE], coverage[GS_COVERAGE_SIZE];
} gs_session;

/* NULL backend is the default-denial mode; no commit can be saved. Supplying
 * both callbacks starts RECOVERY_REQUIRED, requiring explicit GS_RECOVER.
 * Invalid init leaves output unchanged. Arguments must not overlap session.
 */
int gs_init(gs_session *session, uint16_t model, const gc_config *initial,
            const gs_backend *backend);
/* Retains recovery, live config, generation and monotonic handshake counters;
 * discards negotiation, pending work and receipt replay. Not a reboot API.
 */
void gs_disconnect(gs_session *session);
void gs_tick(gs_session *session, uint32_t now_ms);
/* Exact framing is in ADR 0004. Reply is always 32 bytes when returning 1,
 * including malformed input errors. Returns 0 only for invalid pointer/output
 * capacity (no state change). Input/reply may overlap each other, never session.
 * now_ms: monotonic uint32 milliseconds. Observe with gs_tick or a reply-producing
 * gs_handle less than 2^32 ms apart; malformed frames still consume clock time.
 */
int gs_handle(gs_session *session, const uint8_t *request, size_t length, uint32_t now_ms,
              uint8_t *reply, size_t reply_length);
/* Any frame starting 0x19 is reserved, including unknown/malformed versions.
 * A future router must never forward it to legacy parsing after rejection.
 */
int gs_namespace_reserved(const uint8_t *frame, size_t length);
/* Always fences legacy mutations for this independent-config candidate,
 * including NULL state. NOT installed in OEM/reset/bulk paths by this module.
 */
int gs_legacy_mutation_blocked(const gs_session *session);

#endif
