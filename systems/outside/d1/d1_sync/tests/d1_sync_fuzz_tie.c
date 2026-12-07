#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_fuzz.h"

enum { TIE_OPERATIONS = 9, OTHER_SYSTEM = BENCH_SYSTEM + 1 };

static void put32(unsigned char *payload, size_t offset, uint32_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static void put16(unsigned char *payload, size_t offset, uint16_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static uint32_t near_call(const d1_sync_sync *sync, uint8_t tie) {
    return sync->call + ((tie >> 1) & 1u);
}

static uint16_t near_operation(const d1_sync_sync *sync, uint8_t tie) {
    return (uint16_t)(sync->operation + ((tie >> 2) & 1u));
}

static uint32_t own_change(const d1_sync_sync *sync) {
    d1_arg_change arg;
    memcpy(&arg, sync->arg, sizeof arg);
    return arg.change;
}

static void tie_done(const d1_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    put32(payload, offsetof(outcall_done, call), near_call(sync, tie));
    put16(payload, offsetof(outcall_done, operation), near_operation(sync, tie));
    put16(payload, offsetof(outcall_done, service), (tie & 8u) != 0 ? 0u : (uint16_t)D1_SYNC_SERVICE);
    if ((tie & 16u) == 0) payload[offsetof(outcall_done, outcome)] = OUTCALL_OUTCOME_OK;
    if ((tie & 32u) == 0) payload[offsetof(outcall_done, done_arg)] = (uint8_t)((tie >> 6) + D1_DONE_ROWS);
}

static void tie_refused(const d1_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    uint64_t seq = sync->book[(tie >> 1) % D1_SYNC_BOOK_CAP].seq;
    memcpy(payload + offsetof(ev_step_refused, origin_seq), &seq, sizeof seq);
    put16(payload, offsetof(ev_step_refused, origin_system), (tie & 16u) != 0 ? OTHER_SYSTEM : BENCH_SYSTEM);
}

static bool tie_call(const d1_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    if (entry == &d1_started_entry) {
        put32(payload, offsetof(d1_started, call), near_call(sync, tie));
        put16(payload, offsetof(d1_started, operation), (uint16_t)((tie >> 2) % TIE_OPERATIONS));
        return true;
    }
    if (entry == &d1_ended_entry) {
        put32(payload, offsetof(d1_ended, call), near_call(sync, tie));
        put16(payload, offsetof(d1_ended, operation), near_operation(sync, tie));
        if ((tie & 8u) == 0) payload[offsetof(d1_ended, outcome)] = (uint8_t)((tie >> 4) % (OUTCALL_OUTCOME_LOST + 2u));
        return true;
    }
    return false;
}

void d1_sync_fuzz_tie(const d1_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    if ((tie & 1u) == 0 || tie_call(sync, entry, payload, tie)) return;
    if (entry == &outcall_done_entry) tie_done(sync, payload, tie);
    if (entry == &ev_rt_step_refused_entry) tie_refused(sync, payload, tie);
    if (entry == &d1_unsure_entry) put32(payload, 0, sync->book[(tie >> 1) % D1_SYNC_BOOK_CAP].change);
    if (entry == &reservations_apply_entry || entry == &reservations_fail_entry) put32(payload, 0, own_change(sync));
    if (entry == &d1_pull_again_entry) put16(payload, 0, (uint16_t)((tie >> 1) % TIE_OPERATIONS));
    if (entry == &sync_run_wanted_entry) payload[offsetof(sync_run_wanted, adapter)] = (uint8_t)((tie >> 1) % 4u);
}
