#include <stddef.h>
#include <string.h>

#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

static void calendar_view_thunk_calendar_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                                  ev_out *out) {
    calendar_answered event;
    memcpy(&event, payload, sizeof event);
    calendar_view_on_calendar_answered(view, head, &event, out);
}

static const ev_emit calendar_view_calendar_answered_emits[] = {
    {.kind = CALENDAR_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler calendar_view_handlers[] = {
    {.kind = CALENDAR_ANSWERED, .least = sizeof(calendar_answered), .entry = &calendar_answered_entry,
     .handle = calendar_view_thunk_calendar_answered, .emits = calendar_view_calendar_answered_emits,
     .emit_count = sizeof calendar_view_calendar_answered_emits / sizeof calendar_view_calendar_answered_emits[0]},
};

static const ev_read calendar_view_reads[] = {
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
};

const ev_module calendar_view_module = {
    .name = "calendar.view",
    .handlers = calendar_view_handlers,
    .handler_count = sizeof calendar_view_handlers / sizeof calendar_view_handlers[0],
    .reads = calendar_view_reads,
    .read_count = sizeof calendar_view_reads / sizeof calendar_view_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(calendar_view_scratch),
};

unsigned char *calendar_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALENDAR_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const venue_calendar_calendar *calendar_view_read_calendar(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(venue_calendar_calendar));
}
