#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

bool icash_parse_receipts_is_list(uint16_t operation) {
    return operation == ICASH_OP_COMPLETED || operation == ICASH_OP_DELETED || operation == ICASH_OP_OPEN;
}

bool icash_parse_receipts_is_mine(uint16_t operation) {
    return icash_parse_receipts_is_list(operation) || operation == ICASH_OP_RECEIPT;
}

static icash_parse_receipts_go *go_in(icash_parse_receipts_receipts *state, uint64_t go_seq) {
    for (uint32_t index = 0; index < ICASH_PARSE_RECEIPTS_GOS; index++) {
        if (go_seq != 0 && state->gos[index].used != 0 && state->gos[index].go_seq == go_seq) return &state->gos[index];
    }
    return NULL;
}

const icash_parse_receipts_go *icash_parse_receipts_go_of(const icash_parse_receipts_receipts *receipts,
                                                          uint64_t go_seq) {
    for (uint32_t index = 0; index < ICASH_PARSE_RECEIPTS_GOS; index++) {
        const icash_parse_receipts_go *sent = &receipts->gos[index];
        if (go_seq != 0 && sent->used != 0 && sent->taken == 0 && sent->go_seq == go_seq) return sent;
    }
    return NULL;
}

void icash_parse_receipts_receipts_on_go(icash_parse_receipts_receipts *state, const ev_head *head,
                                         const outcall_go *event) {
    icash_parse_receipts_go *sent = &state->gos[state->go_next % ICASH_PARSE_RECEIPTS_GOS];
    if (!icash_parse_receipts_is_mine(event->operation) || head->seq == 0) return;
    memset(sent, 0, sizeof *sent);
    sent->go_seq = head->seq;
    sent->call = event->call;
    sent->operation = event->operation;
    sent->used = 1;
    memcpy(sent->arg, event->arg, sizeof sent->arg);
    state->go_next = (state->go_next % ICASH_PARSE_RECEIPTS_GOS + 1u) % ICASH_PARSE_RECEIPTS_GOS;
}

static void name_range(icash_parse_receipts_range *range, uint16_t operation, const uint8_t arg[ICASH_ARG_BYTES]) {
    if (range->used == 0 || range->operation != 0) return;
    range->operation = operation;
    memcpy(range->arg, arg, sizeof range->arg);
}

static void take(icash_parse_receipts_receipts *state, uint64_t go_seq) {
    icash_parse_receipts_go *sent = go_in(state, go_seq);
    if (sent != NULL) sent->taken = 1;
}

static void open_walk(icash_parse_receipts_walk *walk, const icash_parse_next *event) {
    memset(walk, 0, sizeof *walk);
    walk->go_seq = event->go_seq;
    walk->call = event->call;
    walk->offset = event->offset;
    walk->rows = event->rows;
    walk->operation = event->operation;
    walk->open = 1;
    walk->phase = event->phase;
    memcpy(walk->hash, event->hash, sizeof walk->hash);
    memcpy(walk->arg, event->arg, sizeof walk->arg);
    memcpy(walk->done, event->done, sizeof walk->done);
}

void icash_parse_receipts_receipts_on_parse_next(icash_parse_receipts_receipts *state, const ev_head *head,
                                                 const icash_parse_next *event) {
    icash_parse_receipts_walk *walk = &state->walk;
    bool same = walk->open != 0 && walk->go_seq == event->go_seq;
    uint32_t slices = same ? walk->slices : 0u;
    (void)head;
    if (!icash_parse_receipts_is_list(event->operation)) return;
    open_walk(walk, event);
    walk->slices = slices < UINT32_MAX ? slices + 1u : UINT32_MAX;
    take(state, event->go_seq);
    name_range(&state->current, event->operation, event->arg);
}

static void close_range(icash_parse_receipts_receipts *state) {
    if (state->current.used == 0) return;
    state->last = state->current;
    memset(&state->current, 0, sizeof state->current);
}

void icash_parse_receipts_receipts_on_result(icash_parse_receipts_receipts *state, const ev_head *head,
                                             const outcall_result *event) {
    icash_parse_receipts_go *sent = go_in(state, event->go_seq);
    bool walk_ends = state->walk.open != 0 && state->walk.go_seq == event->go_seq;
    (void)head;
    if (sent == NULL && !walk_ends) return;
    if (walk_ends) name_range(&state->current, state->walk.operation, state->walk.arg);
    if (sent != NULL) {
        sent->taken = 1;
        name_range(&state->current, sent->operation, sent->arg);
    }
    close_range(state);
    if (walk_ends) memset(&state->walk, 0, sizeof state->walk);
}

static void again_if(icash_parse_receipts_range *range, const icash_pull_again *event) {
    if (range->used == 0 || range->operation != event->operation) return;
    if (memcmp(range->arg, event->arg, sizeof range->arg) == 0) range->again = 1;
}

void icash_parse_receipts_receipts_on_pull_again(icash_parse_receipts_receipts *state, const ev_head *head,
                                                 const icash_pull_again *event) {
    (void)head;
    again_if(&state->current, event);
    again_if(&state->last, event);
}

void icash_parse_receipts_receipts_on_rt_started(icash_parse_receipts_receipts *state, const ev_head *head,
                                                 const ev_started *event) {
    (void)head;
    (void)event;
    if (state->walk.open != 0) name_range(&state->current, state->walk.operation, state->walk.arg);
    close_range(state);
    memset(&state->walk, 0, sizeof state->walk);
    memset(state->gos, 0, sizeof state->gos);
    state->go_next = 0;
}

void icash_parse_receipts_clock_on_tick(icash_parse_receipts_receipts *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0;
    state->tick_at_s = event->at_s;
}

void icash_parse_receipts_clock_on_wake(icash_parse_receipts_receipts *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
