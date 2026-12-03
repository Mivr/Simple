#include "systems/venue/staff/assign/tests/assign_direct.h"

#include <string.h>

#include "systems/venue/staff/assign/assign.h"

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *direct_find(uint16_t kind) {
    for (uint32_t index = 0; index < assign_module.handler_count; index++) {
        if (assign_module.handlers[index].kind == kind) return &assign_module.handlers[index];
    }
    return NULL;
}

void direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[3] = {{.state = call->world.roster, .bytes = sizeof(shifts_roster)},
                             {.state = call->world.calendar, .bytes = sizeof(venue_calendar_calendar)},
                             {.state = call->world.people, .bytes = sizeof(venue_people_people)}};
    ev_view view = {.reads = reads, .read_count = 3, .tail = call->tail, .tail_bytes = call->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}
