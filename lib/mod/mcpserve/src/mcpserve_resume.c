#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

static const char empty_text[] = "";

static bool stored_request(const mcpserve_call *call, mcpserve_stored *stored, mcp_in_t *request) {
    mcpserve_parts parts = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {empty_text, 0}};
    const mcpserve_pending *pending = &call->pending;
    if (!mcpserve_call_parts(call, stored)) return false;
    if (mcpserve_headers_damaged(pending->headers, pending->version_bytes, pending->method_bytes, pending->name_bytes)) {
        return false;
    }
    parts.version = stored->parts[MCPSERVE_PART_VERSION];
    parts.method = stored->parts[MCPSERVE_PART_METHOD];
    parts.name = stored->parts[MCPSERVE_PART_NAME];
    *request = mcpserve_request_of(pending->headers, &parts);
    return true;
}

bool mcpserve_answer_stored(mcpserve_work *work, const mcpserve_call *call, uint8_t failed, core_str_t text) {
    mcpserve_stored stored;
    mcp_in_t request;
    uint16_t family = 0;
    uint16_t action = 0;
    work->conn = call->pending.conn;
    if (!stored_request(call, &stored, &request) || !mcpserve_work_fresh(work) ||
        !mcpserve_view_build(&work->scratch->server, work->table) ||
        !mcpserve_position_of(work, &call->pending, &family, &action)) {
        return mcpserve_send_bare(work, MCPSERVE_STATUS_FAILED);
    }
    mcpwrap_reply reply = {request, stored.parts[MCPSERVE_PART_ID], family, action, 1u, failed, {0}, text};
    return mcpserve_send_reply(work, &reply);
}

void mcpserve_resume(mcpserve_work *work, uint32_t index, uint32_t person) {
    const mcpserve_call *call = &work->calls->calls[index];
    mcpserve_stored stored;
    bool sound = mcpserve_call_parts(call, &stored);
    uint8_t caller = call->pending.reader != 0u ? CALL_CALLER_READER : CALL_CALLER_PERSON;
    mcpserve_dispatch dispatch = {call->pending.conn, person, call->pending.tool, caller, 0, {empty_text, 0}};
    mcpserve_resumed resumed = {call->pending.conn, person, MCPSERVE_RESUMED_SENT, {0}};
    work->conn = call->pending.conn;
    work->moved_calls |= 1u << index;
    if (sound) dispatch.args = stored.parts[MCPSERVE_PART_ARGS];
    if (!sound || !mcpserve_dispatch_possible(work, &dispatch)) {
        resumed.outcome = MCPSERVE_RESUMED_REFUSED;
        if (mcpserve_answer_stored(work, call, 1u, (core_str_t){empty_text, 0})) (void)mcpserve_emit_resumed(work->out, &resumed);
        return;
    }
    if (mcpserve_emit_envelope(work, &dispatch) && mcpserve_emit_resumed(work->out, &resumed)) work->sent_calls |= 1u << index;
}

static bool email_of(const ev_view *view, uint16_t email_bytes, core_str_t *email) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    if (tail == NULL || bytes != email_bytes || bytes == 0u || bytes > CALLER_EMAIL_MAX) return false;
    *email = (core_str_t){(const char *)tail, bytes};
    return true;
}

static uint32_t parked_on(const mcpserve_calls *calls, core_str_t email, uint64_t after) {
    core_str_t other = {NULL, 0};
    uint32_t index = mcpserve_parked_next(calls, after);
    while (index < MCPSERVE_CALLS_MAX) {
        if (mcpserve_parked_email(&calls->calls[index], &other) && caller_email_equal(other, email)) return index;
        index = mcpserve_parked_next(calls, calls->calls[index].opened_seq);
    }
    return MCPSERVE_CALLS_MAX;
}

void mcpserve_on_known(const ev_view *view, const ev_head *head, const caller_known *event, ev_out *out) {
    mcpserve_work work;
    core_str_t email = {NULL, 0};
    uint32_t index = MCPSERVE_CALLS_MAX;
    if (event->person == 0u || !email_of(view, event->email_bytes, &email)) return;
    if (mcpserve_work_open(&work, view, head, out)) index = parked_on(work.calls, email, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        mcpserve_resume(&work, index, event->person);
        index = parked_on(work.calls, email, work.calls->calls[index].opened_seq);
    }
    mcpserve_post_known(&work, email);
}

static core_str_t refusal_of(uint8_t reason) {
    if (reason < CALLER_BAD_EMAIL || reason > CALLER_NOT_ADDED) reason = CALLER_NOT_ADDED;
    return core_str_from_cstr(caller_refusal_text(reason));
}

void mcpserve_on_refused(const ev_view *view, const ev_head *head, const caller_refused *event, ev_out *out) {
    mcpserve_work work;
    core_str_t email = {NULL, 0};
    uint32_t index = MCPSERVE_CALLS_MAX;
    mcpserve_resumed resumed = {0, 0, MCPSERVE_RESUMED_REFUSED, {0}};
    if (!email_of(view, event->email_bytes, &email) || !mcpserve_work_open(&work, view, head, out)) return;
    index = parked_on(work.calls, email, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        const mcpserve_call *call = &work.calls->calls[index];
        resumed.conn = call->pending.conn;
        if (!mcpserve_answer_stored(&work, call, 0, refusal_of(event->reason))) return;
        if (!mcpserve_emit_resumed(out, &resumed)) return;
        index = parked_on(work.calls, email, call->opened_seq);
    }
}

void mcpserve_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    mcpserve_work work;
    core_str_t email = {NULL, 0};
    uint32_t index = MCPSERVE_CALLS_MAX;
    if (mcpserve_work_open(&work, view, head, out)) index = mcpserve_parked_next(work.calls, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        const mcpserve_call *call = &work.calls->calls[index];
        uint32_t person = 0;
        if (!mcpserve_call_ends_at(call, event) && mcpserve_parked_email(call, &email)) {
            person = mcpserve_person_of(mcpserve_read_emails(view), email);
        }
        if (person != 0u) {
            mcpserve_resume(&work, index, person);
            break;
        }
        index = mcpserve_parked_next(work.calls, call->opened_seq);
    }
    mcpserve_post_tick(&work, event);
}
