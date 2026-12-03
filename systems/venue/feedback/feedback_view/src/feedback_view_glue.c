#include <stddef.h>
#include <string.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

static void feedback_view_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    feedback_answered event;
    memcpy(&event, payload, sizeof event);
    feedback_view_on_answered(view, head, &event, out);
}

static const ev_emit feedback_view_answered_emits[] = {
    {.kind = FEEDBACK_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler feedback_view_handlers[] = {
    {.kind = FEEDBACK_ANSWERED, .least = sizeof(feedback_answered), .entry = &feedback_answered_entry,
     .handle = feedback_view_thunk_answered, .emits = feedback_view_answered_emits,
     .emit_count = sizeof feedback_view_answered_emits / sizeof feedback_view_answered_emits[0]},
};

static const ev_read feedback_view_reads[] = {
    {.selector = "feedback.book", .bytes = sizeof(requests_book)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module feedback_view_module = {
    .name = "feedback.view",
    .handlers = feedback_view_handlers,
    .handler_count = sizeof feedback_view_handlers / sizeof feedback_view_handlers[0],
    .reads = feedback_view_reads,
    .read_count = sizeof feedback_view_reads / sizeof feedback_view_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *feedback_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const requests_book *feedback_view_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(requests_book));
}

const venue_people_people *feedback_view_read_people(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_people_people));
}
