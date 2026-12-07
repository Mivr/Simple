#include "systems/money/bank/wallet/tests/wallet_direct.h"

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
    for (uint32_t index = 0; index < wallet_module.handler_count; index++) {
        if (wallet_module.handlers[index].kind == kind) return &wallet_module.handlers[index];
    }
    return NULL;
}

const direct_sink *wallet_direct_run(const direct_call *call) {
    static direct_sink sink;
    ev_view_read reads[1] = {{.state = call->book, .bytes = sizeof(wallet_book)}};
    ev_view view = {.reads = reads, .read_count = call->book == NULL ? 0u : 1u};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = &sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = 1};
    const ev_handler *handler = direct_find(call->kind);
    memset(&sink, 0, sizeof sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
    return &sink;
}

bool direct_only_rejected(const direct_sink *sink, uint8_t command, uint8_t reason) {
    bank_wallet_rejected rejected;
    if (sink->reserves != 1 || sink->commits != 1 || sink->kinds[0] != BANK_WALLET_REJECTED) return false;
    if (sink->lengths[0] != sizeof rejected) return false;
    memcpy(&rejected, sink->bytes[0], sizeof rejected);
    return rejected.command == command && rejected.reason == reason;
}
