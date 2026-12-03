#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

enum { NAME_ROOM = CALLER_NAME_MAX + 1, MICROSECONDS_PER_SECOND = 1000000 };

static const char empty_text[] = "";

void mcpserve_answer_taking(mcpserve_work *work, const mcpserve_taking *call, uint8_t failed, core_str_t text) {
    mcpwrap_reply reply = {*call->request, core_buf_str(&work->id_text), work->wrap.family, work->wrap.action, 1u,
                           failed, {0}, text};
    (void)mcpserve_send_reply(work, &reply);
}

static void answer_failed(mcpserve_work *work, const mcpserve_taking *call) {
    mcpserve_answer_taking(work, call, 1u, (core_str_t){empty_text, 0});
}

static int64_t due_of(const ev_head *head) {
    const int64_t wait_us = (int64_t)MCPSERVE_WAIT_S * MICROSECONDS_PER_SECOND;
    if (!ev_time_known(head) || head->time_us > INT64_MAX - wait_us) return 0;
    return head->time_us + wait_us;
}

static mcpserve_pending pending_of(const mcpserve_work *work, const mcpserve_taking *call, uint8_t state, const core_str_t *parts) {
    mcpserve_pending pending;
    memset(&pending, 0, sizeof pending);
    pending.conn = work->conn;
    pending.due_us = due_of(work->head);
    pending.family = call->family;
    pending.action = call->action;
    pending.tool = call->tool;
    pending.state = state;
    pending.reader = call->reader;
    pending.id_bytes = (uint16_t)parts[MCPSERVE_PART_ID].len;
    pending.version_bytes = (uint16_t)parts[MCPSERVE_PART_VERSION].len;
    pending.method_bytes = (uint16_t)parts[MCPSERVE_PART_METHOD].len;
    pending.name_bytes = (uint16_t)parts[MCPSERVE_PART_NAME].len;
    pending.email_bytes = (uint16_t)parts[MCPSERVE_PART_EMAIL].len;
    pending.headers = call->event->headers;
    pending.args_bytes = (uint32_t)parts[MCPSERVE_PART_ARGS].len;
    return pending;
}

static bool table_room(const mcpserve_work *work) {
    return mcpserve_call_of(work->calls, work->conn) >= MCPSERVE_CALLS_MAX &&
           mcpserve_call_free(work->calls) < MCPSERVE_CALLS_MAX;
}

static bool parts_fit(const core_str_t *parts) {
    uint64_t sum = 0;
    for (uint32_t part = 0; part < MCPSERVE_STORED_PARTS; part++) {
        if (part != MCPSERVE_PART_ARGS && parts[part].len > UINT16_MAX) return false;
        sum += parts[part].len;
    }
    return sum <= MCPSERVE_PENDING_TAIL_MAX && parts[MCPSERVE_PART_ARGS].len <= CALL_ARGS_MAX;
}

static void stored_parts(const mcpserve_work *work, const mcpserve_taking *call, core_str_t *parts) {
    parts[MCPSERVE_PART_ID] = core_buf_str(&work->id_text);
    parts[MCPSERVE_PART_VERSION] = call->parts->version;
    parts[MCPSERVE_PART_METHOD] = call->parts->method;
    parts[MCPSERVE_PART_NAME] = call->parts->name;
    parts[MCPSERVE_PART_EMAIL] = (core_str_t){empty_text, 0};
    parts[MCPSERVE_PART_ARGS] = (core_str_t){empty_text, 0};
}

void mcpserve_send_now(mcpserve_work *work, const mcpserve_taking *call, uint32_t person) {
    core_str_t parts[MCPSERVE_STORED_PARTS];
    mcpserve_dispatch dispatch = {work->conn, person, call->tool, call->caller, 0, core_buf_str(&work->args)};
    mcpserve_pending pending;
    stored_parts(work, call, parts);
    pending = pending_of(work, call, MCPSERVE_SENT, parts);
    if (!table_room(work) || !parts_fit(parts) || !mcpserve_dispatch_possible(work, &dispatch)) {
        answer_failed(work, call);
        return;
    }
    if (!mcpserve_emit_envelope(work, &dispatch)) return;
    (void)mcpserve_emit_call(work, &pending, parts);
}

static bool someone_waits_on(const mcpserve_calls *calls, core_str_t email) {
    core_str_t other = {NULL, 0};
    uint32_t index = mcpserve_parked_next(calls, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        if (mcpserve_parked_email(&calls->calls[index], &other) && caller_email_equal(other, email)) return true;
        index = mcpserve_parked_next(calls, calls->calls[index].opened_seq);
    }
    return false;
}

static void send_ask(mcpserve_work *work, const mcpserve_taking *call) {
    char name_bytes[NAME_ROOM];
    core_buf_t name;
    caller_ask ask;
    unsigned char *tail = NULL;
    if (!core_buf_init(&name, name_bytes, sizeof name_bytes)) return;
    if (!caller_name(call->email, call->reader != 0u, &name) && !core_buf_init(&name, name_bytes, sizeof name_bytes)) {
        return;
    }
    memset(&ask, 0, sizeof ask);
    ask = (caller_ask){work->conn, (uint16_t)call->email.len, (uint16_t)core_buf_len(&name), call->reader, {0}};
    tail = mcpserve_emit_ask(work->out, &ask, (uint32_t)(call->email.len + core_buf_len(&name)));
    if (tail == NULL) return;
    memcpy(tail, call->email.ptr, call->email.len);
    if (core_buf_len(&name) > 0u) memcpy(tail + call->email.len, name_bytes, core_buf_len(&name));
    ev_commit(work->out);
}

void mcpserve_park(mcpserve_work *work, const mcpserve_taking *call) {
    core_str_t parts[MCPSERVE_STORED_PARTS];
    mcpserve_pending pending;
    bool asked = someone_waits_on(work->calls, call->email);
    stored_parts(work, call, parts);
    parts[MCPSERVE_PART_EMAIL] = call->email;
    parts[MCPSERVE_PART_ARGS] = core_buf_str(&work->args);
    pending = pending_of(work, call, MCPSERVE_PARKED, parts);
    if (!table_room(work) || !parts_fit(parts) || call->email.len > CALLER_EMAIL_MAX) {
        answer_failed(work, call);
        return;
    }
    if (!mcpserve_emit_call(work, &pending, parts)) return;
    if (!asked) send_ask(work, call);
}

