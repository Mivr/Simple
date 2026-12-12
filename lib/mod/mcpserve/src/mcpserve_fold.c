#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

static void count(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static void close_call(mcpserve_calls *state, uint64_t conn) {
    uint32_t index = mcpserve_call_of(state, conn);
    if (index < MCPSERVE_CALLS_MAX) memset(&state->calls[index], 0, sizeof state->calls[index]);
}

void mcpserve_calls_on_received(mcpserve_calls *state, const ev_head *head, const http_received *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    if (mcpserve_headers_damaged(event->headers, event->version_bytes, event->method_bytes, event->name_bytes)) {
        count(&state->damaged);
    }
}

void mcpserve_calls_on_closed(mcpserve_calls *state, const ev_head *head, const http_closed *event) {
    (void)head;
    if (event->reason == HTTP_CLOSED_TIMEOUT && mcpserve_call_of(state, event->conn) < MCPSERVE_CALLS_MAX) {
        count(&state->held_timeouts);
    }
    close_call(state, event->conn);
}

void mcpserve_calls_on_send(mcpserve_calls *state, const ev_head *head, const http_send *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    if (event->last == 1u) close_call(state, event->conn);
}

void mcpserve_calls_on_tick(mcpserve_calls *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        mcpserve_call *call = &state->calls[index];
        if (call->used != 1u) continue;
        if (call->fresh != 0u) {
            call->fresh = 0;
            continue;
        }
        call->left_s = mcpserve_left_after(call->left_s, event->missed);
    }
}

void mcpserve_calls_on_ask(mcpserve_calls *state, const ev_head *head, const caller_ask *event, ev_bytes tail) {
    uint32_t index = mcpserve_call_of(state, event->conn);
    (void)tail;
    if (index < MCPSERVE_CALLS_MAX && state->calls[index].pending.state == MCPSERVE_PARKED) {
        state->calls[index].ask_seq = head->seq;
    }
}

static void adopt_envelope(mcpserve_calls *state, mcpserve_call *call) {
    if (call->pending.state == MCPSERVE_SENT && state->stash_seq != 0u && state->stash_conn == call->pending.conn) {
        call->envelope_seq = state->stash_seq;
    }
    state->stash_conn = 0;
    state->stash_seq = 0;
}

static void open_call(mcpserve_call *call, const ev_head *head, const mcpserve_pending *event, ev_bytes tail) {
    memset(call, 0, sizeof *call);
    call->pending = *event;
    call->opened_seq = head->seq;
    call->left_s = MCPSERVE_WAIT_S;
    call->used = 1;
    call->fresh = 1;
    if (tail.len > 0u) memcpy(call->tail, tail.bytes, tail.len);
}

void mcpserve_calls_on_pending(mcpserve_calls *state, const ev_head *head, const mcpserve_pending *event, ev_bytes tail) {
    uint32_t index = mcpserve_call_free(state);
    if (!mcpserve_pending_sound(event, tail.len) || mcpserve_call_of(state, event->conn) < MCPSERVE_CALLS_MAX) {
        count(&state->ignored);
        return;
    }
    if (index >= MCPSERVE_CALLS_MAX) {
        count(&state->full);
        return;
    }
    open_call(&state->calls[index], head, event, tail);
    adopt_envelope(state, &state->calls[index]);
}

void mcpserve_calls_on_resumed(mcpserve_calls *state, const ev_head *head, const mcpserve_resumed *event) {
    uint32_t index = mcpserve_call_of(state, event->conn);
    (void)head;
    if (index >= MCPSERVE_CALLS_MAX || state->calls[index].pending.state != MCPSERVE_PARKED) return;
    if (event->outcome == MCPSERVE_RESUMED_SENT) {
        state->calls[index].pending.state = MCPSERVE_SENT;
        state->calls[index].person = event->person;
        return;
    }
    if (event->outcome == MCPSERVE_RESUMED_REFUSED) {
        memset(&state->calls[index], 0, sizeof state->calls[index]);
        return;
    }
    count(&state->ignored);
}

void mcpserve_calls_on_request(mcpserve_calls *state, const ev_head *head, const call_request *event, ev_bytes tail) {
    uint32_t index = mcpserve_call_of(state, event->ticket.conn);
    (void)tail;
    if (index < MCPSERVE_CALLS_MAX) {
        state->calls[index].envelope_seq = head->seq;
        return;
    }
    state->stash_conn = event->ticket.conn;
    state->stash_seq = head->seq;
}

static void refuse_parked_like(mcpserve_calls *state, const mcpserve_call *asker) {
    core_str_t email = {NULL, 0};
    core_str_t other = {NULL, 0};
    if (!mcpserve_parked_email(asker, &email)) return;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        mcpserve_call *call = &state->calls[index];
        if (call->used != 1u || call->pending.state != MCPSERVE_PARKED || !mcpserve_parked_email(call, &other)) continue;
        if (caller_email_equal(email, other)) call->refused = 1;
    }
}

void mcpserve_calls_on_step_refused(mcpserve_calls *state, const ev_head *head, const ev_step_refused *event) {
    if (head->cause != 0u || event->origin_seq == 0u) return;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        mcpserve_call *call = &state->calls[index];
        if (call->used != 1u) continue;
        if (call->envelope_seq == event->origin_seq) call->refused = 1;
        if (call->ask_seq == event->origin_seq && call->pending.state == MCPSERVE_PARKED) {
            call->refused = 1;
            refuse_parked_like(state, call);
        }
    }
}

void mcpserve_calls_on_wake(mcpserve_calls *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void mcpserve_calls_on_started(mcpserve_calls *state, const ev_head *head, const ev_started *event) {
    uint32_t held_timeouts = state->held_timeouts;
    (void)head;
    memset(state, 0, sizeof *state);
    state->starts = event->starts;
    state->held_timeouts = held_timeouts;
}
