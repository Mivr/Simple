#include <string.h>

#include "systems/club/d1/d1sync/src/d1sync_internal.h"

static uint16_t add_count(uint16_t count, uint16_t more) {
    uint32_t sum = (uint32_t)count + more;
    return sum < D1_COUNT_MAX ? (uint16_t)sum : (uint16_t)D1_COUNT_MAX;
}

static bool more_pages(const d1_step_t *step, uint16_t rows, uint16_t limit, uint16_t pages_max) {
    return rows == limit && step->stream.pages < pages_max;
}

static void page_rows(d1_step_t *step, const d1_done_page_t *done, uint16_t limit, uint16_t pages_max) {
    d1_arg_page_t next;
    memcpy(&next, step->stream.next, sizeof next);
    step->stream.skipped = add_count(step->stream.skipped, done->skipped);
    step->stream.pages = add_count(step->stream.pages, 1);
    if (!more_pages(step, done->rows, limit, pages_max)) {
        d1_complete(step);
        return;
    }
    memcpy(next.after_row, done->last_row, sizeof next.after_row);
    memcpy(next.after_issued, done->last_issued, sizeof next.after_issued);
    next.page = add_count(next.page, 1);
    next.flags = done->flags;
    memcpy(step->stream.next, &next, sizeof next);
}

static bool above_cursor(const d1_cursor_t *cursor, int64_t k_ms, const uint8_t id_bytes[16]) {
    if (k_ms != cursor->k_ms) return k_ms > cursor->k_ms;
    return memcmp(id_bytes, cursor->id, sizeof cursor->id) > 0;
}

static void changed_rows(d1_step_t *step, const d1_done_changed_t *done) {
    d1_arg_changed_t next;
    memcpy(&next, step->stream.next, sizeof next);
    if (done->rows > 0 && above_cursor(&step->cursor, done->last_ms, done->last_id)) {
        step->cursor.k_ms = done->last_ms;
        memcpy(step->cursor.id, done->last_id, sizeof step->cursor.id);
    }
    step->stream.skipped = add_count(step->stream.skipped, done->skipped);
    step->stream.pages = add_count(step->stream.pages, 1);
    if (!more_pages(step, done->rows, D1_RESV_PAGE, D1_RESV_PAGES_MAX)) {
        d1_complete(step);
        return;
    }
    next.from_ms = done->last_ms;
    memcpy(next.from_id, done->last_id, sizeof next.from_id);
    next.page = add_count(next.page, 1);
    memcpy(step->stream.next, &next, sizeof next);
}

static void missing_rows(d1_step_t *step) {
    d1_arg_missing_t sent, next;
    memcpy(&sent, step->stream.next, sizeof sent);
    step->stream.pages = add_count(step->stream.pages, 1);
    if (!more_pages(step, sent.count, D1_MISSING_PAGE, D1_MISSING_PAGES_MAX)) {
        d1_complete(step);
        return;
    }
    memset(&next, 0, sizeof next);
    memcpy(next.after, sent.upto, sizeof next.after);
    memcpy(step->stream.next, &next, sizeof next);
}

static void stream_rows(d1_step_t *step, const uint8_t *arg) {
    d1_done_page_t page;
    d1_done_changed_t changed;
    memcpy(&page, arg, sizeof page);
    memcpy(&changed, arg, sizeof changed);
    if (step->stream_at == D1_STREAM_RESV_CHANGED) changed_rows(step, &changed);
    if (step->stream_at == D1_STREAM_EVENTS) page_rows(step, &page, D1_EVENTS_PAGE, D1_EVENTS_PAGES_MAX);
    if (step->stream_at == D1_STREAM_SERIES) page_rows(step, &page, D1_SERIES_PAGE, D1_SERIES_PAGES_MAX);
    if (step->stream_at == D1_STREAM_RESV_ALL) page_rows(step, &page, D1_RESV_PAGE, D1_RESV_PAGES_MAX);
    if (step->stream_at == D1_STREAM_RESV_MISSING) missing_rows(step);
}

static void stream_verdict(d1_step_t *step, uint8_t verdict, const uint8_t *arg) {
    if (verdict == D1_DONE_ROWS) {
        stream_rows(step, arg);
    } else if (verdict == D1_DONE_EMPTY_REFUSED) {
        d1_complete(step);
        step->last_failure_utc = step->now_utc;
        step->outcome = CLUB_NET_BAD_ANSWER;
    } else {
        d1_step_failure(step, CLUB_NET_BAD_ANSWER, 0);
    }
}

static void settle(d1_step_t *step) {
    step->push = (d1sync_push_t){0, 0, 0, {0, 0}, 0};
}

static void check_verdict(d1_step_t *step, uint8_t verdict) {
    if (verdict == D1_DONE_APPLIED || verdict == D1_DONE_FAILED) {
        settle(step);
    } else if (verdict == D1_DONE_NOT_APPLIED) {
        step->push.phase = D1_PHASE_PUSH;
        step->push.next_utc = step->now_utc + (step->push.rounds == 0 ? 0 : d1_retry_s(step->push.rounds));
    } else {
        d1_step_failure(step, CLUB_NET_BAD_ANSWER, 0);
    }
}

static void push_verdict(d1_step_t *step, uint8_t verdict) {
    if (verdict == D1_DONE_APPLIED || verdict == D1_DONE_FAILED) {
        settle(step);
    } else if (verdict == D1_DONE_UNSURE) {
        step->push.phase = D1_PHASE_CHECK;
        if (step->push.rounds < UINT8_MAX) step->push.rounds++;
        step->push.next_utc = step->now_utc;
    } else {
        d1_step_failure(step, CLUB_NET_BAD_ANSWER, 0);
    }
}

void d1_step_verdict(d1_step_t *step, const club_net_done_t *done) {
    uint8_t verdict = done->arg[0];
    if (step->stream_at < D1_STREAMS) {
        stream_verdict(step, verdict, done->arg);
    } else if (done->op == D1_OP_CHECK) {
        check_verdict(step, verdict);
    } else if (done->op == D1_OP_PUSH) {
        push_verdict(step, verdict);
    } else {
        d1_step_failure(step, CLUB_NET_BAD_ANSWER, 0);
    }
}
