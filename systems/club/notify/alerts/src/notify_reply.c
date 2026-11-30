#include <string.h>

#include "systems/club/notify/alerts/src/notify_internal.h"

const ev_type_t *notify_row(uint16_t type) {
    size_t position;
    for (position = 0; position < notify_n_types; position++) {
        if (notify_types[position].id == type) return &notify_types[position];
    }
    return NULL;
}

bool notify_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

void notify_reply(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, notify_row(type), payload, bytes)) return;
    fact.h.corr = input->h.corr;
    fact.h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void notify_refuse(rx_emit_t *out, const ev_t *input, uint32_t notification, uint8_t reason) {
    notify_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.id = notification;
    rejected.command = input->h.type;
    rejected.reason = reason;
    notify_reply(out, input, NOTIFY_REJECTED, &rejected, sizeof rejected);
}
