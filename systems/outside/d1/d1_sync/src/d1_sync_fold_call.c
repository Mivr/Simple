#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static bool first_page(uint8_t stream, const uint8_t arg[D1_ARG_BYTES]) {
    d1_arg_page page;
    d1_arg_changed changed;
    d1_arg_missing missing;
    memcpy(&page, arg, sizeof page);
    memcpy(&changed, arg, sizeof changed);
    memcpy(&missing, arg, sizeof missing);
    if (stream == D1_SYNC_STREAM_RESV_CHANGED) return changed.page == 0;
    if (stream == D1_SYNC_STREAM_RESV_MISSING) return missing.from_lowest != 0;
    return page.page == 0;
}

static uint8_t going_of(const d1_sync_stream *stream, uint8_t stream_at, const uint8_t arg[D1_ARG_BYTES]) {
    d1_arg_changed changed;
    memcpy(&changed, arg, sizeof changed);
    if (!first_page(stream_at, arg)) {
        return stream->going != D1_SYNC_GOING_NO ? stream->going : (uint8_t)D1_SYNC_GOING_PAGES;
    }
    if (stream_at == D1_SYNC_STREAM_RESV_CHANGED && changed.from_ms == 0) return D1_SYNC_GOING_WHOLE_TABLE;
    return D1_SYNC_GOING_PAGES;
}

static void start_stream(d1_sync_stream *stream, uint8_t stream_at, const uint8_t arg[D1_ARG_BYTES]) {
    stream->going = going_of(stream, stream_at, arg);
    if (first_page(stream_at, arg)) {
        stream->pages = 0;
        stream->skipped = 0;
    }
    memcpy(stream->next, arg, sizeof stream->next);
}

static void start_push(d1_sync_sync *sync, const d1_started *started) {
    d1_arg_change change;
    memcpy(&change, started->arg, sizeof change);
    sync->push_change = change.change;
    sync->push_rounds = change.rounds;
    sync->push_phase = started->operation == D1_OP_PUSH ? (uint8_t)D1_SYNC_PHASE_PUSH : (uint8_t)D1_SYNC_PHASE_CHECK;
    d1_sync_set_count(sync, D1_SYNC_COUNT_PUSH, 0);
}

static void spend_a_call(d1_sync_sync *sync) {
    uint32_t hold = sync->left_s[D1_SYNC_COUNT_HOLD];
    sync->left_s[D1_SYNC_COUNT_HOLD] = hold > UINT32_MAX - D1_SYNC_CALL_COST_S ? UINT32_MAX
                                                                              : hold + D1_SYNC_CALL_COST_S;
}

void d1_sync_start(d1_sync_sync *sync, const d1_started *started) {
    uint8_t stream_at = d1_sync_stream_of(started->operation);
    if (stream_at < D1_SYNC_STREAMS) {
        start_stream(&sync->stream[stream_at], stream_at, started->arg);
    } else if (d1_sync_is_change(started->operation)) {
        start_push(sync, started);
    }
}

void d1_sync_sync_on_started(d1_sync_sync *state, const ev_head *head, const d1_started *event) {
    (void)head;
    if (d1_sync_operation_known(state->operation) || event->call == state->call) return;
    if (!d1_sync_operation_known(event->operation)) return;
    state->call = event->call;
    state->operation = event->operation;
    memcpy(state->arg, event->arg, sizeof state->arg);
    d1_sync_set_count(state, D1_SYNC_COUNT_CALL, D1_SYNC_GIVE_UP_S);
    spend_a_call(state);
    d1_sync_start(state, event);
}

void d1_sync_sync_on_ended(d1_sync_sync *state, const ev_head *head, const d1_ended *event) {
    d1_sync_turn turn = {.sync = state, .stream_at = d1_sync_stream_of(state->operation)};
    (void)head;
    if (!d1_sync_operation_known(state->operation) || event->call != state->call) return;
    if (event->operation != state->operation) return;
    d1_sync_end(&turn, event);
    state->operation = D1_SYNC_OPERATION_NONE;
    state->left_s[D1_SYNC_COUNT_CALL] = 0;
}

void d1_sync_sync_on_unsure(d1_sync_sync *state, const ev_head *head, const d1_unsure *event) {
    const d1_sync_sent *found = NULL;
    (void)head;
    for (uint32_t index = 0; index < D1_SYNC_BOOK_CAP && found == NULL; index++) {
        d1_sync_sent *sent = &state->book[index];
        if (sent->open == 0 || sent->change != event->change) continue;
        sent->open = 0;
        found = sent;
    }
    if (found == NULL) return;
    state->push_change = found->change;
    state->push_rounds = found->rounds < UINT8_MAX ? (uint8_t)(found->rounds + 1u) : found->rounds;
    state->push_phase = D1_SYNC_PHASE_CHECK;
    d1_sync_set_count(state, D1_SYNC_COUNT_PUSH, 0);
}
