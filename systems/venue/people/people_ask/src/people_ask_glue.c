#include <stddef.h>
#include <string.h>

#include "systems/venue/people/people_ask/src/people_ask_glue.h"

static void people_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    people_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit people_ask_call_asked_emits[] = {
    {.kind = PEOPLE_ADD, .most = 1, .entry = &people_add_entry},
    {.kind = PEOPLE_UPDATE, .most = 1, .entry = &people_update_entry},
    {.kind = PEOPLE_REMOVE, .most = 1, .entry = &people_remove_entry},
    {.kind = PEOPLE_ANSWERED, .most = 1, .entry = &people_answered_entry},
};

static const ev_handler people_ask_handlers[] = {
    {.kind = PEOPLE_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = people_ask_thunk_call_asked, .emits = people_ask_call_asked_emits,
     .emit_count = sizeof people_ask_call_asked_emits / sizeof people_ask_call_asked_emits[0]},
};

const ev_module people_ask_module = {
    .name = "people.ask",
    .handlers = people_ask_handlers,
    .handler_count = sizeof people_ask_handlers / sizeof people_ask_handlers[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(people_ask_scratch),
};

unsigned char *people_ask_emit_people_add(ev_out *out, const people_add *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_ADD, PEOPLE_ADD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *people_ask_emit_people_update(ev_out *out, const people_update *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_UPDATE, PEOPLE_UPDATE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool people_ask_emit_people_remove(ev_out *out, const people_remove *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_REMOVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *people_ask_emit_people_answered(ev_out *out, const people_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_ANSWERED, PEOPLE_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
