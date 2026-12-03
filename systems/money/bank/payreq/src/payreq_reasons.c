#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/src/payreq_inner.h"

static const payreq_reason_slot *slot_of(const payreq_reasons *reasons, uint32_t request) {
    if (reasons == NULL || request == 0 || request > PAYREQ_REQUESTS_CAP) return NULL;
    return &reasons->slot[request - 1u];
}

static core_str_t slot_text(const payreq_reasons *reasons, const payreq_reason_slot *slot) {
    core_str_t empty = {NULL, 0};
    if (slot->offset > PAYREQ_REASON_POOL_BYTES || slot->len > PAYREQ_REASON_MAX) return empty;
    if (slot->len == 0 || slot->len > PAYREQ_REASON_POOL_BYTES - slot->offset) return empty;
    return (core_str_t){reasons->pool + slot->offset, slot->len};
}

core_str_t payreq_reason_of(const payreq_reasons *reasons, const money_bank_bank *bank, uint32_t request) {
    const payreq_reason_slot *slot = slot_of(reasons, request);
    core_str_t empty = {NULL, 0};
    if (slot != NULL && slot->held == PAYREQ_REASON_HELD) return slot_text(reasons, slot);
    if (slot != NULL && slot->held == PAYREQ_REASON_MISSING) return empty;
    return money_bank_reason(bank, request);
}

bool payreq_reason_missing(const payreq_reasons *reasons, const money_bank_bank *bank, uint32_t request) {
    const payreq_reason_slot *slot = slot_of(reasons, request);
    if (slot != NULL && slot->held == PAYREQ_REASON_HELD) return slot_text(reasons, slot).len == 0;
    if (slot != NULL && slot->held == PAYREQ_REASON_MISSING) return true;
    return money_bank_request_of(bank, request) != NULL && !money_bank_reason_complete(bank, request);
}

static bool reason_valid(const bank_payreq_reason_set *event, ev_bytes tail) {
    if (event->request == 0 || event->request > PAYREQ_REQUESTS_CAP || event->reserved != 0) return false;
    if (event->text_bytes == 0 || event->text_bytes > PAYREQ_REASON_MAX) return false;
    return tail.len == event->text_bytes && tail.bytes != NULL;
}

static void count_refused(payreq_reasons *state) {
    if (state->n_refused < UINT32_MAX) state->n_refused++;
}

static uint32_t pool_room(const payreq_reasons *state) {
    return state->used >= PAYREQ_REASON_POOL_BYTES ? 0u : PAYREQ_REASON_POOL_BYTES - state->used;
}

static bool held_already(const payreq_reasons *state, const payreq_reason_slot *slot, ev_bytes tail) {
    core_str_t held = slot_text(state, slot);
    if (slot->held != PAYREQ_REASON_HELD || held.len != tail.len) return false;
    return memcmp(held.ptr, tail.bytes, tail.len) == 0;
}

void payreq_reasons_on_reason_set(payreq_reasons *state, const ev_head *head, const bank_payreq_reason_set *event,
                                  ev_bytes tail) {
    payreq_reason_slot *slot;
    (void)head;
    if (!reason_valid(event, tail)) {
        count_refused(state);
        return;
    }
    slot = &state->slot[event->request - 1u];
    if (held_already(state, slot, tail)) return;
    if (pool_room(state) < tail.len) {
        *slot = (payreq_reason_slot){.offset = 0, .len = 0, .held = PAYREQ_REASON_MISSING, .reserved = 0};
        count_refused(state);
        return;
    }
    memcpy(state->pool + state->used, tail.bytes, tail.len);
    *slot = (payreq_reason_slot){.offset = state->used, .len = (uint16_t)tail.len, .held = PAYREQ_REASON_HELD, .reserved = 0};
    state->used += tail.len;
}
