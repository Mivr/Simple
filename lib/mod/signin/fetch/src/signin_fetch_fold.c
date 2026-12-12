#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/fetch_glue.h"
#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

void fetch_pace_on_issuer(signin_pace *state, const ev_head *head, const signin_issuer *event, ev_bytes tail) {
    (void)head;
    if (!signin_pace_readable(event->host_bytes, tail)) return;
    memset(state->issuer, 0, sizeof state->issuer);
    if (event->host_bytes > 0u) memcpy(state->issuer, tail.bytes, event->host_bytes);
    state->issuer_bytes = event->host_bytes;
}

void fetch_pace_on_fetch_now(signin_pace *state, const ev_head *head, const signin_fetch_now *event) {
    (void)head;
    (void)event;
    state->asked = 1;
}

static void opened(signin_pace *state, const ev_head *head, const signin_fetch_status *event) {
    state->start_s = signin_pace_second_of(head->time_us);
    state->last_call = event->call;
    state->in_flight = event->call;
    state->reason = event->reason;
    state->start_age_s = 0;
    state->start_fresh = event->reason != SIGNIN_SCHEDULE && event->reason != SIGNIN_MANUAL ? 1u : 0u;
    state->asked = 0;
    state->go_seq = 0;
}

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static void succeeded(signin_pace *state, const ev_head *head, const signin_fetch_status *event) {
    state->ok_s = signin_pace_second_of(head->time_us);
    state->ok_age_s = 0;
    state->ok_fresh = 1;
    state->failures = 0;
    state->n_keys = event->keys;
    state->n_skipped = event->skipped;
}

static void failed(signin_pace *state, const signin_fetch_status *event) {
    state->failure_age_s = 0;
    state->failure_fresh = 1;
    state->last_outcome = event->outcome;
    state->last_http_status = event->http_status;
    state->retry_after_s = event->retry_after_s;
    if (state->failures < SIGNIN_FETCH_FAILURES_MAX) state->failures++;
    count_up(&state->failed_fetches);
}

static void closed(signin_pace *state, const ev_head *head, const signin_fetch_status *event) {
    state->in_flight = 0;
    state->go_seq = 0;
    count_up(&state->fetches);
    if (event->outcome == OUTCALL_OUTCOME_OK) succeeded(state, head, event);
    else failed(state, event);
}

void fetch_pace_on_fetch_status(signin_pace *state, const ev_head *head, const signin_fetch_status *event) {
    if (event->phase == SIGNIN_STARTED) opened(state, head, event);
    else if (event->phase == SIGNIN_ENDED && signin_pace_awaits(state, event->call)) closed(state, head, event);
}

void fetch_pace_on_go(signin_pace *state, const ev_head *head, const outcall_go *event) {
    if (event->service != SIGNIN_FETCH_SERVICE || !signin_pace_awaits(state, event->call)) return;
    state->go_seq = head->seq;
}

void fetch_pace_on_tick(signin_pace *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    signin_pace_count(state, event->missed);
    state->wake_s = 0;
}

void fetch_pace_on_started(signin_pace *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->go_seq = 0;
    state->asked = 0;
    state->wake_s = 0;
}

void fetch_pace_on_hold(signin_pace *state, const ev_head *head, const signin_hold *event) {
    (void)head;
    state->hold_slots = event->slots <= SIGNIN_HOLD_SLOTS_MAX ? event->slots : SIGNIN_HOLD_SLOTS_MAX;
}

void fetch_pace_on_wake(signin_pace *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
