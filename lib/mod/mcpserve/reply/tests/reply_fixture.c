#include "lib/mod/mcpserve/reply/tests/reply_fixture.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/mcpserve/reply/reply.h"

enum { WAIT_S = 100, SLOT_PENDING = 0, SLOT_SEND = 1, SLOT_CLOSED = 2, SLOT_TICK = 3, SLOT_ASK = 4, SLOT_REQUEST_1 = 5,
       SLOT_REQUEST_2 = 6 };

enum { KIND_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

static uint32_t refusing;

void fixture_refuse(uint32_t kinds) {
    refusing = kinds;
}

static uint32_t index_of(const reply_calls *state, uint64_t conn) {
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        if (state->calls[index].used == 1u && state->calls[index].pending.conn == conn) return index;
    }
    return REPLY_CALLS_MAX;
}

static uint32_t free_index(const reply_calls *state) {
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        if (state->calls[index].used != 1u) return index;
    }
    return REPLY_CALLS_MAX;
}

static void close_call(reply_calls *state, uint64_t conn) {
    uint32_t index = index_of(state, conn);
    if (index < REPLY_CALLS_MAX) memset(&state->calls[index], 0, sizeof state->calls[index]);
}

static bool ranges_hold(const mcpserve_pending *event) {
    if (event->state < MCPSERVE_SENT || event->state > MCPSERVE_PARKED || event->reader > 1u) return false;
    if (event->family > MCPSERVE_FAMILY_MAX || event->action > MCPSERVE_ACTION_MAX) return false;
    return event->tool <= MCPSERVE_TOOL_MAX && event->reserved == 0u;
}

static bool sound(const mcpserve_pending *event, uint32_t tail_bytes) {
    uint64_t sum = (uint64_t)event->id_bytes + event->version_bytes + event->method_bytes + event->name_bytes +
                   event->email_bytes + event->args_bytes;
    if (!ranges_hold(event)) return false;
    return event->id_bytes <= MCPSERVE_ID_MAX && event->email_bytes <= MCPSERVE_EMAIL_MAX &&
           sum <= MCPSERVE_PENDING_TAIL_MAX && sum == tail_bytes;
}

static void fold_pending(void *state, const ev_head *head, const unsigned char *payload) {
    reply_calls *calls = state;
    mcpserve_pending event;
    uint32_t free_place = free_index(calls);
    uint32_t tail_bytes = head->len - (uint32_t)sizeof event;
    memcpy(&event, payload, sizeof event);
    if (free_place >= REPLY_CALLS_MAX || index_of(calls, event.conn) < REPLY_CALLS_MAX) return;
    if (!sound(&event, tail_bytes)) return;
    memset(&calls->calls[free_place], 0, sizeof calls->calls[free_place]);
    calls->calls[free_place].pending = event;
    calls->calls[free_place].opened_seq = head->seq;
    calls->calls[free_place].left_s = WAIT_S;
    calls->calls[free_place].used = 1;
    calls->calls[free_place].fresh = 1;
    memcpy(calls->calls[free_place].tail, payload + sizeof event, tail_bytes);
    if (calls->stash_conn == event.conn && event.state == MCPSERVE_SENT) calls->calls[free_place].envelope_seq = calls->stash_seq;
    calls->stash_conn = 0;
    calls->stash_seq = 0;
}

static void fold_send(void *state, const ev_head *head, const unsigned char *payload) {
    http_send event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (event.last == 1u) close_call(state, event.conn);
}

static void fold_closed(void *state, const ev_head *head, const unsigned char *payload) {
    http_closed event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    close_call(state, event.conn);
}

static void fold_tick(void *state, const ev_head *head, const unsigned char *payload) {
    reply_calls *calls = state;
    clock_tick event;
    uint64_t passed = 0;
    (void)head;
    memcpy(&event, payload, sizeof event);
    passed = 1u + (uint64_t)event.missed;
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        reply_call *call = &calls->calls[index];
        if (call->used != 1u) continue;
        if (call->fresh != 0u) call->fresh = 0;
        else call->left_s = call->left_s > passed ? (uint32_t)(call->left_s - passed) : 0u;
    }
}

static void fold_ask(void *state, const ev_head *head, const unsigned char *payload) {
    reply_calls *calls = state;
    caller_ask event;
    uint32_t index = REPLY_CALLS_MAX;
    memcpy(&event, payload, sizeof event);
    index = index_of(calls, event.conn);
    if (index < REPLY_CALLS_MAX) calls->calls[index].ask_seq = head->seq;
}

static void fold_request(void *state, const ev_head *head, const unsigned char *payload) {
    reply_calls *calls = state;
    call_request event;
    uint32_t index = REPLY_CALLS_MAX;
    memcpy(&event, payload, sizeof event);
    index = index_of(calls, event.ticket.conn);
    if (index < REPLY_CALLS_MAX) {
        calls->calls[index].envelope_seq = head->seq;
        return;
    }
    calls->stash_conn = event.ticket.conn;
    calls->stash_seq = head->seq;
}

static void fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    reply_calls *calls = state;
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    if (head->cause != 0u || event.origin_seq == 0u) return;
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        reply_call *call = &calls->calls[index];
        if (call->used == 1u && (call->envelope_seq == event.origin_seq || call->ask_seq == event.origin_seq)) {
            call->refused = 1;
        }
    }
}

static void fold_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    memset(state, 0, sizeof(reply_calls));
    ((reply_calls *)state)->starts = event.starts;
}

static const ev_entry *const calls_slots[] = {&mcpserve_pending_entry, &http_send_entry, &http_closed_entry,
                                              &clock_tick_entry,       &caller_ask_entry, &call_request_1_entry,
                                              &call_request_2_entry};

static const ev_fold calls_folds[] = {
    {.kind = KIND_BASE + SLOT_PENDING, .least = sizeof(mcpserve_pending), .entry = &mcpserve_pending_entry, .fold = fold_pending},
    {.kind = KIND_BASE + SLOT_SEND, .least = sizeof(http_send), .entry = &http_send_entry, .fold = fold_send},
    {.kind = KIND_BASE + SLOT_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = fold_closed},
    {.kind = KIND_BASE + SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = fold_tick},
    {.kind = KIND_BASE + SLOT_ASK, .least = sizeof(caller_ask), .entry = &caller_ask_entry, .fold = fold_ask},
    {.kind = KIND_BASE + SLOT_REQUEST_1, .least = sizeof(call_request), .entry = &call_request_1_entry, .fold = fold_request},
    {.kind = KIND_BASE + SLOT_REQUEST_2, .least = sizeof(call_request), .entry = &call_request_2_entry, .fold = fold_request},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry, .fold = fold_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold_started},
};

static const ev_selector calls_selectors[] = {
    {.name = "mcpserve.calls", .offset = 0, .bytes = sizeof(reply_calls), .folds = calls_folds,
     .fold_count = sizeof calls_folds / sizeof calls_folds[0]},
};

const ev_module fixture_calls_module = {.name = "mcpserve.fixture", .selectors = calls_selectors, .selector_count = 1,
                                        .slots = calls_slots, .slot_count = sizeof calls_slots / sizeof calls_slots[0],
                                        .state_bytes = sizeof(reply_calls)};

static void refuser_send(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing != 0u) (void)ev_reserve(out, KIND_BASE + 1, sizeof(clock_tick));
}

static const ev_entry *const refuser_slots[] = {&http_send_entry, &clock_tick_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = KIND_BASE, .least = sizeof(http_send), .entry = &http_send_entry, .handle = refuser_send},
};

const ev_module fixture_refuser_module = {.name = "mcpserve.refuser", .handlers = refuser_handlers, .handler_count = 1,
                                          .slots = refuser_slots, .slot_count = 2};
