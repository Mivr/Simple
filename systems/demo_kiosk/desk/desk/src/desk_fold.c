#include <stdint.h>

#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"

static void mark(uint64_t *bitmap, uint32_t request) {
    bitmap[request / 64u] |= (uint64_t)1 << (request % 64u);
}

static bool counts_against_waiting(uint16_t outcome) {
    return (outcome >= DESK_OUTCOME_ADDED && outcome <= DESK_OUTCOME_UNKNOWN) || outcome == DESK_OUTCOME_OTHER;
}

void desk_book_on_waiting(desk_book *state, const ev_head *head, const desk_waiting *event) {
    (void)head;
    if (event->request > DESK_REQUEST_MAX) return;
    mark(state->forwarded, event->request);
    if (state->waiting < UINT32_MAX) state->waiting++;
}

void desk_book_on_counts_add(desk_book *state, const ev_head *head, const counts_add *event, ev_bytes tail) {
    (void)tail;
    if (event->ticket > DESK_REQUEST_MAX) return;
    state->sent[event->ticket] = head->seq;
}

void desk_book_on_answer(desk_book *state, const ev_head *head, const desk_answer *event) {
    (void)head;
    if (event->request > DESK_REQUEST_MAX) return;
    if (event->outcome == DESK_OUTCOME_DUPLICATE) return;
    mark(state->answered, event->request);
    if (counts_against_waiting(event->outcome) && state->waiting > 0u) state->waiting--;
}

void desk_roster_on_present(desk_roster *state, const ev_head *head, const roll_present *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    if (event->system < 1u || event->system > DESK_ROSTER_SYSTEMS) return;
    state->presents[event->system - 1u]++;
}
