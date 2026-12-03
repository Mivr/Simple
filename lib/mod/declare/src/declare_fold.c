#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/declare/src/declare_glue.h"

void declare_progress_on_row(declare_progress *state, const ev_head *head, const declare_row *event, ev_bytes tail) {
    uint32_t place = declare_place_of(event->row_kind, event->row);
    declare_wait *wait = NULL;
    (void)tail;
    if (place >= DECLARE_PLACES || !declare_mine(state, event->address)) return;
    wait = &state->rows[place];
    memset(wait, 0, sizeof *wait);
    memcpy(wait->hash, event->hash, DECLARE_HASH_BYTES);
    wait->seq = head->seq;
    wait->left_s = DECLARE_WAIT_S;
    wait->sent = 1;
    wait->current = 1;
    wait->fresh = 1;
}

void declare_progress_on_verdict(declare_progress *state, const ev_head *head, const endpoints_verdict *event) {
    uint32_t place = declare_place_of(event->row_kind, event->row);
    declare_wait *wait = NULL;
    (void)head;
    if (place >= DECLARE_PLACES || !declare_mine(state, event->address)) return;
    wait = &state->rows[place];
    if (wait->sent != 1u || memcmp(wait->hash, event->hash, DECLARE_HASH_BYTES) != 0) return;
    wait->seen = 1;
    wait->accepted = event->verdict == ENDPOINTS_ACCEPTED ? 1u : 0u;
}

void declare_progress_on_tick(declare_progress *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        declare_wait *wait = &state->rows[place];
        if (wait->current != 1u) continue;
        if (wait->fresh != 0u) wait->fresh = 0;
        else wait->left_s = declare_after(wait->left_s, event->missed);
    }
}

void declare_progress_on_step_refused(declare_progress *state, const ev_head *head, const ev_step_refused *event) {
    if (head->cause != 0u || event->origin_seq == 0u) return;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        declare_wait *wait = &state->rows[place];
        if (wait->current == 1u && wait->seen == 0u && wait->seq == event->origin_seq) wait->refused = 1;
    }
}

void declare_progress_on_started(declare_progress *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        declare_wait *wait = &state->rows[place];
        wait->current = 0;
        wait->fresh = 0;
        wait->refused = 0;
        wait->seen = 0;
        wait->left_s = 0;
        wait->seq = 0;
    }
}
