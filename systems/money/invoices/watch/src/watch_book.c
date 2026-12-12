#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/src/watch_inner.h"

enum { NO_SLOT = WATCH_PENDING_CAP };

bool watch_raised(const watch_raises *raises, uint32_t invoice) {
    uint32_t bit;
    if (raises == NULL || !watch_invoice_valid(invoice)) return false;
    bit = invoice - 1u;
    return ((raises->raised[bit / WATCH_WORD_BITS] >> (bit % WATCH_WORD_BITS)) & 1u) != 0u;
}

static uint32_t pending_slot(const watch_raises *raises, uint32_t invoice) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        const watch_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == INVOICES_NOTIFY_UNPAID && pending->invoice == invoice) return slot;
    }
    return NO_SLOT;
}

static uint32_t free_slot(const watch_raises *raises) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return NO_SLOT;
}

bool watch_waiting(const watch_raises *raises, uint32_t invoice) {
    return raises != NULL && watch_invoice_valid(invoice) && pending_slot(raises, invoice) != NO_SLOT;
}

bool watch_free(const watch_raises *raises, uint32_t invoice) {
    return watch_invoice_valid(invoice) && !watch_raised(raises, invoice) && !watch_waiting(raises, invoice);
}

bool watch_pending_room(const watch_raises *raises) {
    return raises != NULL && free_slot(raises) != NO_SLOT;
}

const watch_pending *watch_pending_by_seq(const watch_raises *raises, uint64_t seq) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        const watch_pending *pending = &raises->pending[slot];
        if (pending->used == 0 || pending->seq != seq || pending->kind != INVOICES_NOTIFY_UNPAID) continue;
        if (watch_invoice_valid(pending->invoice)) return pending;
    }
    return NULL;
}

static bool pair_of(watch_raises *state, uint16_t kind, const uint8_t subject[INVOICES_SUBJECT_BYTES],
                    uint32_t *invoice) {
    if (kind != INVOICES_NOTIFY_UNPAID) return false;
    if (watch_subject_get(subject, invoice)) return true;
    if (state->n_ignored < UINT32_MAX) state->n_ignored++;
    return false;
}

static void release(watch_raises *state, uint32_t invoice) {
    uint32_t slot = pending_slot(state, invoice);
    if (slot != NO_SLOT) memset(&state->pending[slot], 0, sizeof state->pending[slot]);
}

void watch_raises_on_raise(watch_raises *state, const ev_head *head, const notify_raise *event, ev_bytes tail) {
    uint32_t invoice = 0;
    uint32_t slot;
    (void)tail;
    if (!pair_of(state, event->kind, event->subject, &invoice)) return;
    slot = pending_slot(state, invoice);
    if (slot == NO_SLOT) slot = free_slot(state);
    if (slot == NO_SLOT) {
        if (state->n_pending_full < UINT32_MAX) state->n_pending_full++;
        return;
    }
    state->pending[slot] = (watch_pending){.seq = head->seq, .invoice = invoice, .kind = INVOICES_NOTIFY_UNPAID, .used = 1};
}

void watch_raises_on_opened(watch_raises *state, const ev_head *head, const notify_opened *event, ev_bytes tail) {
    uint32_t invoice = 0;
    uint32_t bit;
    (void)head;
    (void)tail;
    if (!pair_of(state, event->kind, event->subject, &invoice)) return;
    bit = invoice - 1u;
    state->raised[bit / WATCH_WORD_BITS] |= (uint64_t)1 << (bit % WATCH_WORD_BITS);
    release(state, invoice);
}

void watch_raises_on_rejected(watch_raises *state, const ev_head *head, const notify_rejected *event) {
    uint32_t invoice = 0;
    (void)head;
    if (pair_of(state, event->kind, event->subject, &invoice)) release(state, invoice);
}

void watch_raises_on_raise_refused(watch_raises *state, const ev_head *head, const invoices_raise_refused *event) {
    uint32_t invoice = 0;
    (void)head;
    if (pair_of(state, event->kind, event->subject, &invoice)) release(state, invoice);
}

void watch_raises_on_started(watch_raises *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void watch_raises_on_clock_tick(watch_raises *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void watch_raises_on_clock_wake(watch_raises *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
