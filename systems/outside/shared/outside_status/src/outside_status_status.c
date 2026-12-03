#include "systems/outside/shared/outside_status/src/outside_status_glue.h"
#include "systems/outside/shared/outside_status/src/outside_status_part.h"

void outside_status_status_on_icash_started(outside_status_status *state, const ev_head *head, const icash_started *event) {
    outside_status_open(&state->adapters[OUTSIDE_STATUS_ICASH], head, event->call);
}

void outside_status_status_on_icash_ended(outside_status_status *state, const ev_head *head, const icash_ended *event) {
    outside_status_verdict verdict;
    outside_status_judge_icash(event, &verdict);
    outside_status_close(&state->adapters[OUTSIDE_STATUS_ICASH], head, event->call, &verdict);
}

void outside_status_status_on_d1_started(outside_status_status *state, const ev_head *head, const d1_started *event) {
    outside_status_open(&state->adapters[OUTSIDE_STATUS_D1], head, event->call);
}

void outside_status_status_on_d1_ended(outside_status_status *state, const ev_head *head, const d1_ended *event) {
    outside_status_verdict verdict;
    outside_status_judge_d1(event, &verdict);
    outside_status_close(&state->adapters[OUTSIDE_STATUS_D1], head, event->call, &verdict);
}

void outside_status_status_on_viva_started(outside_status_status *state, const ev_head *head, const viva_started *event) {
    outside_status_open(&state->adapters[OUTSIDE_STATUS_VIVA], head, event->call);
}

void outside_status_status_on_viva_ended(outside_status_status *state, const ev_head *head, const viva_ended *event) {
    outside_status_verdict verdict;
    outside_status_judge_viva(event, &verdict);
    outside_status_close(&state->adapters[OUTSIDE_STATUS_VIVA], head, event->call, &verdict);
}

void outside_status_status_on_signin_fetch_status(outside_status_status *state, const ev_head *head,
                                                  const signin_fetch_status *event) {
    outside_status_verdict verdict;
    outside_status_adapter *adapter = &state->adapters[OUTSIDE_STATUS_ACCESS];
    if (event->phase == SIGNIN_STARTED) {
        outside_status_open(adapter, head, event->call);
    } else if (event->phase == SIGNIN_ENDED) {
        outside_status_judge_fetch(event, &verdict);
        outside_status_close(adapter, head, event->call, &verdict);
    }
}

void outside_status_status_on_rt_started(outside_status_status *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    outside_status_restart(state);
}
