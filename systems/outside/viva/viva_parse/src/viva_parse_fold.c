#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

enum { RETRY_AFTER_MOST = 3600 };

static int index_of(const viva_parse_walk *walk, uint64_t go_seq) {
    for (int index = 0; go_seq != 0 && index < VIVA_PARSE_CALLS; index++) {
        if (walk->calls[index].go_seq == go_seq) return index;
    }
    return -1;
}

const viva_parse_book *viva_parse_call_of(const viva_parse_walk *walk, uint64_t go_seq) {
    int index = index_of(walk, go_seq);
    return index < 0 ? NULL : &walk->calls[index];
}

bool viva_parse_claims(const viva_parse_walk *walk, uint64_t go_seq) {
    const viva_parse_book *call = viva_parse_call_of(walk, go_seq);
    if (call == NULL || call->operation < VIVA_OP_SALES || call->operation > VIVA_OP_TOKEN) return false;
    return call->answered == 0 && walk->walking == 0;
}

bool viva_parse_slice_open(const viva_parse_walk *walk, const viva_parse_slice *event) {
    const viva_parse_next *next = &walk->next;
    return walk->walking != 0 && event->go_seq == next->go_seq && event->offset == next->offset &&
           event->rows == next->rows && event->phase == next->phase &&
           memcmp(event->hash, next->hash, sizeof event->hash) == 0;
}

static viva_parse_book *call_at(viva_parse_walk *state, uint64_t go_seq) {
    int index = index_of(state, go_seq);
    return index < 0 ? NULL : &state->calls[index];
}

static void end_range(viva_parse_walk *state) {
    if (state->current.held != 0) state->ended = state->current;
    memset(&state->current, 0, sizeof state->current);
}

static void close_step(viva_parse_walk *state, const ev_head *head) {
    viva_parse_range *range = &state->current;
    const viva_parse_book *call = viva_parse_call_of(state, state->active);
    if (call == NULL || state->step_first == 0 || head->seq <= state->step_first) return;
    if (range->held == 0) {
        range->held = 1;
        range->first_seq = state->step_first;
        range->operation = call->operation;
        memcpy(range->arg, call->arg, sizeof range->arg);
    }
    range->last_seq = head->seq - 1;
}

static void stop_walk(viva_parse_walk *state) {
    state->walking = 0;
    state->slices = 0;
    state->step_first = 0;
    memset(&state->next, 0, sizeof state->next);
}

static void close_call(viva_parse_walk *state, viva_parse_book *call) {
    call->answered = 1;
    if (call->go_seq != state->active) return;
    stop_walk(state);
    end_range(state);
}

void viva_parse_walk_on_go(viva_parse_walk *state, const ev_head *head, const outcall_go *event) {
    viva_parse_book *slot = &state->calls[0];
    if (event->operation < VIVA_OP_SALES || event->operation > VIVA_OP_TOKEN) return;
    for (size_t index = 1; index < VIVA_PARSE_CALLS; index++) {
        if (state->calls[index].go_seq < slot->go_seq) slot = &state->calls[index];
    }
    *slot = (viva_parse_book){.go_seq = head->seq, .call = event->call, .operation = event->operation};
    memcpy(slot->arg, event->arg, sizeof slot->arg);
    state->walking = 0;
    state->slices = 0;
    memset(&state->next, 0, sizeof state->next);
    end_range(state);
}

void viva_parse_walk_on_answered(viva_parse_walk *state, const ev_head *head, const outcall_answered *event) {
    viva_parse_book *call = call_at(state, event->go_seq);
    if (call == NULL || !viva_parse_claims(state, event->go_seq)) return;
    end_range(state);
    state->active = event->go_seq;
    state->step_first = head->seq + 1;
    call->retry_after_s = event->retry_after_s < RETRY_AFTER_MOST ? event->retry_after_s : RETRY_AFTER_MOST;
}

void viva_parse_walk_on_done(viva_parse_walk *state, const ev_head *head, const outcall_done *event) {
    (void)head;
    for (size_t index = 0; index < VIVA_PARSE_CALLS; index++) {
        if (state->calls[index].go_seq != 0 && state->calls[index].call == event->call) close_call(state, &state->calls[index]);
    }
}

uint8_t viva_parse_phase_of(uint16_t operation) {
    return operation == VIVA_OP_BENEFICIARIES ? (uint8_t)VIVA_PARSE_PHASE_PAYEES : (uint8_t)VIVA_PARSE_PHASE_ROWS;
}

static bool continues(const viva_parse_book *call, const viva_parse_next *event) {
    uint32_t most = call->operation == VIVA_OP_BENEFICIARIES ? VIVA_PARSE_PAYEES_MAX : VIVA_PARSE_ROWS_MAX;
    if (event->call != call->call || event->operation != call->operation) return false;
    if (event->phase != viva_parse_phase_of(call->operation) || event->rows > most) return false;
    if (event->offset == 0 || event->offset > VIVA_WALK_BYTES_MAX) return false;
    return memcmp(event->arg, call->arg, sizeof call->arg) == 0;
}

void viva_parse_walk_on_parse_next(viva_parse_walk *state, const ev_head *head, const viva_parse_next *event) {
    const viva_parse_book *call = viva_parse_call_of(state, event->go_seq);
    uint8_t slices;
    if (call == NULL || call->answered != 0 || event->go_seq != state->active) return;
    close_step(state, head);
    if (!continues(call, event)) {
        stop_walk(state);
        return;
    }
    slices = state->walking != 0 && state->next.go_seq == event->go_seq ? state->slices : 0;
    state->next = *event;
    state->walking = 1;
    state->slices = slices < UINT8_MAX ? (uint8_t)(slices + 1u) : (uint8_t)UINT8_MAX;
}

void viva_parse_walk_on_parse_slice(viva_parse_walk *state, const ev_head *head, const viva_parse_slice *event) {
    if (viva_parse_slice_open(state, event)) state->step_first = head->seq + 1;
}

void viva_parse_walk_on_result(viva_parse_walk *state, const ev_head *head, const outcall_result *event) {
    viva_parse_book *call = call_at(state, event->go_seq);
    if (call == NULL) return;
    if (call->go_seq == state->active) close_step(state, head);
    close_call(state, call);
}

static void mark_pulled(viva_parse_range *range, const viva_pull_again *event) {
    if (range->held == 0 || range->operation != event->operation) return;
    if (memcmp(range->arg, event->arg, sizeof range->arg) == 0) range->answered = 1;
}

void viva_parse_walk_on_pull_again(viva_parse_walk *state, const ev_head *head, const viva_pull_again *event) {
    (void)head;
    mark_pulled(&state->current, event);
    mark_pulled(&state->ended, event);
}

void viva_parse_walk_on_started(viva_parse_walk *state, const ev_head *head, const ev_started *event) {
    viva_parse_range ended;
    (void)head;
    (void)event;
    end_range(state);
    ended = state->ended;
    memset(state, 0, sizeof *state);
    state->ended = ended;
}

void viva_parse_walk_on_clock_tick(viva_parse_walk *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0;
    state->tick_at_s = event->at_s;
}

void viva_parse_walk_on_clock_wake(viva_parse_walk *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
