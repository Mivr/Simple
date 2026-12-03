#include <stddef.h>
#include <string.h>

#include "systems/venue/feedback/feedback_ask/src/feedback_ask_glue.h"

static void feedback_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    feedback_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit feedback_ask_call_asked_emits[] = {
    {.kind = FEEDBACK_OPEN, .most = 1, .entry = &feedback_open_entry},
    {.kind = FEEDBACK_EDIT, .most = 1, .entry = &feedback_edit_entry},
    {.kind = FEEDBACK_SET_STATUS, .most = 1, .entry = &feedback_set_status_entry},
    {.kind = FEEDBACK_COMMENT, .most = 1, .entry = &feedback_comment_entry},
    {.kind = FEEDBACK_ANSWERED, .most = 1, .entry = &feedback_answered_entry},
};

static const ev_handler feedback_ask_handlers[] = {
    {.kind = FEEDBACK_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = feedback_ask_thunk_call_asked, .emits = feedback_ask_call_asked_emits,
     .emit_count = sizeof feedback_ask_call_asked_emits / sizeof feedback_ask_call_asked_emits[0]},
};

static const ev_read feedback_ask_reads[] = {
    {.selector = "feedback.book", .bytes = sizeof(requests_book)},
};

const ev_module feedback_ask_module = {
    .name = "feedback.ask",
    .handlers = feedback_ask_handlers,
    .handler_count = sizeof feedback_ask_handlers / sizeof feedback_ask_handlers[0],
    .reads = feedback_ask_reads,
    .read_count = sizeof feedback_ask_reads / sizeof feedback_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(feedback_ask_scratch),
};

unsigned char *feedback_ask_emit_feedback_open(ev_out *out, const feedback_open *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_OPEN, FEEDBACK_OPEN_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *feedback_ask_emit_feedback_edit(ev_out *out, const feedback_edit *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_EDIT, FEEDBACK_EDIT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *feedback_ask_emit_feedback_set_status(ev_out *out, const feedback_set_status *event,
                                                     uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_SET_STATUS, FEEDBACK_SET_STATUS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *feedback_ask_emit_feedback_comment(ev_out *out, const feedback_comment *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_COMMENT, FEEDBACK_COMMENT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *feedback_ask_emit_feedback_answered(ev_out *out, const feedback_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_ANSWERED, FEEDBACK_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const requests_book *feedback_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(requests_book));
}
