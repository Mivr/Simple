#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_fuzz.h"

typedef struct model_turn {
    d1_sync_sync *sync;
    uint8_t stream;
    uint8_t reserved[7];
} model_turn;

static const uint16_t page_limits[D1_SYNC_STREAMS] = {D1_SYNC_RESV_PAGE, D1_SYNC_EVENTS_PAGE, D1_SYNC_SERIES_PAGE,
                                                      D1_SYNC_RESV_PAGE, D1_SYNC_MISSING_PAGE};
static const uint16_t pages_most[D1_SYNC_STREAMS] = {D1_SYNC_RESV_PAGES_MAX, D1_SYNC_EVENTS_PAGES_MAX,
                                                     D1_SYNC_SERIES_PAGES_MAX, D1_SYNC_RESV_PAGES_MAX,
                                                     D1_SYNC_MISSING_PAGES_MAX};
static const uint32_t periods[D1_SYNC_STREAMS] = {D1_SYNC_RESV_PERIOD_S, D1_SYNC_CALENDAR_PERIOD_S,
                                                  D1_SYNC_CALENDAR_PERIOD_S, D1_SYNC_RECONCILE_PERIOD_S,
                                                  D1_SYNC_RECONCILE_PERIOD_S};

static uint16_t plus(uint16_t count, uint16_t more) {
    uint32_t sum = (uint32_t)count + more;
    return sum < UINT16_MAX ? (uint16_t)sum : UINT16_MAX;
}

static void abandon(model_turn *turn) {
    if (turn->stream < D1_SYNC_STREAMS) turn->sync->stream[turn->stream].going = D1_SYNC_GOING_NO;
    else turn->sync->push_phase = D1_SYNC_PHASE_CHECK;
}

static void failure(model_turn *turn, uint32_t retry_after_s) {
    d1_sync_sync *sync = turn->sync;
    if (sync->streak < UINT8_MAX) sync->streak++;
    fuzz_set(sync, D1_SYNC_COUNT_RETRY, (uint32_t)fuzz_wait(sync->streak, retry_after_s));
    abandon(turn);
}

static void clear_push(d1_sync_sync *sync) {
    sync->push_change = 0;
    sync->push_rounds = 0;
    sync->push_phase = D1_SYNC_PHASE_CHECK;
    fuzz_set(sync, D1_SYNC_COUNT_PUSH, 0);
}

static void finish(d1_sync_sync *sync, uint8_t stream) {
    sync->stream[stream].going = D1_SYNC_GOING_NO;
    sync->stream[stream].skipped_last = sync->stream[stream].skipped;
    fuzz_set(sync, D1_SYNC_COUNT_DUE + stream, periods[stream]);
}

static void complete(model_turn *turn) {
    d1_sync_sync *sync = turn->sync;
    bool whole = turn->stream == D1_SYNC_STREAM_RESV_CHANGED &&
                 sync->stream[turn->stream].going == D1_SYNC_GOING_WHOLE_TABLE;
    finish(sync, turn->stream);
    if (whole) finish(sync, D1_SYNC_STREAM_RESV_ALL);
    if (whole || turn->stream == D1_SYNC_STREAM_RESV_ALL) fuzz_set(sync, D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_MISSING, 0);
}

static bool page_more(model_turn *turn, uint16_t rows, uint16_t skipped) {
    d1_sync_stream *stream = &turn->sync->stream[turn->stream];
    stream->skipped = plus(stream->skipped, skipped);
    stream->pages = plus(stream->pages, 1);
    if (rows == page_limits[turn->stream] && stream->pages < pages_most[turn->stream]) return true;
    complete(turn);
    return false;
}

static void changed_rows(model_turn *turn, const d1_done_changed *done) {
    d1_sync_sync *sync = turn->sync;
    d1_arg_changed next;
    bool later = done->last_ms > sync->cursor_ms ||
                 (done->last_ms == sync->cursor_ms && memcmp(done->last_id, sync->cursor_id, D1_ID_BYTES) > 0);
    if (done->rows > 0 && later) {
        sync->cursor_ms = done->last_ms;
        memcpy(sync->cursor_id, done->last_id, D1_ID_BYTES);
    }
    if (!page_more(turn, done->rows, done->skipped)) return;
    memcpy(&next, sync->stream[turn->stream].next, sizeof next);
    next.from_ms = done->last_ms;
    memcpy(next.from_id, done->last_id, D1_ID_BYTES);
    next.page = plus(next.page, 1);
    memcpy(sync->stream[turn->stream].next, &next, sizeof next);
}

static void listed_rows(model_turn *turn, const d1_done_page *done) {
    d1_sync_stream *stream = &turn->sync->stream[turn->stream];
    d1_arg_page next;
    if (!page_more(turn, done->rows, done->skipped)) return;
    memcpy(&next, stream->next, sizeof next);
    memcpy(next.after_row, done->last_row, D1_ID_BYTES);
    memcpy(next.after_issued, done->last_issued, D1_ID_BYTES);
    next.page = plus(next.page, 1);
    next.flags = done->flags;
    memcpy(stream->next, &next, sizeof next);
}

static void missing_rows(model_turn *turn) {
    d1_sync_stream *stream = &turn->sync->stream[turn->stream];
    d1_arg_missing sent, next;
    memcpy(&sent, stream->next, sizeof sent);
    if (!page_more(turn, sent.count, 0)) return;
    memset(&next, 0, sizeof next);
    memcpy(next.after, sent.upto, D1_ID_BYTES);
    memcpy(stream->next, &next, sizeof next);
}

static void rows(model_turn *turn, const uint8_t done[D1_DONE_BYTES]) {
    d1_done_changed changed;
    d1_done_page page;
    memcpy(&changed, done, sizeof changed);
    memcpy(&page, done, sizeof page);
    if (turn->stream == D1_SYNC_STREAM_RESV_CHANGED) changed_rows(turn, &changed);
    else if (turn->stream == D1_SYNC_STREAM_RESV_MISSING) missing_rows(turn);
    else listed_rows(turn, &page);
}

static void change_verdict(model_turn *turn, uint8_t verdict) {
    d1_sync_sync *sync = turn->sync;
    if (verdict == D1_DONE_APPLIED || verdict == D1_DONE_FAILED) {
        clear_push(sync);
    } else if (sync->operation == D1_OP_CHECK && verdict == D1_DONE_NOT_APPLIED) {
        sync->push_phase = D1_SYNC_PHASE_PUSH;
        fuzz_set(sync, D1_SYNC_COUNT_PUSH, sync->push_rounds == 0 ? 0u : (uint32_t)fuzz_retry(sync->push_rounds));
    } else if (sync->operation == D1_OP_PUSH && verdict == D1_DONE_UNSURE) {
        sync->push_phase = D1_SYNC_PHASE_CHECK;
        if (sync->push_rounds < UINT8_MAX) sync->push_rounds++;
        fuzz_set(sync, D1_SYNC_COUNT_PUSH, 0);
    } else {
        failure(turn, 0);
    }
}

static void answered(model_turn *turn, const uint8_t done[D1_DONE_BYTES]) {
    d1_sync_sync *sync = turn->sync;
    if (sync->operation != D1_OP_CHECK || done[0] != D1_DONE_NOT_APPLIED) sync->streak = 0;
    if (turn->stream >= D1_SYNC_STREAMS) {
        change_verdict(turn, done[0]);
        return;
    }
    sync->configured = 1;
    if (done[0] == D1_DONE_ROWS) rows(turn, done);
    else if (done[0] == D1_DONE_EMPTY_REFUSED) complete(turn);
    else failure(turn, 0);
}

static void failed(model_turn *turn, uint8_t outcome, uint32_t retry_after_s) {
    uint32_t capped = retry_after_s < D1_SYNC_RETRY_AFTER_MAX_S ? retry_after_s : D1_SYNC_RETRY_AFTER_MAX_S;
    int64_t wait;
    failure(turn, retry_after_s);
    wait = fuzz_wait(turn->sync->streak, retry_after_s);
    if (outcome == OUTCALL_OUTCOME_UNAUTHORIZED) {
        fuzz_set(turn->sync, D1_SYNC_COUNT_RETRY, capped > D1_SYNC_UNAUTHORIZED_WAIT_S ? capped : D1_SYNC_UNAUTHORIZED_WAIT_S);
    } else if (outcome == OUTCALL_OUTCOME_LIMITED) {
        fuzz_set(turn->sync, D1_SYNC_COUNT_RETRY, (uint32_t)(wait > D1_SYNC_LIMITED_WAIT_S ? wait : D1_SYNC_LIMITED_WAIT_S));
    }
}

void fuzz_end_model(d1_sync_sync *expected, const d1_ended *ended) {
    model_turn turn = {.sync = expected, .stream = fuzz_stream_of(expected->operation)};
    uint8_t outcome = ended->outcome > OUTCALL_OUTCOME_LOST ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : ended->outcome;
    if (outcome == OUTCALL_OUTCOME_OK) {
        answered(&turn, ended->done);
    } else if (outcome == OUTCALL_OUTCOME_REFUSED && ended->http_status == 0) {
        if (turn.stream < D1_SYNC_STREAMS) expected->not_configured = 1;
        if (turn.stream < D1_SYNC_STREAMS) abandon(&turn);
        else clear_push(expected);
    } else if (outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) {
        expected->not_configured = 1;
        abandon(&turn);
    } else {
        failed(&turn, outcome, ended->retry_after_s);
    }
    expected->operation = D1_SYNC_OPERATION_NONE;
    expected->left_s[D1_SYNC_COUNT_CALL] = 0;
}
