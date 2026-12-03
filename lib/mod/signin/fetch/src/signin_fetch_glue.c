#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/signin_fetch_glue.h"

static void signin_fetch_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_on_tick(view, head, &event, out);
}

static void signin_fetch_thunk_issuer(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    signin_issuer event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_on_issuer(view, head, &event, out);
}

static void signin_fetch_thunk_keys_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    signin_keys_wanted event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_on_keys_wanted(view, head, &event, out);
}

static void signin_fetch_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_on_go(view, head, &event, out);
}

static void signin_fetch_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_on_answered(view, head, &event, out);
}

static void signin_fetch_thunk_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_on_done(view, head, &event, out);
}

static void signin_fetch_pace_thunk_issuer(void *state, const ev_head *head, const unsigned char *payload) {
    signin_issuer event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    signin_fetch_pace_on_issuer(state, head, &event, tail);
}

static void signin_fetch_pace_thunk_fetch_now(void *state, const ev_head *head, const unsigned char *payload) {
    signin_fetch_now event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_pace_on_fetch_now(state, head, &event);
}

static void signin_fetch_pace_thunk_fetch_status(void *state, const ev_head *head, const unsigned char *payload) {
    signin_fetch_status event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_pace_on_fetch_status(state, head, &event);
}

static void signin_fetch_pace_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_pace_on_go(state, head, &event);
}

static void signin_fetch_pace_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_pace_on_tick(state, head, &event);
}

static void signin_fetch_pace_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    signin_fetch_pace_on_started(state, head, &event);
}

static const ev_entry *const signin_fetch_slots[] = {
    &clock_tick_entry,     &signin_issuer_entry,    &signin_keys_wanted_entry, &signin_fetch_now_entry,
    &signin_fetch_status_entry, &signin_keys_fetched_entry, &outcall_want_entry, &outcall_go_entry,
    &outcall_request_entry, &outcall_answered_entry, &outcall_result_entry,    &outcall_done_entry};

static const ev_emit signin_fetch_tick_emits[] = {
    {.kind = SIGNIN_FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = SIGNIN_FETCH_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
};

static const ev_emit signin_fetch_issuer_emits[] = {
    {.kind = SIGNIN_FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = SIGNIN_FETCH_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
};

static const ev_emit signin_fetch_keys_wanted_emits[] = {
    {.kind = SIGNIN_FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
    {.kind = SIGNIN_FETCH_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
};

static const ev_emit signin_fetch_go_emits[] = {
    {.kind = SIGNIN_FETCH_SLOT_REQUEST, .most = 1, .entry = &outcall_request_entry},
};

static const ev_emit signin_fetch_answered_emits[] = {
    {.kind = SIGNIN_FETCH_SLOT_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = SIGNIN_FETCH_SLOT_FETCHED, .most = 1, .entry = &signin_keys_fetched_entry},
};

static const ev_emit signin_fetch_done_emits[] = {
    {.kind = SIGNIN_FETCH_SLOT_STATUS, .most = 1, .entry = &signin_fetch_status_entry},
};

static const ev_handler signin_fetch_handlers[] = {
    {.kind = SIGNIN_FETCH_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = signin_fetch_thunk_tick, .emits = signin_fetch_tick_emits,
     .emit_count = sizeof signin_fetch_tick_emits / sizeof signin_fetch_tick_emits[0]},
    {.kind = SIGNIN_FETCH_SLOT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .handle = signin_fetch_thunk_issuer, .emits = signin_fetch_issuer_emits,
     .emit_count = sizeof signin_fetch_issuer_emits / sizeof signin_fetch_issuer_emits[0]},
    {.kind = SIGNIN_FETCH_SLOT_WANTED, .least = sizeof(signin_keys_wanted), .entry = &signin_keys_wanted_entry,
     .handle = signin_fetch_thunk_keys_wanted, .emits = signin_fetch_keys_wanted_emits,
     .emit_count = sizeof signin_fetch_keys_wanted_emits / sizeof signin_fetch_keys_wanted_emits[0]},
    {.kind = SIGNIN_FETCH_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = signin_fetch_thunk_go, .emits = signin_fetch_go_emits,
     .emit_count = sizeof signin_fetch_go_emits / sizeof signin_fetch_go_emits[0]},
    {.kind = SIGNIN_FETCH_SLOT_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = signin_fetch_thunk_answered, .emits = signin_fetch_answered_emits,
     .emit_count = sizeof signin_fetch_answered_emits / sizeof signin_fetch_answered_emits[0]},
    {.kind = SIGNIN_FETCH_SLOT_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = signin_fetch_thunk_done, .emits = signin_fetch_done_emits,
     .emit_count = sizeof signin_fetch_done_emits / sizeof signin_fetch_done_emits[0]},
};

static const ev_fold signin_fetch_pace_folds[] = {
    {.kind = SIGNIN_FETCH_SLOT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .fold = signin_fetch_pace_thunk_issuer},
    {.kind = SIGNIN_FETCH_SLOT_NOW, .least = sizeof(signin_fetch_now), .entry = &signin_fetch_now_entry,
     .fold = signin_fetch_pace_thunk_fetch_now},
    {.kind = SIGNIN_FETCH_SLOT_STATUS, .least = sizeof(signin_fetch_status), .entry = &signin_fetch_status_entry,
     .fold = signin_fetch_pace_thunk_fetch_status},
    {.kind = SIGNIN_FETCH_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = signin_fetch_pace_thunk_go},
    {.kind = SIGNIN_FETCH_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = signin_fetch_pace_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = signin_fetch_pace_thunk_started},
};

static const ev_selector signin_fetch_selectors[] = {
    {.name = "signin.pace", .offset = offsetof(signin_fetch_state, pace), .bytes = sizeof(signin_pace),
     .folds = signin_fetch_pace_folds,
     .fold_count = sizeof signin_fetch_pace_folds / sizeof signin_fetch_pace_folds[0]},
};

static const ev_read signin_fetch_reads[] = {
    {.selector = "signin.pace", .bytes = sizeof(signin_pace)},
};

const ev_module signin_fetch_module = {
    .name = "signin.fetch",
    .handlers = signin_fetch_handlers,
    .handler_count = sizeof signin_fetch_handlers / sizeof signin_fetch_handlers[0],
    .reads = signin_fetch_reads,
    .read_count = sizeof signin_fetch_reads / sizeof signin_fetch_reads[0],
    .selectors = signin_fetch_selectors,
    .selector_count = sizeof signin_fetch_selectors / sizeof signin_fetch_selectors[0],
    .slots = signin_fetch_slots,
    .slot_count = sizeof signin_fetch_slots / sizeof signin_fetch_slots[0],
    .state_bytes = sizeof(signin_fetch_state),
    .scratch_bytes = sizeof(signin_fetch_scratch),
};

const signin_pace *signin_fetch_read_pace(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(signin_pace));
}

bool signin_fetch_emit_fetch_status(ev_out *out, const signin_fetch_status *event) {
    unsigned char *payload = ev_reserve(out, SIGNIN_FETCH_SLOT_STATUS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool signin_fetch_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, SIGNIN_FETCH_SLOT_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *signin_fetch_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SIGNIN_FETCH_SLOT_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool signin_fetch_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, SIGNIN_FETCH_SLOT_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *signin_fetch_emit_keys_fetched(ev_out *out, const signin_keys_fetched *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SIGNIN_FETCH_SLOT_FETCHED, SIGNIN_KEYS_FETCHED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
