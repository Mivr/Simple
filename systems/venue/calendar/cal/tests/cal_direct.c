#include "systems/venue/calendar/cal/tests/cal_direct.h"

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
    for (uint32_t index = 0; index < cal_module.handler_count; index++) {
        if (cal_module.handlers[index].kind == kind) return &cal_module.handlers[index];
    }
    return NULL;
}

const direct_sink *cal_direct_run(const direct_call *call) {
    static direct_sink sink;
    ev_view_read reads[1] = {{.state = call->calendar, .bytes = sizeof(venue_calendar_calendar)}};
    ev_view view = {.reads = reads, .read_count = call->calendar == NULL ? 0u : 1u, .tail = call->tail,
                    .tail_bytes = call->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = &sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = 1};
    const ev_handler *handler = direct_find(call->kind);
    memset(&sink, 0, sizeof sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
    return &sink;
}
