#include <string.h>

#include "systems/club/d1/d1sync/src/d1sync_internal.h"

static bool may_call(const d1_step_t *step) {
    int64_t now = step->now_utc;
    if (now <= 0 || step->not_configured != 0) return false;
    if (step->call != 0 && now - step->since_utc < D1_STALE_S) return false;
    if (now < step->backoff_utc) return false;
    return step->tat_utc - now <= (int64_t)(D1_BURST_CALLS - 1) * D1_CALL_COST_S;
}

bool d1_change_arg(const resv_outbound_t *change, uint8_t rounds, uint8_t arg[CLUB_NET_ARG_BYTES]) {
    d1_arg_change_t out;
    const resv_request_t *request = &change->request;
    memset(&out, 0, sizeof out);
    out.change = request->change;
    out.rounds = rounds;
    out.kind = request->kind;
    out.fields = request->fields;
    out.texts = request->texts;
    memcpy(out.resv, request->resv, sizeof out.resv);
    memcpy(out.table, request->table, sizeof out.table);
    out.notes_hash = d1wire_notes_hash(change->text[RESV_TEXT_NOTES - 1]);
    out.arrival_min = request->arrival_min;
    out.party = request->party;
    memcpy(arg, &out, sizeof out);
    return out.change != 0;
}

static bool push_call(const d1_world_t *world, const d1_step_t *step, d1_call_t *call) {
    resv_outbound_t change;
    d1sync_push_t push = step->push;
    if (step->configured == 0 || !resv_next_change(world->resv, world->texts, &change)) return false;
    if (change.request.change != push.change) push = (d1sync_push_t){change.request.change, 0, 0, {0, 0}, 0};
    if (step->now_utc < push.next_utc) return false;
    call->operation = push.phase == D1_PHASE_PUSH ? (uint16_t)D1_OP_PUSH : (uint16_t)D1_OP_CHECK;
    return d1_change_arg(&change, push.rounds, call->arg);
}

static uint16_t ids_after(const resv_slice_t *resv, const uint8_t *after, uint8_t upto[16]) {
    uint8_t found[1][16];
    const uint8_t *last = after;
    uint16_t count = 0;
    while (count < D1_MISSING_PAGE && resv_record_ids(resv, last, found, 1) == 1) {
        memcpy(upto, found[0], 16);
        last = upto;
        count++;
    }
    return count;
}

static bool missing_call(const d1_world_t *world, const d1_arg_missing_t *from, d1_call_t *call) {
    d1_arg_missing_t arg;
    memset(&arg, 0, sizeof arg);
    arg.from_lowest = from->from_lowest;
    if (arg.from_lowest == 0) memcpy(arg.after, from->after, sizeof arg.after);
    arg.count = ids_after(world->resv, arg.from_lowest != 0 ? NULL : arg.after, arg.upto);
    if (arg.count == 0) return false;
    call->operation = D1_OP_RESV_MISSING;
    memcpy(call->arg, &arg, sizeof arg);
    return true;
}

static bool going_call(const d1_world_t *world, uint8_t stream, const d1sync_stream_t *view, d1_call_t *call) {
    d1_arg_missing_t from;
    if (stream == D1_STREAM_RESV_MISSING) {
        memcpy(&from, view->next, sizeof from);
        return missing_call(world, &from, call);
    }
    call->operation = d1_op_of(stream);
    memcpy(call->arg, view->next, sizeof call->arg);
    return true;
}

static void changed_from_cursor(const d1_step_t *step, d1_call_t *call) {
    d1_arg_changed_t arg;
    memset(&arg, 0, sizeof arg);
    arg.from_ms = step->cursor.k_ms - D1_OVERLAP_MS;
    if (arg.from_ms < 1) arg.from_ms = 0;
    call->operation = D1_OP_RESV_CHANGED;
    memcpy(call->arg, &arg, sizeof arg);
}

static bool calendar_empty(const d1_world_t *world, uint8_t stream) {
    const cal_entry_t *entry = NULL;
    const cal_series_t *series = NULL;
    if (stream == D1_STREAM_EVENTS) return cal_events_between(world->cal, INT64_MIN, INT64_MAX, &entry, 1) == 0;
    if (stream == D1_STREAM_SERIES) return cal_series_list(world->cal, &series, 1) == 0;
    return false;
}

static bool due_call(const d1_world_t *world, const d1_step_t *step, uint8_t stream, d1_call_t *call) {
    d1_arg_page_t page;
    d1_arg_missing_t lowest;
    if (stream == D1_STREAM_RESV_CHANGED) {
        changed_from_cursor(step, call);
        return true;
    }
    if (stream == D1_STREAM_RESV_MISSING) {
        memset(&lowest, 0, sizeof lowest);
        lowest.from_lowest = 1;
        return missing_call(world, &lowest, call);
    }
    memset(&page, 0, sizeof page);
    page.flags = D1_PAGE_GAPS_OK | (calendar_empty(world, stream) ? D1_PAGE_EMPTY_OK : 0);
    call->operation = d1_op_of(stream);
    memcpy(call->arg, &page, sizeof page);
    return true;
}

static bool pull_call(const d1_world_t *world, const d1_step_t *step, bool going, d1_call_t *call) {
    d1sync_stream_t view;
    uint8_t stream;
    for (stream = 0; stream < D1_STREAMS; stream++) {
        d1_step_view(step, world->sync, stream, &view);
        if (going && view.going != D1_GOING_NO && going_call(world, stream, &view, call)) return true;
        if (!going && view.due_utc <= step->now_utc && due_call(world, step, stream, call)) return true;
    }
    return false;
}

bool d1_next(const d1_world_t *world, const d1_step_t *step, d1_call_t *call) {
    if (!may_call(step)) return false;
    memset(call, 0, sizeof *call);
    if (push_call(world, step, call)) return true;
    memset(call, 0, sizeof *call);
    if (pull_call(world, step, true, call)) return true;
    memset(call, 0, sizeof *call);
    return pull_call(world, step, false, call);
}
