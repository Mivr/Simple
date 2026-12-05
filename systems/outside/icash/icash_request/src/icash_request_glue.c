#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_request/src/icash_request_glue.h"

static void icash_request_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    icash_request_on_go(view, head, &event, out);
}

static void icash_request_session_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    icash_request_session_on_go(state, head, &event);
}

static void icash_request_session_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    icash_request_session_on_want(state, head, &event);
}

static void icash_request_session_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    icash_request_session_on_done(state, head, &event);
}

static void icash_request_session_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_request_session_on_started(state, head, &event);
}

static const ev_emit icash_request_go_emits[] = {
    {.kind = ICASH_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = ICASH_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = ICASH_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler icash_request_handlers[] = {
    {.kind = ICASH_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = icash_request_thunk_go,
     .emits = icash_request_go_emits, .emit_count = sizeof icash_request_go_emits / sizeof icash_request_go_emits[0]},
};

static const ev_fold icash_request_session_folds[] = {
    {.kind = ICASH_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = icash_request_session_thunk_go},
    {.kind = ICASH_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = icash_request_session_thunk_want},
    {.kind = ICASH_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = icash_request_session_thunk_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = icash_request_session_thunk_started},
};

static const ev_selector icash_request_selectors[] = {
    {.name = "icash.session", .offset = offsetof(icash_request_state, session), .bytes = sizeof(icash_request_session),
     .folds = icash_request_session_folds,
     .fold_count = sizeof icash_request_session_folds / sizeof icash_request_session_folds[0]},
};

static const ev_read icash_request_reads[] = {
    {.selector = "icash.session", .bytes = sizeof(icash_request_session)},
    {.selector = "outside.money", .bytes = sizeof(outside_money_money)},
};

const ev_module icash_request_module = {
    .name = "icash.request",
    .handlers = icash_request_handlers,
    .handler_count = sizeof icash_request_handlers / sizeof icash_request_handlers[0],
    .reads = icash_request_reads,
    .read_count = sizeof icash_request_reads / sizeof icash_request_reads[0],
    .selectors = icash_request_selectors,
    .selector_count = sizeof icash_request_selectors / sizeof icash_request_selectors[0],
    .state_bytes = sizeof(icash_request_state),
    .scratch_bytes = sizeof(icash_request_work),
};

const icash_request_session *icash_request_read_session(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(icash_request_session));
}

const outside_money_money *icash_request_read_money(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(outside_money_money));
}

unsigned char *icash_request_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ICASH_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool icash_request_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, ICASH_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_request_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, ICASH_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
