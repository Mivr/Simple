#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/tests/payreq_model.h"

enum { WORD = 64, NUMBER_BYTES = 4, NO_SLOT = PAYREQ_PENDING_CAP };

static bool ours(uint16_t kind) {
    return kind == BANK_NOTIFY_PAYMENT_OVERDUE || kind == BANK_NOTIFY_CARD_GAP;
}

static bool number_of(uint16_t kind, const uint8_t *subject, uint32_t *number) {
    *number = (uint32_t)subject[0] | (uint32_t)subject[1] << 8 | (uint32_t)subject[2] << 16 | (uint32_t)subject[3] << 24;
    for (uint32_t index = NUMBER_BYTES; index < BANK_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    if (kind == BANK_NOTIFY_PAYMENT_OVERDUE) return *number >= 1u && *number <= BANK_REQUESTS_MAX;
    return *number >= BANK_DAY_MIN && *number <= BANK_DAY_MAX;
}

static bool known(payreq_raises *raises, uint16_t kind, const uint8_t *subject, uint32_t *number) {
    if (!ours(kind)) return false;
    if (number_of(kind, subject, number)) return true;
    if (raises->n_ignored < UINT32_MAX) raises->n_ignored++;
    return false;
}

static uint32_t slot_of(const payreq_raises *raises, uint16_t kind, uint32_t number) {
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        const payreq_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == kind && pending->subject == number) return slot;
    }
    return NO_SLOT;
}

static uint32_t empty_slot(const payreq_raises *raises) {
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return NO_SLOT;
}

void payreq_model_fold_raise(payreq_raises *raises, uint16_t kind, const uint8_t *subject, uint64_t seq) {
    uint32_t number = 0;
    uint32_t slot;
    if (!known(raises, kind, subject, &number)) return;
    slot = slot_of(raises, kind, number);
    if (slot == NO_SLOT) slot = empty_slot(raises);
    if (slot == NO_SLOT) {
        if (raises->n_pending_full < UINT32_MAX) raises->n_pending_full++;
        return;
    }
    raises->pending[slot] = (payreq_pending){.seq = seq, .subject = number, .kind = kind, .used = 1};
}

static void release(payreq_raises *raises, uint16_t kind, uint32_t number) {
    uint32_t slot = slot_of(raises, kind, number);
    if (slot != NO_SLOT) memset(&raises->pending[slot], 0, sizeof raises->pending[slot]);
}

void payreq_model_fold_opened(payreq_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t number = 0;
    uint32_t bit;
    if (!known(raises, kind, subject, &number)) return;
    bit = kind == BANK_NOTIFY_PAYMENT_OVERDUE ? number - 1u : number - BANK_DAY_MIN;
    if (kind == BANK_NOTIFY_PAYMENT_OVERDUE) raises->requests[bit / WORD] |= (uint64_t)1 << (bit % WORD);
    if (kind == BANK_NOTIFY_CARD_GAP) raises->nights[bit / WORD] |= (uint64_t)1 << (bit % WORD);
    release(raises, kind, number);
}

void payreq_model_fold_release(payreq_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t number = 0;
    if (known(raises, kind, subject, &number)) release(raises, kind, number);
}

static void refused(payreq_reasons *reasons) {
    if (reasons->n_refused < UINT32_MAX) reasons->n_refused++;
}

static bool same_text(const payreq_reasons *reasons, const payreq_reason_slot *slot, const char *text,
                      uint32_t bytes) {
    if (slot->held != PAYREQ_REASON_HELD || slot->len != bytes || slot->len == 0) return false;
    if (slot->offset > PAYREQ_REASON_POOL_BYTES || slot->len > PAYREQ_REASON_MAX) return false;
    if (slot->len > PAYREQ_REASON_POOL_BYTES - slot->offset) return false;
    return memcmp(reasons->pool + slot->offset, text, bytes) == 0;
}

void model_fold_reason(payreq_reasons *reasons, const bank_payreq_reason_set *reason, const char *text,
                       uint32_t tail_bytes) {
    payreq_reason_slot *slot;
    uint32_t room = reasons->used >= PAYREQ_REASON_POOL_BYTES ? 0u : PAYREQ_REASON_POOL_BYTES - reasons->used;
    if (reason->request == 0 || reason->request > BANK_REQUESTS_MAX || reason->reserved != 0 ||
        reason->text_bytes == 0 || reason->text_bytes > BANK_REASON_MAX || tail_bytes != reason->text_bytes) {
        refused(reasons);
        return;
    }
    slot = &reasons->slot[reason->request - 1u];
    if (same_text(reasons, slot, text, tail_bytes)) return;
    if (room < tail_bytes) {
        *slot = (payreq_reason_slot){.held = PAYREQ_REASON_MISSING};
        refused(reasons);
        return;
    }
    memcpy(reasons->pool + reasons->used, text, tail_bytes);
    *slot = (payreq_reason_slot){.offset = reasons->used, .len = (uint16_t)tail_bytes, .held = PAYREQ_REASON_HELD};
    reasons->used += tail_bytes;
}
