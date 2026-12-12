#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

enum { RETRY_AFTER_MOST = 3600 };

static int index_of(const d1_parse_walk *walk, uint64_t go_seq) {
    for (int index = 0; go_seq != 0 && index < D1_PARSE_CALLS; index++) {
        if (walk->calls[index].go_seq == go_seq) return index;
    }
    return -1;
}

const d1_parse_book *d1_parse_call_of(const d1_parse_walk *walk, uint64_t go_seq) {
    int index = index_of(walk, go_seq);
    return index < 0 ? NULL : &walk->calls[index];
}

bool d1_parse_claims(const d1_parse_walk *walk, uint64_t go_seq) {
    const d1_parse_book *call = d1_parse_call_of(walk, go_seq);
    return call != NULL && call->answered == 0 && walk->walking == 0;
}

bool d1_parse_slice_open(const d1_parse_walk *walk, const d1_parse_slice *event) {
    const d1_parse_next *next = &walk->next;
    return walk->walking != 0 && event->go_seq == next->go_seq && event->offset == next->offset &&
           event->rows == next->rows && memcmp(event->hash, next->hash, sizeof event->hash) == 0;
}

static d1_parse_book *call_at(d1_parse_walk *state, uint64_t go_seq) {
    int index = index_of(state, go_seq);
    return index < 0 ? NULL : &state->calls[index];
}

static void end_range(d1_parse_walk *state) {
    if (state->current.held != 0) state->ended = state->current;
    memset(&state->current, 0, sizeof state->current);
}

static void close_step(d1_parse_walk *state, const ev_head *head) {
    d1_parse_range *range = &state->current;
    const d1_parse_book *call = d1_parse_call_of(state, state->active);
    if (call == NULL || state->step_first == 0 || head->seq <= state->step_first) return;
    if (range->held == 0) {
        range->held = 1;
        range->first_seq = state->step_first;
        range->operation = call->operation;
        memcpy(range->arg, call->arg, sizeof range->arg);
    }
    range->last_seq = head->seq - 1;
}

static void close_call(d1_parse_walk *state, d1_parse_book *call) {
    call->answered = 1;
    if (call->go_seq != state->active) return;
    state->walking = 0;
    state->step_first = 0;
    memset(&state->next, 0, sizeof state->next);
    end_range(state);
}

void d1_parse_walk_on_go(d1_parse_walk *state, const ev_head *head, const outcall_go *event) {
    d1_parse_book *slot = &state->calls[0];
    if (event->operation < D1_OP_RESV_CHANGED || event->operation > D1_OP_PUSH) return;
    for (size_t index = 1; index < D1_PARSE_CALLS; index++) {
        if (state->calls[index].go_seq < slot->go_seq) slot = &state->calls[index];
    }
    *slot = (d1_parse_book){.go_seq = head->seq, .call = event->call, .operation = event->operation};
    memcpy(slot->arg, event->arg, sizeof slot->arg);
    state->walking = 0;
    memset(&state->next, 0, sizeof state->next);
    end_range(state);
}

void d1_parse_walk_on_answered(d1_parse_walk *state, const ev_head *head, const outcall_answered *event) {
    d1_parse_book *call = call_at(state, event->go_seq);
    if (call == NULL || !d1_parse_claims(state, event->go_seq)) return;
    end_range(state);
    state->active = event->go_seq;
    state->step_first = head->seq + 1;
    call->retry_after_s = event->retry_after_s < RETRY_AFTER_MOST ? event->retry_after_s : RETRY_AFTER_MOST;
}

void d1_parse_walk_on_done(d1_parse_walk *state, const ev_head *head, const outcall_done *event) {
    (void)head;
    for (size_t index = 0; index < D1_PARSE_CALLS; index++) {
        if (state->calls[index].go_seq != 0 && state->calls[index].call == event->call) close_call(state, &state->calls[index]);
    }
}

void d1_parse_walk_on_parse_next(d1_parse_walk *state, const ev_head *head, const d1_parse_next *event) {
    const d1_parse_book *call = d1_parse_call_of(state, event->go_seq);
    if (call == NULL || call->answered != 0 || event->go_seq != state->active) return;
    close_step(state, head);
    state->next = *event;
    state->walking = 1;
}

void d1_parse_walk_on_parse_slice(d1_parse_walk *state, const ev_head *head, const d1_parse_slice *event) {
    if (d1_parse_slice_open(state, event)) state->step_first = head->seq + 1;
}

void d1_parse_walk_on_result(d1_parse_walk *state, const ev_head *head, const outcall_result *event) {
    d1_parse_book *call = call_at(state, event->go_seq);
    if (call == NULL) return;
    if (call->go_seq == state->active) close_step(state, head);
    close_call(state, call);
}

static void mark_pulled(d1_parse_range *range, const d1_pull_again *event) {
    if (range->held == 0 || range->operation != event->operation) return;
    if (memcmp(range->arg, event->arg, sizeof range->arg) == 0) range->answered = 1;
}

void d1_parse_walk_on_pull_again(d1_parse_walk *state, const ev_head *head, const d1_pull_again *event) {
    (void)head;
    mark_pulled(&state->current, event);
    mark_pulled(&state->ended, event);
}

void d1_parse_walk_on_started(d1_parse_walk *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}

void d1_parse_walk_on_clock_tick(d1_parse_walk *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0;
    state->tick_at_s = event->at_s;
}

void d1_parse_walk_on_clock_wake(d1_parse_walk *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
