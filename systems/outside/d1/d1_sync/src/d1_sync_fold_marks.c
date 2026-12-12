#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

enum { CALL_BIT = 1u << D1_SYNC_COUNT_CALL };

void d1_sync_sync_on_clock_tick(d1_sync_sync *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    d1_sync_count_down(state, d1_sync_step_of(event->missed));
    state->wake_s = 0;
}

void d1_sync_sync_on_clock_wake(d1_sync_sync *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void d1_sync_sync_on_rt_started(d1_sync_sync *state, const ev_head *head, const ev_started *event) {
    d1_sync_sent book[D1_SYNC_BOOK_CAP];
    uint8_t arg[D1_ARG_BYTES];
    uint32_t call = state->call, call_left = state->left_s[D1_SYNC_COUNT_CALL], book_next = state->book_next;
    uint16_t operation = state->operation, fresh = state->fresh & CALL_BIT;
    (void)head;
    (void)event;
    memcpy(book, state->book, sizeof book);
    memcpy(arg, state->arg, sizeof arg);
    memset(state, 0, sizeof *state);
    memcpy(state->book, book, sizeof book);
    state->book_next = book_next;
    state->call = call;
    if (!d1_sync_operation_known(operation)) return;
    memcpy(state->arg, arg, sizeof state->arg);
    state->operation = operation;
    state->left_s[D1_SYNC_COUNT_CALL] = call_left;
    state->fresh = fresh;
}

void d1_sync_sync_on_run_wanted(d1_sync_sync *state, const ev_head *head, const sync_run_wanted *event) {
    (void)head;
    if (event->adapter != SYNC_ADAPTER_D1) return;
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) state->left_s[D1_SYNC_COUNT_DUE + stream] = 0;
    state->left_s[D1_SYNC_COUNT_RETRY] = 0;
    state->left_s[D1_SYNC_COUNT_PUSH] = 0;
    state->not_configured = 0;
}

static void pull_changed_again(d1_sync_sync *state, const uint8_t arg[D1_ARG_BYTES]) {
    d1_arg_changed window;
    memcpy(&window, arg, sizeof window);
    if (window.from_ms >= state->cursor_ms) return;
    state->cursor_ms = window.from_ms > 0 ? window.from_ms : 0;
    memset(state->cursor_id, 0, sizeof state->cursor_id);
}

void d1_sync_sync_on_pull_again(d1_sync_sync *state, const ev_head *head, const d1_pull_again *event) {
    uint8_t stream_at = d1_sync_stream_of(event->operation);
    (void)head;
    if (stream_at >= D1_SYNC_STREAMS) return;
    if (stream_at == D1_SYNC_STREAM_RESV_CHANGED) pull_changed_again(state, event->arg);
    state->stream[stream_at].going = D1_SYNC_GOING_NO;
    state->left_s[D1_SYNC_COUNT_DUE + stream_at] = 0;
}

void d1_sync_sync_on_apply(d1_sync_sync *state, const ev_head *head, const reservations_outcome *event) {
    d1_sync_book_forward(state, head, event->change);
}

void d1_sync_sync_on_fail(d1_sync_sync *state, const ev_head *head, const reservations_outcome *event) {
    d1_sync_book_forward(state, head, event->change);
}
