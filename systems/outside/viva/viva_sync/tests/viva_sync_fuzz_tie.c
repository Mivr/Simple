#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

enum {
    MISS_CALL = 5,
    MISS_OPERATION = 6,
    MISS_SERVICE = 7,
    TIE_OPERATIONS = 8,
    OTHER_SYSTEM = BENCH_SYSTEM + 1,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    OUTCOMES = 12
};

static void put32(unsigned char *payload, size_t offset, uint32_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static void put16(unsigned char *payload, size_t offset, uint16_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static void tie_done(const viva_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    uint32_t miss = (tie >> 1) & 7u;
    put32(payload, offsetof(outcall_done, call), sync->call + (miss == MISS_CALL ? 1u : 0u));
    put16(payload, offsetof(outcall_done, operation), (uint16_t)(sync->operation + (miss == MISS_OPERATION ? 1u : 0u)));
    put16(payload, offsetof(outcall_done, service), miss == MISS_SERVICE ? 0u : (uint16_t)VIVA_SYNC_SERVICE);
    if ((tie & 16u) != 0) payload[offsetof(outcall_done, outcome)] = (uint8_t)((tie >> 5) % OUTCOMES);
    if ((tie & 0x60u) == 0x60u) put16(payload, offsetof(outcall_done, http_status), HTTP_UNAUTHORIZED);
    if ((tie & 0x60u) == 0x40u) put16(payload, offsetof(outcall_done, http_status), HTTP_FORBIDDEN);
}

static void tie_refused(const viva_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    uint64_t seq = sync->pending[(tie >> 1) % VIVA_SYNC_PENDING_CAP].seq;
    memcpy(payload + offsetof(ev_step_refused, origin_seq), &seq, sizeof seq);
    put16(payload, offsetof(ev_step_refused, origin_system), (tie & 16u) != 0 ? OTHER_SYSTEM : BENCH_SYSTEM);
}

static int32_t tie_night(const viva_sync_sync *sync, uint8_t tie) {
    if ((tie & 2u) != 0) return sync->failing_night;
    return sync->pending[(tie >> 2) % VIVA_SYNC_PENDING_CAP].night;
}

static bool tie_pair(const viva_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    size_t kind_at, subject_at;
    if (entry == &notify_raise_entry || entry == &notify_opened_entry) {
        kind_at = offsetof(notify_raise, kind);
        subject_at = offsetof(notify_raise, subject);
    } else if (entry == &notify_rejected_entry) {
        kind_at = offsetof(notify_rejected, kind);
        subject_at = offsetof(notify_rejected, subject);
    } else if (entry == &viva_raise_refused_entry) {
        kind_at = offsetof(viva_raise_refused, kind);
        subject_at = offsetof(viva_raise_refused, subject);
    } else {
        return false;
    }
    put16(payload, kind_at, VIVA_NOTIFY_ADAPTER_FAILING);
    fuzz_subject(tie_night(sync, tie), payload + subject_at);
    return true;
}

static bool tie_call(const viva_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    if (entry == &viva_started_entry) {
        put32(payload, offsetof(viva_started, call), fuzz_next(sync->call) + ((tie >> 1) & 1u));
        put16(payload, offsetof(viva_started, operation), (uint16_t)((tie >> 2) % TIE_OPERATIONS));
        return true;
    }
    if (entry == &viva_ended_entry) {
        put32(payload, offsetof(viva_ended, call), sync->call + ((tie >> 1) & 1u));
        put16(payload, offsetof(viva_ended, operation), sync->operation);
        return true;
    }
    return false;
}

void fuzz_tie(const viva_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    if ((tie & 1u) == 0 || tie_call(sync, entry, payload, tie) || tie_pair(sync, entry, payload, tie)) return;
    if (entry == &outcall_done_entry) tie_done(sync, payload, tie);
    if (entry == &clock_tick_entry) put32(payload, offsetof(clock_tick, missed), (tie >> 1) & 3u);
    if (entry == &ev_rt_step_refused_entry) tie_refused(sync, payload, tie);
    if (entry == &viva_pull_again_entry) put16(payload, 0, (uint16_t)((tie >> 1) % TIE_OPERATIONS));
    if (entry == &sync_run_wanted_entry) payload[0] = (tie & 2u) != 0 ? (uint8_t)SYNC_ADAPTER_VIVA : payload[0];
}
