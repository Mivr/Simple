#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_codec.h"

enum {
    CODEC_SLOT_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CODEC_SLOT_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CODEC_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CODEC_SLOT_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3
};

enum {
    DRIVER_ANSWERED = 0, DRIVER_UNREACHABLE, DRIVER_TLS, DRIVER_TIMEOUT, DRIVER_TOO_LARGE, DRIVER_BAD_ANSWER,
    DRIVER_NO_SECRET, DRIVER_BUSY, DRIVER_NO_ROOM, DRIVER_AGAIN
};

static const char codec_tail[] = "GETservice.invalid";
enum { CODEC_METHOD_BYTES = 3, CODEC_HOST_BYTES = 15 };

static uint8_t answered_outcome(uint16_t status) {
    if (status >= 200u && status <= 299u) return OUTCALL_OUTCOME_OK;
    if (status == 401u || status == 403u) return OUTCALL_OUTCOME_UNAUTHORIZED;
    return status == 429u ? (uint8_t)OUTCALL_OUTCOME_LIMITED : (uint8_t)OUTCALL_OUTCOME_REFUSED;
}

static const uint8_t driver_outcomes[] = {
    OUTCALL_OUTCOME_OK, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT,
    OUTCALL_OUTCOME_TOO_LARGE, OUTCALL_OUTCOME_BAD_ANSWER, OUTCALL_OUTCOME_NOT_CONFIGURED, OUTCALL_OUTCOME_LIMITED,
    OUTCALL_OUTCOME_TOO_LARGE, OUTCALL_OUTCOME_UNKNOWN};

uint8_t outcall_codec_outcome(uint8_t driver_outcome, uint16_t status) {
    if (driver_outcome >= sizeof driver_outcomes) return OUTCALL_OUTCOME_UNKNOWN;
    if (driver_outcome == DRIVER_ANSWERED) return answered_outcome(status);
    return driver_outcomes[driver_outcome];
}

static void codec_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go sent;
    outcall_request request;
    unsigned char *place;
    uint32_t tail = CODEC_METHOD_BYTES + CODEC_HOST_BYTES;
    (void)view;
    memcpy(&sent, payload, sizeof sent);
    memset(&request, 0, sizeof request);
    request.starts = sent.starts;
    request.go_seq = head->seq;
    request.start_by_us = sent.start_by_us;
    request.deadline_us = sent.deadline_us;
    request.budget_ms = sent.budget_ms <= OUTCALL_BUDGET_MAX_MS ? sent.budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    request.method_bytes = CODEC_METHOD_BYTES;
    request.host_bytes = CODEC_HOST_BYTES;
    place = ev_reserve(out, CODEC_SLOT_REQUEST, (uint32_t)sizeof request + tail);
    if (place == NULL) return;
    memcpy(place, &request, sizeof request);
    memcpy(place + sizeof request, codec_tail, tail);
    ev_commit(out);
}

static void codec_on_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered answered;
    outcall_result result;
    unsigned char *place;
    (void)view;
    (void)head;
    memcpy(&answered, payload, sizeof answered);
    memset(&result, 0, sizeof result);
    result.go_seq = answered.go_seq;
    result.retry_after_s = answered.retry_after_s;
    result.http_status = answered.status <= OUTCALL_STATUS_MAX ? answered.status : 0u;
    result.outcome = outcall_codec_outcome(answered.outcome, answered.status);
    result.exchanged = answered.exchanged == 0u ? 0u : 1u;
    memcpy(result.done_arg, &answered.body_bytes, sizeof answered.body_bytes);
    place = ev_reserve(out, CODEC_SLOT_RESULT, sizeof result);
    if (place == NULL) return;
    memcpy(place, &result, sizeof result);
    ev_commit(out);
}

static const ev_entry *const codec_slots[] = {&outcall_go_entry, &outcall_request_entry, &outcall_answered_entry,
                                              &outcall_result_entry};

static const ev_emit codec_go_emits[] = {{.kind = CODEC_SLOT_REQUEST, .most = 1, .entry = &outcall_request_entry}};
static const ev_emit codec_answered_emits[] = {{.kind = CODEC_SLOT_RESULT, .most = 1, .entry = &outcall_result_entry}};

static const ev_handler codec_handlers[] = {
    {.kind = CODEC_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = codec_on_go,
     .emits = codec_go_emits, .emit_count = 1},
    {.kind = CODEC_SLOT_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = codec_on_answered, .emits = codec_answered_emits, .emit_count = 1},
};

const ev_module outcall_codec_module = {
    .name = "outcall.codec",
    .handlers = codec_handlers,
    .handler_count = sizeof codec_handlers / sizeof codec_handlers[0],
    .slots = codec_slots,
    .slot_count = sizeof codec_slots / sizeof codec_slots[0],
};

enum { REFUSER_SLOT_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, REFUSER_SLOT_DONE, REFUSER_SLOT_REQUEST };

static uint32_t refusing;

void outcall_codec_refuse(uint32_t kinds) {
    refusing = kinds;
}

static void refuse_if(uint32_t kind, ev_out *out) {
    if ((refusing & kind) != 0u) (void)ev_reserve(out, REFUSER_SLOT_REQUEST, sizeof(outcall_request));
}

static void refuser_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    refuse_if(OUTCALL_REFUSE_GO, out);
}

static void refuser_on_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    refuse_if(OUTCALL_REFUSE_DONE, out);
}

static const ev_entry *const refuser_slots[] = {&outcall_go_entry, &outcall_done_entry, &outcall_request_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = REFUSER_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = refuser_on_go},
    {.kind = REFUSER_SLOT_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = refuser_on_done},
};

const ev_module outcall_refuser_module = {
    .name = "outcall.refuser",
    .handlers = refuser_handlers,
    .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0],
    .slots = refuser_slots,
    .slot_count = sizeof refuser_slots / sizeof refuser_slots[0],
};
