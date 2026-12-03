#include <stddef.h>
#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_glue.h"

static void outside_status_status_thunk_icash_started(void *state, const ev_head *head, const unsigned char *payload) {
    icash_started event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_icash_started(state, head, &event);
}

static void outside_status_status_thunk_icash_ended(void *state, const ev_head *head, const unsigned char *payload) {
    icash_ended event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_icash_ended(state, head, &event);
}

static void outside_status_status_thunk_d1_started(void *state, const ev_head *head, const unsigned char *payload) {
    d1_started event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_d1_started(state, head, &event);
}

static void outside_status_status_thunk_d1_ended(void *state, const ev_head *head, const unsigned char *payload) {
    d1_ended event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_d1_ended(state, head, &event);
}

static void outside_status_status_thunk_viva_started(void *state, const ev_head *head, const unsigned char *payload) {
    viva_started event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_viva_started(state, head, &event);
}

static void outside_status_status_thunk_viva_ended(void *state, const ev_head *head, const unsigned char *payload) {
    viva_ended event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_viva_ended(state, head, &event);
}

static void outside_status_status_thunk_signin_fetch_status(void *state, const ev_head *head,
                                                            const unsigned char *payload) {
    signin_fetch_status event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_signin_fetch_status(state, head, &event);
}

static void outside_status_status_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    outside_status_status_on_rt_started(state, head, &event);
}

static const ev_fold outside_status_status_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = outside_status_status_thunk_rt_started},
    {.kind = ICASH_STARTED, .least = sizeof(icash_started), .entry = &icash_started_entry,
     .fold = outside_status_status_thunk_icash_started},
    {.kind = ICASH_ENDED, .least = sizeof(icash_ended), .entry = &icash_ended_entry,
     .fold = outside_status_status_thunk_icash_ended},
    {.kind = SYNC_SIGNIN_FETCH_STATUS, .least = sizeof(signin_fetch_status), .entry = &signin_fetch_status_entry,
     .fold = outside_status_status_thunk_signin_fetch_status},
    {.kind = D1_STARTED, .least = sizeof(d1_started), .entry = &d1_started_entry,
     .fold = outside_status_status_thunk_d1_started},
    {.kind = D1_ENDED, .least = sizeof(d1_ended), .entry = &d1_ended_entry,
     .fold = outside_status_status_thunk_d1_ended},
    {.kind = VIVA_STARTED, .least = sizeof(viva_started), .entry = &viva_started_entry,
     .fold = outside_status_status_thunk_viva_started},
    {.kind = VIVA_ENDED, .least = sizeof(viva_ended), .entry = &viva_ended_entry,
     .fold = outside_status_status_thunk_viva_ended},
};

static const ev_selector outside_status_selectors[] = {
    {.name = "outside.status", .offset = offsetof(outside_status_state, status), .bytes = sizeof(outside_status_status),
     .folds = outside_status_status_folds,
     .fold_count = sizeof outside_status_status_folds / sizeof outside_status_status_folds[0]},
};

const ev_module outside_status_module = {
    .name = "outside.status",
    .selectors = outside_status_selectors,
    .selector_count = sizeof outside_status_selectors / sizeof outside_status_selectors[0],
    .state_bytes = sizeof(outside_status_state),
};
