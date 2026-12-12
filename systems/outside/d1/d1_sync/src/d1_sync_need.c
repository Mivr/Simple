#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

enum { ALL_FRESH = (1u << D1_SYNC_COUNTS) - 1u };

static const uint32_t no_work = UINT32_MAX;

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t smaller(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t push_work(const d1_sync_sync *sync, const outside_venue_venue *venue) {
    outside_venue_outbound change;
    if (sync->configured == 0 || !outside_venue_next_outbound(venue, &change)) return no_work;
    if (change.request.change == 0) return no_work;
    return change.request.change == sync->push_change ? sync->left_s[D1_SYNC_COUNT_PUSH] : 0u;
}

static bool id_after(const outside_venue_venue *venue, const uint8_t *after) {
    for (size_t index = 0; index < OUTSIDE_VENUE_RECORDS_CAP; index++) {
        const outside_venue_record *record = outside_venue_record_at(venue, index);
        if (record == NULL) continue;
        if (after == NULL || memcmp(record->core.reservation, after, OUTSIDE_VENUE_ID_BYTES) > 0) return true;
    }
    return false;
}

static bool going_ready(const outside_venue_venue *venue, uint8_t stream, const d1_sync_stream *part) {
    d1_arg_missing from;
    if (part->going == D1_SYNC_GOING_NO) return false;
    if (stream != D1_SYNC_STREAM_RESV_MISSING) return true;
    memcpy(&from, part->next, sizeof from);
    return id_after(venue, from.from_lowest != 0 ? NULL : from.after);
}

static bool due_ready(const outside_venue_venue *venue, uint8_t stream) {
    return stream != D1_SYNC_STREAM_RESV_MISSING || id_after(venue, NULL);
}

static uint32_t pull_work(const d1_sync_sync *sync, const outside_venue_venue *venue) {
    uint32_t work = no_work;
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        if (going_ready(venue, stream, &sync->stream[stream])) return 0u;
    }
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        if (due_ready(venue, stream)) work = smaller(work, sync->left_s[D1_SYNC_COUNT_DUE + stream]);
    }
    return work;
}

static uint32_t gate_of(const d1_sync_sync *sync) {
    uint32_t hold = sync->left_s[D1_SYNC_COUNT_HOLD];
    return larger(sync->left_s[D1_SYNC_COUNT_RETRY], hold > D1_SYNC_HOLD_LIMIT_S ? hold - D1_SYNC_HOLD_LIMIT_S : 0u);
}

static clockwake_need plain(uint32_t seconds) {
    return (clockwake_need){.seconds = seconds, .data_time = false};
}

clockwake_need d1_sync_need(const d1_sync_sync *sync, const outside_venue_venue *venue, int64_t time_us) {
    uint32_t work;
    if (sync == NULL || venue == NULL) return plain(0);
    if ((sync->fresh & ALL_FRESH) != 0u) return plain(1);
    if (d1_sync_operation_known(sync->operation)) return plain(larger(1u, sync->left_s[D1_SYNC_COUNT_CALL]));
    if (time_us == INT64_MIN || d1_sync_seconds(time_us) <= 0) return clockwake_data(0, false);
    if (sync->not_configured != 0) return plain(0);
    work = smaller(push_work(sync, venue), pull_work(sync, venue));
    if (work == no_work) return plain(0);
    return plain(larger(1u, larger(gate_of(sync), work)));
}
