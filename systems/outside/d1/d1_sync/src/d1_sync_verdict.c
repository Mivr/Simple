#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static d1_sync_stream *stream_of(d1_sync_turn *turn) {
    return &turn->sync->stream[turn->stream_at];
}

static bool more_pages(const d1_sync_stream *stream, uint16_t rows, uint16_t limit, uint16_t pages_max) {
    return rows == limit && stream->pages < pages_max;
}

static void page_rows(d1_sync_turn *turn, const d1_done_page *done, uint16_t limit, uint16_t pages_max) {
    d1_sync_stream *stream = stream_of(turn);
    d1_arg_page next;
    memcpy(&next, stream->next, sizeof next);
    stream->skipped = d1_sync_add_count(stream->skipped, done->skipped);
    stream->pages = d1_sync_add_count(stream->pages, 1);
    if (!more_pages(stream, done->rows, limit, pages_max)) {
        d1_sync_complete(turn);
        return;
    }
    memcpy(next.after_row, done->last_row, sizeof next.after_row);
    memcpy(next.after_issued, done->last_issued, sizeof next.after_issued);
    next.page = d1_sync_add_count(next.page, 1);
    next.flags = done->flags;
    memcpy(stream->next, &next, sizeof next);
}

static bool above_cursor(const d1_sync_sync *sync, int64_t key_ms, const uint8_t identity[D1_ID_BYTES]) {
    if (key_ms != sync->cursor_ms) return key_ms > sync->cursor_ms;
    return memcmp(identity, sync->cursor_id, sizeof sync->cursor_id) > 0;
}

static void changed_rows(d1_sync_turn *turn, const d1_done_changed *done) {
    d1_sync_sync *sync = turn->sync;
    d1_sync_stream *stream = stream_of(turn);
    d1_arg_changed next;
    memcpy(&next, stream->next, sizeof next);
    if (done->rows > 0 && above_cursor(sync, done->last_ms, done->last_id)) {
        sync->cursor_ms = done->last_ms;
        memcpy(sync->cursor_id, done->last_id, sizeof sync->cursor_id);
    }
    stream->skipped = d1_sync_add_count(stream->skipped, done->skipped);
    stream->pages = d1_sync_add_count(stream->pages, 1);
    if (!more_pages(stream, done->rows, D1_SYNC_RESV_PAGE, D1_SYNC_RESV_PAGES_MAX)) {
        d1_sync_complete(turn);
        return;
    }
    next.from_ms = done->last_ms;
    memcpy(next.from_id, done->last_id, sizeof next.from_id);
    next.page = d1_sync_add_count(next.page, 1);
    memcpy(stream->next, &next, sizeof next);
}

static void missing_rows(d1_sync_turn *turn) {
    d1_sync_stream *stream = stream_of(turn);
    d1_arg_missing sent, next;
    memcpy(&sent, stream->next, sizeof sent);
    stream->pages = d1_sync_add_count(stream->pages, 1);
    if (!more_pages(stream, sent.count, D1_SYNC_MISSING_PAGE, D1_SYNC_MISSING_PAGES_MAX)) {
        d1_sync_complete(turn);
        return;
    }
    memset(&next, 0, sizeof next);
    memcpy(next.after, sent.upto, sizeof next.after);
    memcpy(stream->next, &next, sizeof next);
}

static void stream_rows(d1_sync_turn *turn, const uint8_t done[D1_DONE_BYTES]) {
    d1_done_page page;
    d1_done_changed changed;
    memcpy(&page, done, sizeof page);
    memcpy(&changed, done, sizeof changed);
    if (turn->stream_at == D1_SYNC_STREAM_RESV_CHANGED) changed_rows(turn, &changed);
    if (turn->stream_at == D1_SYNC_STREAM_EVENTS) page_rows(turn, &page, D1_SYNC_EVENTS_PAGE, D1_SYNC_EVENTS_PAGES_MAX);
    if (turn->stream_at == D1_SYNC_STREAM_SERIES) page_rows(turn, &page, D1_SYNC_SERIES_PAGE, D1_SYNC_SERIES_PAGES_MAX);
    if (turn->stream_at == D1_SYNC_STREAM_RESV_ALL) page_rows(turn, &page, D1_SYNC_RESV_PAGE, D1_SYNC_RESV_PAGES_MAX);
    if (turn->stream_at == D1_SYNC_STREAM_RESV_MISSING) missing_rows(turn);
}

static void settle(d1_sync_sync *sync) {
    sync->push_change = 0;
    sync->push_rounds = 0;
    sync->push_phase = D1_SYNC_PHASE_CHECK;
    d1_sync_set_count(sync, D1_SYNC_COUNT_PUSH, 0);
}

static void check_verdict(d1_sync_turn *turn, uint8_t verdict) {
    d1_sync_sync *sync = turn->sync;
    if (verdict == D1_DONE_APPLIED || verdict == D1_DONE_FAILED) {
        settle(sync);
    } else if (verdict == D1_DONE_NOT_APPLIED) {
        sync->push_phase = D1_SYNC_PHASE_PUSH;
        d1_sync_set_count(sync, D1_SYNC_COUNT_PUSH,
                          sync->push_rounds == 0 ? 0u : (uint32_t)d1_sync_retry_s(sync->push_rounds));
    } else {
        d1_sync_failure(turn, 0);
    }
}

static void push_verdict(d1_sync_turn *turn, uint8_t verdict) {
    d1_sync_sync *sync = turn->sync;
    if (verdict == D1_DONE_APPLIED || verdict == D1_DONE_FAILED) {
        settle(sync);
    } else if (verdict == D1_DONE_UNSURE) {
        sync->push_phase = D1_SYNC_PHASE_CHECK;
        if (sync->push_rounds < UINT8_MAX) sync->push_rounds++;
        d1_sync_set_count(sync, D1_SYNC_COUNT_PUSH, 0);
    } else {
        d1_sync_failure(turn, 0);
    }
}

void d1_sync_verdict(d1_sync_turn *turn, const uint8_t done[D1_DONE_BYTES]) {
    uint8_t verdict = done[0];
    if (turn->stream_at < D1_SYNC_STREAMS && verdict == D1_DONE_ROWS) {
        stream_rows(turn, done);
    } else if (turn->stream_at < D1_SYNC_STREAMS && verdict == D1_DONE_EMPTY_REFUSED) {
        d1_sync_complete(turn);
    } else if (turn->stream_at < D1_SYNC_STREAMS) {
        d1_sync_failure(turn, 0);
    } else if (turn->sync->operation == D1_OP_CHECK) {
        check_verdict(turn, verdict);
    } else {
        push_verdict(turn, verdict);
    }
}

static void finish(d1_sync_sync *sync, uint8_t stream_at) {
    d1_sync_stream *stream = &sync->stream[stream_at];
    stream->going = D1_SYNC_GOING_NO;
    stream->skipped_last = stream->skipped;
    d1_sync_set_count(sync, D1_SYNC_COUNT_DUE + stream_at, d1_sync_period_s(stream_at));
}

void d1_sync_complete(d1_sync_turn *turn) {
    d1_sync_sync *sync = turn->sync;
    bool whole_table;
    if (turn->stream_at >= D1_SYNC_STREAMS) return;
    whole_table = turn->stream_at == D1_SYNC_STREAM_RESV_CHANGED && stream_of(turn)->going == D1_SYNC_GOING_WHOLE_TABLE;
    finish(sync, turn->stream_at);
    if (whole_table) finish(sync, D1_SYNC_STREAM_RESV_ALL);
    if (turn->stream_at == D1_SYNC_STREAM_RESV_ALL || whole_table) {
        d1_sync_set_count(sync, D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_MISSING, 0);
    }
}
