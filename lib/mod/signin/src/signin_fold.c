#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/src/signin_glue.h"
#include "lib/mod/signin/src/signin_rules.h"

void signin_keys_on_issuer(signin_store *state, const ev_head *head, const signin_issuer *event, ev_bytes tail) {
    core_str_t issuer;
    (void)head;
    if (!signin_issuer_readable(event, tail)) return;
    issuer = (core_str_t){(const char *)tail.bytes, event->host_bytes};
    if (signin_issuer_held(state, issuer)) return;
    memset(state, 0, sizeof *state);
    state->issuer_bytes = event->host_bytes;
    memcpy(state->issuer, issuer.ptr, issuer.len);
}

static int64_t fetched_utc(const ev_head *head) {
    if (!ev_time_known(head) || head->time_us <= 0) return 0;
    return signin_whole_seconds(head->time_us);
}

void signin_keys_on_fetched(signin_store *state, const ev_head *head, const signin_keys_fetched *event, ev_bytes tail) {
    if (!signin_fetch_taken(state, event, tail)) return;
    memset(&state->store, 0, sizeof state->store);
    state->store.n_keys = event->keys_bytes / KEYSET_KEY_RECORD_BYTES;
    if (event->keys_bytes > 0u) memcpy(state->store.key, tail.bytes + event->issuer_bytes, event->keys_bytes);
    state->store.fetched_utc = fetched_utc(head);
    state->age_s = 0;
    state->age_known = 1;
}

void signin_keys_on_tick(signin_store *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    if (state->age_known != 1u) return;
    state->age_s = signin_age_after(state->age_s, event->missed);
}

void signin_keys_on_started(signin_store *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}

void signin_limiter_on_received(signin_limiter *state, const ev_head *head, const http_received *event) {
    uint32_t shown = 0;
    (void)head;
    if (signin_logged(&event->check)) (void)signin_limiter_take(state, &shown);
}

void signin_limiter_on_refused(signin_limiter *state, const ev_head *head, const http_refused *event) {
    uint32_t shown = 0;
    (void)head;
    if (signin_logged(&event->check)) (void)signin_limiter_take(state, &shown);
}

void signin_limiter_on_tick(signin_limiter *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    signin_limiter_count(state, event->missed);
    state->wake_s = 0;
}

void signin_limiter_on_started(signin_limiter *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}

void signin_limiter_on_wake(signin_limiter *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
