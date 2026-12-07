#include "systems/venue/reservations/resv_change/tests/resv_change_direct.h"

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
    for (uint32_t index = 0; index < resv_change_module.handler_count; index++) {
        if (resv_change_module.handlers[index].kind == kind) return &resv_change_module.handlers[index];
    }
    return NULL;
}

void resv_change_direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[2] = {{.state = resv_change_bench_book(), .bytes = sizeof(resv_book)},
                             {.state = resv_change_bench_calendar(), .bytes = sizeof(venue_calendar_calendar)}};
    ev_view view = {.reads = reads, .read_count = call->without_state ? 0u : 2u, .tail = call->tail, .tail_bytes = call->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = call->time_us};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}
