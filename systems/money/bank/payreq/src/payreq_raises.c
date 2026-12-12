#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/src/payreq_inner.h"

enum { PAYREQ_NO_SLOT = PAYREQ_PENDING_CAP };

static bool bank_kind(uint16_t kind) {
    return kind == BANK_NOTIFY_PAYMENT_OVERDUE || kind == BANK_NOTIFY_CARD_GAP;
}

bool payreq_pair_bit(uint16_t kind, uint32_t subject, uint32_t *bit) {
    *bit = 0;
    if (kind == BANK_NOTIFY_PAYMENT_OVERDUE && subject >= 1u && subject <= PAYREQ_REQUESTS_CAP) {
        *bit = subject - 1u;
        return true;
    }
    if (kind == BANK_NOTIFY_CARD_GAP && subject >= PAYREQ_NIGHT_FIRST && subject <= PAYREQ_NIGHT_LAST) {
        *bit = subject - PAYREQ_NIGHT_FIRST;
        return true;
    }
    return false;
}

bool payreq_raised(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    uint32_t bit = 0;
    const uint64_t *words;
    if (raises == NULL || !payreq_pair_bit(kind, subject, &bit)) return false;
    words = kind == BANK_NOTIFY_PAYMENT_OVERDUE ? raises->requests : raises->nights;
    return ((words[bit / PAYREQ_WORD_BITS] >> (bit % PAYREQ_WORD_BITS)) & 1u) != 0u;
}

static uint32_t pending_slot(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        const payreq_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == kind && pending->subject == subject) return slot;
    }
    return PAYREQ_NO_SLOT;
}

static uint32_t free_slot(const payreq_raises *raises) {
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return PAYREQ_NO_SLOT;
}

bool payreq_waiting(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    return raises != NULL && pending_slot(raises, kind, subject) != PAYREQ_NO_SLOT;
}

bool payreq_free_pair(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    uint32_t bit = 0;
    if (!payreq_pair_bit(kind, subject, &bit)) return false;
    return !payreq_raised(raises, kind, subject) && !payreq_waiting(raises, kind, subject);
}

bool payreq_pending_room(const payreq_raises *raises) {
    return raises != NULL && free_slot(raises) != PAYREQ_NO_SLOT;
}

const payreq_pending *payreq_pending_by_seq(const payreq_raises *raises, uint64_t seq) {
    uint32_t bit = 0;
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        const payreq_pending *pending = &raises->pending[slot];
        if (pending->used == 0 || pending->seq != seq) continue;
        if (payreq_pair_bit(pending->kind, pending->subject, &bit)) return pending;
    }
    return NULL;
}

static void count_ignored(payreq_raises *state) {
    if (state->n_ignored < UINT32_MAX) state->n_ignored++;
}

static bool pair_of(payreq_raises *state, uint16_t kind, const uint8_t subject[BANK_SUBJECT_BYTES], uint32_t *number) {
    uint32_t bit = 0;
    if (!bank_kind(kind)) return false;
    if (payreq_subject_get(subject, number) && payreq_pair_bit(kind, *number, &bit)) return true;
    count_ignored(state);
    return false;
}

static void release(payreq_raises *state, uint16_t kind, uint32_t subject) {
    uint32_t slot = pending_slot(state, kind, subject);
    if (slot != PAYREQ_NO_SLOT) memset(&state->pending[slot], 0, sizeof state->pending[slot]);
}

void payreq_raises_on_raise(payreq_raises *state, const ev_head *head, const notify_raise *event, ev_bytes tail) {
    uint32_t subject = 0;
    uint32_t slot;
    (void)tail;
    if (!pair_of(state, event->kind, event->subject, &subject)) return;
    slot = pending_slot(state, event->kind, subject);
    if (slot == PAYREQ_NO_SLOT) slot = free_slot(state);
    if (slot == PAYREQ_NO_SLOT) {
        if (state->n_pending_full < UINT32_MAX) state->n_pending_full++;
        return;
    }
    state->pending[slot] = (payreq_pending){.seq = head->seq, .subject = subject, .kind = event->kind, .used = 1};
}

void payreq_raises_on_opened(payreq_raises *state, const ev_head *head, const notify_opened *event, ev_bytes tail) {
    uint32_t subject = 0;
    uint32_t bit = 0;
    uint64_t *words = event->kind == BANK_NOTIFY_PAYMENT_OVERDUE ? state->requests : state->nights;
    (void)head;
    (void)tail;
    if (!pair_of(state, event->kind, event->subject, &subject) || !payreq_pair_bit(event->kind, subject, &bit)) return;
    words[bit / PAYREQ_WORD_BITS] |= (uint64_t)1 << (bit % PAYREQ_WORD_BITS);
    release(state, event->kind, subject);
}

void payreq_raises_on_rejected(payreq_raises *state, const ev_head *head, const notify_rejected *event) {
    uint32_t subject = 0;
    (void)head;
    if (pair_of(state, event->kind, event->subject, &subject)) release(state, event->kind, subject);
}

void payreq_raises_on_raise_refused(payreq_raises *state, const ev_head *head, const bank_raise_refused *event) {
    uint32_t subject = 0;
    (void)head;
    if (pair_of(state, event->kind, event->subject, &subject)) release(state, event->kind, subject);
}

void payreq_raises_on_started(payreq_raises *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void payreq_raises_on_clock_tick(payreq_raises *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void payreq_raises_on_clock_wake(payreq_raises *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
