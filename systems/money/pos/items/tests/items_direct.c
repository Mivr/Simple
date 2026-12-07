#include "systems/money/pos/items/tests/items_direct.h"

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
    for (uint32_t index = 0; index < items_module.handler_count; index++) {
        if (items_module.handlers[index].kind == kind) return &items_module.handlers[index];
    }
    return NULL;
}

void items_direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[1] = {{.state = call->menu, .bytes = sizeof(items_menu)}};
    ev_view view = {.reads = reads, .read_count = call->menu == NULL ? 0u : 1u};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = 1};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}

void items_direct_fold(items_menu *menu, uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_selector *selector = &items_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = 1};
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(menu, &head, payload);
    }
}

pos_rejected items_direct_rejected(const direct_sink *sink, uint32_t index) {
    pos_rejected rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (index < DIRECT_RECORDS && index < sink->commits && sink->kinds[index] == POS_REJECTED) {
        memcpy(&rejected, sink->bytes[index], sizeof rejected);
    }
    return rejected;
}
