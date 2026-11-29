#include <string.h>

#include "systems/club/people/people/src/people_internal.h"

void people_emit(rx_emit_t *out, const ev_t *command, uint16_t type, const void *payload, size_t n) {
    ev_t fact;
    if (!ev_put(&fact, people_type(type), payload, n)) return;
    fact.h.corr = command->h.corr;
    fact.h.mono_ms = command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void people_reject(rx_emit_t *out, const ev_t *command, uint32_t person, uint32_t holder, uint8_t reason) {
    people_rejected_t r;
    memset(&r, 0, sizeof r);
    r.person = person;
    r.holder = holder;
    r.command = command->h.type;
    r.reason = reason;
    people_emit(out, command, PEOPLE_REJECTED, &r, sizeof r);
}

bool people_decoded(rx_emit_t *out, const ev_t *command, void *payload, size_t n) {
    if (ev_get(command, people_type(command->h.type), payload, n)) return true;
    people_reject(out, command, 0, 0, PEOPLE_REJECT_BAD_COMMAND);
    return false;
}
