#include "systems/venue/staff/shifts/tests/shifts_direct.h"

#include <string.h>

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
    for (uint32_t index = 0; index < shifts_module.handler_count; index++) {
        if (shifts_module.handlers[index].kind == kind) return &shifts_module.handlers[index];
    }
    return NULL;
}

void shifts_direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[2] = {{.state = call->roster, .bytes = sizeof(shifts_roster)},
                             {.state = call->calendar, .bytes = sizeof(venue_calendar_calendar)}};
    ev_view view = {.reads = reads, .read_count = 2, .tail = call->tail, .tail_bytes = call->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = call->time_us};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}
