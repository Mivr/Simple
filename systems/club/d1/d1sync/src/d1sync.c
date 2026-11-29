#include <string.h>

#include "systems/club/d1/d1sync/src/d1sync_internal.h"

static const ev_type_t *own_row(uint16_t type) {
    size_t index;
    for (index = 0; index < d1sync_n_types; index++) {
        if (d1sync_types[index].id == type) return &d1sync_types[index];
    }
    return NULL;
}

static bool first_page(uint8_t stream, const uint8_t arg[CLUB_NET_ARG_BYTES]) {
    d1_arg_page_t page;
    d1_arg_changed_t changed;
    d1_arg_missing_t missing;
    memcpy(&page, arg, sizeof page);
    memcpy(&changed, arg, sizeof changed);
    memcpy(&missing, arg, sizeof missing);
    if (stream == D1_STREAM_RESV_CHANGED) return changed.page == 0;
    if (stream == D1_STREAM_RESV_MISSING) return missing.from_lowest != 0;
    return page.page == 0;
}

static uint8_t going_of(const d1sync_stream_t *stream, uint8_t stream_at, const uint8_t arg[CLUB_NET_ARG_BYTES]) {
    d1_arg_changed_t changed;
    memcpy(&changed, arg, sizeof changed);
    if (!first_page(stream_at, arg)) return stream->going != D1_GOING_NO ? stream->going : (uint8_t)D1_GOING_PAGES;
    if (stream_at == D1_STREAM_RESV_CHANGED && changed.from_ms == 0) return D1_GOING_WHOLE_TABLE;
    return D1_GOING_PAGES;
}

static void start_stream(d1sync_stream_t *stream, uint8_t stream_at, const uint8_t arg[CLUB_NET_ARG_BYTES]) {
    stream->going = going_of(stream, stream_at, arg);
    if (first_page(stream_at, arg)) {
        stream->pages = 0;
        stream->skipped = 0;
    }
    memcpy(stream->next, arg, sizeof stream->next);
}

static void start_push(d1sync_run_t *run, const d1_started_t *started) {
    d1_arg_change_t change;
    memcpy(&change, started->arg, sizeof change);
    run->push.change = change.change;
    run->push.rounds = change.rounds;
    run->push.phase = started->op == D1_OP_PUSH ? (uint8_t)D1_PHASE_PUSH : (uint8_t)D1_PHASE_CHECK;
    run->push.next_utc = started->now_utc;
}

void d1_slice_start(d1sync_slice_t *sync, const d1_started_t *started) {
    d1sync_run_t *run = &sync->run;
    uint8_t stream_at = d1_stream_of(started->op);
    run->now_utc = started->now_utc;
    run->call = started->call;
    run->last_call = started->call;
    run->op = started->op;
    run->since_utc = started->now_utc;
    run->tat_utc = (run->tat_utc > started->now_utc ? run->tat_utc : started->now_utc) + D1_CALL_COST_S;
    if (stream_at < D1_STREAMS) {
        start_stream(&run->stream[stream_at], stream_at, started->arg);
    } else if (started->op == D1_OP_CHECK || started->op == D1_OP_PUSH) {
        start_push(run, started);
    }
}

void d1_slice_end(d1sync_slice_t *sync, const club_net_done_t *done) {
    d1_step_t step;
    if (sync->run.call == 0 || done->call != sync->run.call || done->op != sync->run.op) return;
    d1_step_load(&step, sync, d1_stream_of(done->op));
    d1_step_end(&step, done);
    d1_step_store(&step, sync);
}

static void wake(d1sync_slice_t *sync) {
    uint8_t stream;
    for (stream = 0; stream < D1_STREAMS; stream++) sync->run.stream[stream].due_utc = 0;
    sync->run.backoff_utc = 0;
    sync->run.push.next_utc = 0;
    sync->run.not_configured = 0;
}

static void fold_started(d1sync_slice_t *sync, const ev_t *e) {
    d1_started_t started;
    if (ev_get(e, own_row(D1_STARTED), &started, sizeof started)) d1_slice_start(sync, &started);
}

static void fold_ended(d1sync_slice_t *sync, const ev_t *e) {
    club_net_done_t done;
    if (ev_get(e, own_row(D1_ENDED), &done, sizeof done)) d1_slice_end(sync, &done);
}

void d1sync_fold(void *slice, const ev_t *e) {
    d1sync_slice_t *sync = slice;
    d1_counts_t counts;
    d1_wake_t woken;
    if (sync == NULL || e == NULL) return;
    if (e->h.type == D1_STARTED) fold_started(sync, e);
    if (e->h.type == D1_ENDED) fold_ended(sync, e);
    if (e->h.type == D1_COUNTS && ev_get(e, own_row(D1_COUNTS), &counts, sizeof counts)) sync->counts = counts;
    if (e->h.type == D1_WAKE && ev_get(e, own_row(D1_WAKE), &woken, sizeof woken)) wake(sync);
}

static uint16_t skipped_records(const d1sync_run_t *run) {
    uint32_t sum = 0;
    uint8_t stream;
    for (stream = 0; stream < D1_STREAMS; stream++) sum += run->stream[stream].skipped_last;
    return sum < D1_COUNT_MAX ? (uint16_t)sum : (uint16_t)D1_COUNT_MAX;
}

bool d1sync_status(const void *sync_slice, club_sync_status_t *out) {
    const d1sync_slice_t *sync = sync_slice;
    if (sync == NULL || out == NULL) return false;
    memset(out, 0, sizeof *out);
    out->last_ok_utc = sync->run.last_ok_utc;
    out->last_failure_utc = sync->run.last_failure_utc;
    out->waiting_changes = sync->counts.waiting;
    out->failed_changes = sync->counts.failed;
    out->last_outcome = sync->run.outcome;
    out->in_flight = sync->run.call != 0 ? 1 : 0;
    out->skipped_records = skipped_records(&sync->run);
    return true;
}
