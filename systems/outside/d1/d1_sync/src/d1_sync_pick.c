#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

enum { HOLD_LIMIT_S = (D1_SYNC_BURST_CALLS - 1) * D1_SYNC_CALL_COST_S, MISSING_CHUNK = 8 };

static bool may_call(const d1_sync_sync *sync, const d1_sync_clock *clock) {
    if (clock->now_utc <= 0 || sync->not_configured != 0) return false;
    if (d1_sync_operation_known(sync->operation)) return false;
    if (!d1_sync_count_over(sync, D1_SYNC_COUNT_RETRY, clock->step_s)) return false;
    return d1_sync_left_after(sync, D1_SYNC_COUNT_HOLD, clock->step_s) <= HOLD_LIMIT_S;
}

static uint16_t ids_after(const outside_venue_venue *venue, const uint8_t *after, uint8_t upto[D1_ID_BYTES]) {
    uint8_t chunk[MISSING_CHUNK][D1_ID_BYTES];
    const uint8_t *from = after;
    uint16_t count = 0;
    size_t got = MISSING_CHUNK;
    while (count < D1_SYNC_MISSING_PAGE && got == MISSING_CHUNK) {
        got = outside_venue_record_ids(venue, from, chunk, MISSING_CHUNK);
        if (got == 0 || got > MISSING_CHUNK) return count;
        memcpy(upto, chunk[got - 1u], D1_ID_BYTES);
        from = upto;
        count = (uint16_t)(count + got);
    }
    return count;
}

static bool missing_call(const outside_venue_venue *venue, const d1_arg_missing *from, d1_started *chosen) {
    d1_arg_missing arg;
    memset(&arg, 0, sizeof arg);
    arg.from_lowest = from->from_lowest != 0 ? 1u : 0u;
    if (arg.from_lowest == 0) memcpy(arg.after, from->after, sizeof arg.after);
    arg.count = ids_after(venue, arg.from_lowest != 0 ? NULL : arg.after, arg.upto);
    if (arg.count == 0) return false;
    chosen->operation = D1_OP_RESV_MISSING;
    memcpy(chosen->arg, &arg, sizeof arg);
    return true;
}

static bool going_call(const outside_venue_venue *venue, uint8_t stream, const d1_sync_stream *view,
                       d1_started *chosen) {
    d1_arg_missing from;
    if (stream == D1_SYNC_STREAM_RESV_MISSING) {
        memcpy(&from, view->next, sizeof from);
        return missing_call(venue, &from, chosen);
    }
    chosen->operation = d1_sync_operation_of(stream);
    memcpy(chosen->arg, view->next, sizeof chosen->arg);
    return true;
}

static void changed_from_cursor(const d1_sync_sync *sync, d1_started *chosen) {
    d1_arg_changed arg;
    memset(&arg, 0, sizeof arg);
    arg.from_ms = sync->cursor_ms > D1_SYNC_OVERLAP_MS ? sync->cursor_ms - D1_SYNC_OVERLAP_MS : 0;
    chosen->operation = D1_OP_RESV_CHANGED;
    memcpy(chosen->arg, &arg, sizeof arg);
}

static bool calendar_empty(const outside_venue_venue *venue, uint8_t stream) {
    const outside_venue_event *event = NULL;
    const outside_venue_series *series = NULL;
    outside_venue_span span = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    if (stream == D1_SYNC_STREAM_EVENTS) return outside_venue_events_between(venue, &span, &event, 1) == 0;
    if (stream == D1_SYNC_STREAM_SERIES) return outside_venue_series_list(venue, &series, 1) == 0;
    return false;
}

static bool due_call(const d1_sync_sync *sync, const outside_venue_venue *venue, uint8_t stream,
                     d1_started *chosen) {
    d1_arg_page page;
    d1_arg_missing lowest;
    if (stream == D1_SYNC_STREAM_RESV_CHANGED) {
        changed_from_cursor(sync, chosen);
        return true;
    }
    if (stream == D1_SYNC_STREAM_RESV_MISSING) {
        memset(&lowest, 0, sizeof lowest);
        lowest.from_lowest = 1;
        return missing_call(venue, &lowest, chosen);
    }
    memset(&page, 0, sizeof page);
    page.flags = (uint8_t)(D1_PAGE_GAPS_OK | (calendar_empty(venue, stream) ? D1_PAGE_EMPTY_OK : 0));
    chosen->operation = d1_sync_operation_of(stream);
    memcpy(chosen->arg, &page, sizeof page);
    return true;
}

bool d1_sync_pick_pull(const d1_sync_sync *sync, const outside_venue_venue *venue, const d1_sync_clock *clock,
                       d1_started *chosen) {
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        const d1_sync_stream *view = &sync->stream[stream];
        if (view->going != D1_SYNC_GOING_NO && going_call(venue, stream, view, chosen)) return true;
    }
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        bool due = d1_sync_count_over(sync, D1_SYNC_COUNT_DUE + stream, clock->step_s);
        if (due && due_call(sync, venue, stream, chosen)) return true;
    }
    return false;
}

bool d1_sync_pick(const d1_sync_sync *sync, const outside_venue_venue *venue, const d1_sync_clock *clock,
                  d1_started *chosen) {
    if (sync == NULL || venue == NULL || clock == NULL || chosen == NULL || !may_call(sync, clock)) return false;
    memset(chosen, 0, sizeof *chosen);
    chosen->call = sync->call == UINT32_MAX ? 1u : sync->call + 1u;
    if (d1_sync_pick_push(sync, venue, clock, chosen)) return true;
    chosen->operation = D1_SYNC_OPERATION_NONE;
    memset(chosen->arg, 0, sizeof chosen->arg);
    if (d1_sync_pick_pull(sync, venue, clock, chosen)) return true;
    memset(chosen, 0, sizeof *chosen);
    return false;
}
