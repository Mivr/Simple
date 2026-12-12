#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/fetch_glue.h"

static void fetch_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    fetch_on_tick(view, head, &event, out);
}

static void fetch_thunk_issuer(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    signin_issuer event;
    memcpy(&event, payload, sizeof event);
    fetch_on_issuer(view, head, &event, out);
}

static void fetch_thunk_keys_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    signin_keys_wanted event;
    memcpy(&event, payload, sizeof event);
    fetch_on_keys_wanted(view, head, &event, out);
}

static void fetch_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    fetch_on_go(view, head, &event, out);
}

static void fetch_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    fetch_on_answered(view, head, &event, out);
}

static void fetch_thunk_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    fetch_on_done(view, head, &event, out);
}

static void fetch_thunk_fetch_now(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                  ev_out *out) {
    signin_fetch_now event;
    memcpy(&event, payload, sizeof event);
    fetch_on_fetch_now(view, head, &event, out);
}

static void fetch_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    fetch_on_started(view, head, &event, out);
}

static void fetch_pace_thunk_issuer(void *state, const ev_head *head, const unsigned char *payload) {
    signin_issuer event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    fetch_pace_on_issuer(state, head, &event, tail);
}

static void fetch_pace_thunk_fetch_now(void *state, const ev_head *head, const unsigned char *payload) {
    signin_fetch_now event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_fetch_now(state, head, &event);
}

static void fetch_pace_thunk_hold(void *state, const ev_head *head, const unsigned char *payload) {
    signin_hold event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_hold(state, head, &event);
}

static void fetch_pace_thunk_fetch_status(void *state, const ev_head *head, const unsigned char *payload) {
    signin_fetch_status event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_fetch_status(state, head, &event);
}

static void fetch_pace_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_go(state, head, &event);
}

static void fetch_pace_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_tick(state, head, &event);
}

static void fetch_pace_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_started(state, head, &event);
}

static void fetch_pace_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    fetch_pace_on_wake(state, head, &event);
}

static const ev_entry *const fetch_slots[] = {
    &clock_tick_entry,     &signin_issuer_entry,    &signin_keys_wanted_entry, &signin_fetch_now_entry,
    &signin_fetch_status_entry, &signin_keys_fetched_entry, &outcall_want_entry, &outcall_go_entry,
    &outcall_request_entry, &outcall_answered_entry, &outcall_result_entry,    &outcall_done_entry,
    &clock_wake_entry,     &signin_hold_entry};

static const ev_emit fetch_tick_emits[] = {
    {.kind = FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = FETCH_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_issuer_emits[] = {
    {.kind = FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = FETCH_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_keys_wanted_emits[] = {
    {.kind = FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = FETCH_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_go_emits[] = {
    {.kind = FETCH_SLOT_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_answered_emits[] = {
    {.kind = FETCH_SLOT_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = FETCH_SLOT_FETCHED, .most = 1, .entry = &signin_keys_fetched_entry},
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_done_emits[] = {
    {.kind = FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_now_emits[] = {
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit fetch_started_emits[] = {
    {.kind = FETCH_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler fetch_handlers[] = {
    {.kind = FETCH_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = fetch_thunk_tick, .emits = fetch_tick_emits,
     .emit_count = sizeof fetch_tick_emits / sizeof fetch_tick_emits[0]},
    {.kind = FETCH_SLOT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .handle = fetch_thunk_issuer, .emits = fetch_issuer_emits,
     .emit_count = sizeof fetch_issuer_emits / sizeof fetch_issuer_emits[0]},
    {.kind = FETCH_SLOT_WANTED, .least = sizeof(signin_keys_wanted), .entry = &signin_keys_wanted_entry,
     .handle = fetch_thunk_keys_wanted, .emits = fetch_keys_wanted_emits,
     .emit_count = sizeof fetch_keys_wanted_emits / sizeof fetch_keys_wanted_emits[0]},
    {.kind = FETCH_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = fetch_thunk_go, .emits = fetch_go_emits,
     .emit_count = sizeof fetch_go_emits / sizeof fetch_go_emits[0]},
    {.kind = FETCH_SLOT_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = fetch_thunk_answered, .emits = fetch_answered_emits,
     .emit_count = sizeof fetch_answered_emits / sizeof fetch_answered_emits[0]},
    {.kind = FETCH_SLOT_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = fetch_thunk_done, .emits = fetch_done_emits,
     .emit_count = sizeof fetch_done_emits / sizeof fetch_done_emits[0]},
    {.kind = FETCH_SLOT_NOW, .least = sizeof(signin_fetch_now), .entry = &signin_fetch_now_entry,
     .handle = fetch_thunk_fetch_now, .emits = fetch_now_emits,
     .emit_count = sizeof fetch_now_emits / sizeof fetch_now_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = fetch_thunk_started, .emits = fetch_started_emits,
     .emit_count = sizeof fetch_started_emits / sizeof fetch_started_emits[0]},
};

static const ev_fold fetch_pace_folds[] = {
    {.kind = FETCH_SLOT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .fold = fetch_pace_thunk_issuer},
    {.kind = FETCH_SLOT_NOW, .least = sizeof(signin_fetch_now), .entry = &signin_fetch_now_entry,
     .fold = fetch_pace_thunk_fetch_now},
    {.kind = FETCH_SLOT_STATUS, .least = sizeof(signin_fetch_status), .entry = &signin_fetch_status_entry,
     .fold = fetch_pace_thunk_fetch_status},
    {.kind = FETCH_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = fetch_pace_thunk_go},
    {.kind = FETCH_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = fetch_pace_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = fetch_pace_thunk_started},
    {.kind = FETCH_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = fetch_pace_thunk_wake},
    {.kind = FETCH_SLOT_HOLD, .least = sizeof(signin_hold), .entry = &signin_hold_entry,
     .fold = fetch_pace_thunk_hold},
};

static const ev_selector fetch_selectors[] = {
    {.name = "signin.pace", .offset = offsetof(fetch_state, pace), .bytes = sizeof(signin_pace),
     .folds = fetch_pace_folds,
     .fold_count = sizeof fetch_pace_folds / sizeof fetch_pace_folds[0]},
};

static const ev_read fetch_reads[] = {
    {.selector = "signin.pace", .bytes = sizeof(signin_pace)},
};

const ev_module fetch_module = {
    .name = "signin.fetch",
    .handlers = fetch_handlers,
    .handler_count = sizeof fetch_handlers / sizeof fetch_handlers[0],
    .reads = fetch_reads,
    .read_count = sizeof fetch_reads / sizeof fetch_reads[0],
    .selectors = fetch_selectors,
    .selector_count = sizeof fetch_selectors / sizeof fetch_selectors[0],
    .slots = fetch_slots,
    .slot_count = sizeof fetch_slots / sizeof fetch_slots[0],
    .state_bytes = sizeof(fetch_state),
    .scratch_bytes = sizeof(signin_fetch_scratch),
};

const signin_pace *fetch_read_pace(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(signin_pace));
}

bool fetch_emit_fetch_status(ev_out *out, const signin_fetch_status *event) {
    unsigned char *payload = ev_reserve(out, FETCH_SLOT_STATUS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool fetch_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, FETCH_SLOT_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *fetch_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FETCH_SLOT_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool fetch_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, FETCH_SLOT_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *fetch_emit_keys_fetched(ev_out *out, const signin_keys_fetched *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FETCH_SLOT_FETCHED, SIGNIN_KEYS_FETCHED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
