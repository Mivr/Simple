#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

void pos_emit(const pos_reply_t *reply, uint16_t type, const void *payload, size_t bytes) {
    rx_emit_t *out = reply->out;
    ev_t fact;
    if (!ev_put(&fact, pos_type(type), payload, bytes)) return;
    fact.h.corr = reply->command->h.corr;
    fact.h.mono_ms = reply->command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n] = fact;
        out->n = (uint8_t)(out->n + 1u);
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

pos_rejected_t pos_refusal(const pos_reply_t *reply, uint8_t reason) {
    pos_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = reply->command->h.type;
    rejected.reason = reason;
    return rejected;
}

void pos_refuse(const pos_reply_t *reply, const pos_rejected_t *rejected) {
    pos_emit(reply, POS_REJECTED, rejected, sizeof *rejected);
}

void pos_emit_dropped(const pos_reply_t *reply, uint32_t key) {
    pos_key_t dropped;
    memset(&dropped, 0, sizeof dropped);
    dropped.key = key;
    pos_emit(reply, POS_ITEM_DROPPED, &dropped, sizeof dropped);
}

void pos_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    pos_reply_t reply;
    if (slices == NULL || slices[0] == NULL || event == NULL || out == NULL) return;
    reply.catalog = slices[0];
    reply.command = event;
    reply.out = out;
    switch (event->h.type) {
    case POS_PUT_ITEM: pos_react_put_item(&reply); break;
    case POS_PUT_ITEM_NAME: pos_react_put_name(&reply); break;
    case POS_PUT_GROUP: pos_react_put_group(&reply); break;
    case POS_PULL_COMPLETE: pos_react_pull_complete(&reply); break;
    case POS_CHANGE_DONE: pos_react_change_done(&reply); break;
    case POS_CHANGE_REFUSED: pos_react_change_refused(&reply); break;
    case POS_REQUEST_ADD: pos_react_request_add(&reply); break;
    case POS_REQUEST_CHANGE: pos_react_request_change(&reply); break;
    default: break;
    }
}
