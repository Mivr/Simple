#include <stddef.h>
#include <string.h>

#include "systems/venue/calendar/calendar_ask/src/calendar_ask_glue.h"

static void calendar_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    calendar_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit calendar_ask_call_asked_emits[] = {
    {.kind = CALENDAR_ANSWERED, .most = 1, .entry = &calendar_answered_entry},
};

static const ev_handler calendar_ask_handlers[] = {
    {.kind = CALENDAR_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = calendar_ask_thunk_call_asked, .emits = calendar_ask_call_asked_emits,
     .emit_count = sizeof calendar_ask_call_asked_emits / sizeof calendar_ask_call_asked_emits[0]},
};

static const ev_read calendar_ask_reads[] = {
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
};

const ev_module calendar_ask_module = {
    .name = "calendar.ask",
    .handlers = calendar_ask_handlers,
    .handler_count = sizeof calendar_ask_handlers / sizeof calendar_ask_handlers[0],
    .reads = calendar_ask_reads,
    .read_count = sizeof calendar_ask_reads / sizeof calendar_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(calendar_ask_scratch),
};

unsigned char *calendar_ask_emit_calendar_answered(ev_out *out, const calendar_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALENDAR_ANSWERED, CALENDAR_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const venue_calendar_calendar *calendar_ask_read_calendar(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(venue_calendar_calendar));
}
