#include <stddef.h>
#include <string.h>

#include "systems/venue/people/people_view/src/people_view_glue.h"

static void people_view_thunk_people_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                              ev_out *out) {
    people_answered event;
    memcpy(&event, payload, sizeof event);
    people_view_on_people_answered(view, head, &event, out);
}

static const ev_emit people_view_people_answered_emits[] = {
    {.kind = PEOPLE_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler people_view_handlers[] = {
    {.kind = PEOPLE_ANSWERED, .least = sizeof(people_answered), .entry = &people_answered_entry,
     .handle = people_view_thunk_people_answered, .emits = people_view_people_answered_emits,
     .emit_count = sizeof people_view_people_answered_emits / sizeof people_view_people_answered_emits[0]},
};

static const ev_read people_view_reads[] = {
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module people_view_module = {
    .name = "people.view",
    .handlers = people_view_handlers,
    .handler_count = sizeof people_view_handlers / sizeof people_view_handlers[0],
    .reads = people_view_reads,
    .read_count = sizeof people_view_reads / sizeof people_view_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *people_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const venue_people_people *people_view_read_people(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(venue_people_people));
}
