#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/tests/watch_fuzz.h"

enum { WORD = 64, LOW_BYTES = 4, NONE = WATCH_PENDING_CAP };

static bool subject_invoice(const uint8_t *subject, uint32_t *invoice) {
    uint32_t value = (uint32_t)subject[0] | (uint32_t)subject[1] << 8 | (uint32_t)subject[2] << 16 |
                     (uint32_t)subject[3] << 24;
    for (uint32_t index = LOW_BYTES; index < INVOICES_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    *invoice = value;
    return value >= 1u && value <= WATCH_INVOICES_CAP;
}

static bool ours(watch_raises *raises, uint16_t kind, const uint8_t *subject, uint32_t *invoice) {
    if (kind != INVOICES_NOTIFY_UNPAID) return false;
    if (subject_invoice(subject, invoice)) return true;
    if (raises->n_ignored != UINT32_MAX) raises->n_ignored += 1u;
    return false;
}

static uint32_t slot_of(const watch_raises *raises, uint32_t invoice) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        const watch_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == INVOICES_NOTIFY_UNPAID && pending->invoice == invoice) return slot;
    }
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return NONE;
}

void model_fold_raise(watch_raises *raises, uint16_t kind, const uint8_t *subject, uint64_t seq) {
    uint32_t invoice = 0;
    uint32_t slot;
    if (!ours(raises, kind, subject, &invoice)) return;
    slot = slot_of(raises, invoice);
    if (slot == NONE) {
        if (raises->n_pending_full != UINT32_MAX) raises->n_pending_full += 1u;
        return;
    }
    raises->pending[slot].seq = seq;
    raises->pending[slot].invoice = invoice;
    raises->pending[slot].kind = INVOICES_NOTIFY_UNPAID;
    raises->pending[slot].used = 1;
}

static void drop_pending(watch_raises *raises, uint32_t invoice) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        watch_pending *pending = &raises->pending[slot];
        if (pending->used == 0 || pending->kind != INVOICES_NOTIFY_UNPAID || pending->invoice != invoice) continue;
        memset(pending, 0, sizeof *pending);
        return;
    }
}

void model_fold_opened(watch_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t invoice = 0;
    if (!ours(raises, kind, subject, &invoice)) return;
    raises->raised[(invoice - 1u) / WORD] |= (uint64_t)1 << ((invoice - 1u) % WORD);
    drop_pending(raises, invoice);
}

void model_fold_release(watch_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t invoice = 0;
    if (ours(raises, kind, subject, &invoice)) drop_pending(raises, invoice);
}
