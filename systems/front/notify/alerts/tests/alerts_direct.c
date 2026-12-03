#include "systems/front/notify/alerts/tests/alerts_direct.h"

#include <string.h>

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    alerts_direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    alerts_direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *direct_find(uint16_t kind) {
    for (uint32_t index = 0; index < alerts_module.handler_count; index++) {
        if (alerts_module.handlers[index].kind == kind) return &alerts_module.handlers[index];
    }
    return NULL;
}

void alerts_direct_run(const alerts_direct_call *call, alerts_direct_sink *sink) {
    ev_view_read reads[1] = {{.state = call->list, .bytes = sizeof(alerts_list)}};
    ev_view view = {.reads = reads, .read_count = 1, .tail = call->tail, .tail_bytes = call->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = call->payload_bytes + call->tail_bytes, .kind = call->kind, .seq = 1, .time_us = 1};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}
