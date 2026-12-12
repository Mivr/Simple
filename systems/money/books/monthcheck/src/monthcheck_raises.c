#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum {
    NO_SLOT = MONTHCHECK_PENDING_CAP,
    MONTH_BYTES = 4,
    BYTE_BITS = 8,
    BASE_FISCAL = MONTHCHECK_MONTHS * BOOKS_ACCOUNTS_MAX,
    BASE_UNMATCHED = BASE_FISCAL + MONTHCHECK_MONTHS * BOOKS_DEVICES_MAX,
    BASE_MONTH_OPEN = BASE_UNMATCHED + MONTHCHECK_MONTHS
};

static bool books_kind(uint16_t kind) {
    return kind >= BOOKS_NOTIFY_STATEMENT_MISSING && kind <= BOOKS_NOTIFY_MONTH_OPEN;
}

static bool zero_from(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t from) {
    for (uint32_t index = from; index < BOOKS_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    return true;
}

static int32_t month_at(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset) {
    uint32_t bits = 0;
    for (uint32_t index = 0; index < MONTH_BYTES; index++) bits |= (uint32_t)subject[offset + index] << (BYTE_BITS * index);
    return monthcheck_month_index((int32_t)bits);
}

static bool numbered_bit(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t most, uint32_t base, uint32_t *bit) {
    int32_t month = month_at(subject, 1);
    if (subject[0] == 0 || subject[0] > most || month < 0 || !zero_from(subject, 1 + MONTH_BYTES)) return false;
    *bit = base + (uint32_t)(subject[0] - 1u) * MONTHCHECK_MONTHS + (uint32_t)month;
    return true;
}

static bool month_bit(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t base, uint32_t *bit) {
    int32_t month = month_at(subject, 0);
    if (month < 0 || !zero_from(subject, MONTH_BYTES)) return false;
    *bit = base + (uint32_t)month;
    return true;
}

bool monthcheck_pair_bit(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t *bit) {
    *bit = 0;
    if (kind == BOOKS_NOTIFY_STATEMENT_MISSING) return numbered_bit(subject, BOOKS_ACCOUNTS_MAX, 0, bit);
    if (kind == BOOKS_NOTIFY_FISCAL_MISSING) return numbered_bit(subject, BOOKS_DEVICES_MAX, BASE_FISCAL, bit);
    if (kind == BOOKS_NOTIFY_UNMATCHED) return month_bit(subject, BASE_UNMATCHED, bit);
    if (kind == BOOKS_NOTIFY_MONTH_OPEN) return month_bit(subject, BASE_MONTH_OPEN, bit);
    return false;
}

bool monthcheck_raised(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint32_t bit = 0;
    if (raises == NULL || subject == NULL || !monthcheck_pair_bit(kind, subject, &bit)) return false;
    return ((raises->raised[bit / MONTHCHECK_WORD_BITS] >> (bit % MONTHCHECK_WORD_BITS)) & 1u) != 0u;
}

static uint32_t pending_slot(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    for (uint32_t slot = 0; slot < MONTHCHECK_PENDING_CAP; slot++) {
        const monthcheck_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == kind && memcmp(pending->subject, subject, BOOKS_SUBJECT_BYTES) == 0) {
            return slot;
        }
    }
    return NO_SLOT;
}

static uint32_t free_slot(const monthcheck_raises *raises) {
    for (uint32_t slot = 0; slot < MONTHCHECK_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return NO_SLOT;
}

bool monthcheck_waiting(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    return raises != NULL && subject != NULL && pending_slot(raises, kind, subject) != NO_SLOT;
}

bool monthcheck_free_pair(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint32_t bit = 0;
    if (!monthcheck_pair_bit(kind, subject, &bit)) return false;
    return !monthcheck_raised(raises, kind, subject) && !monthcheck_waiting(raises, kind, subject);
}

bool monthcheck_pending_room(const monthcheck_raises *raises) {
    return raises != NULL && free_slot(raises) != NO_SLOT;
}

const monthcheck_pending *monthcheck_pending_by_seq(const monthcheck_raises *raises, uint64_t seq) {
    uint32_t bit = 0;
    for (uint32_t slot = 0; slot < MONTHCHECK_PENDING_CAP; slot++) {
        const monthcheck_pending *pending = &raises->pending[slot];
        if (pending->used == 0 || pending->seq != seq) continue;
        if (monthcheck_pair_bit(pending->kind, pending->subject, &bit)) return pending;
    }
    return NULL;
}

static bool pair_of(monthcheck_raises *state, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint32_t bit = 0;
    if (!books_kind(kind)) return false;
    if (monthcheck_pair_bit(kind, subject, &bit)) return true;
    if (state->n_ignored < UINT32_MAX) state->n_ignored++;
    return false;
}

static void release(monthcheck_raises *state, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint32_t slot = pending_slot(state, kind, subject);
    if (slot != NO_SLOT) memset(&state->pending[slot], 0, sizeof state->pending[slot]);
}

void monthcheck_raises_on_raise(monthcheck_raises *state, const ev_head *head, const notify_raise *event) {
    uint32_t slot;
    if (!pair_of(state, event->kind, event->subject)) return;
    slot = pending_slot(state, event->kind, event->subject);
    if (slot == NO_SLOT) slot = free_slot(state);
    if (slot == NO_SLOT) {
        if (state->n_pending_full < UINT32_MAX) state->n_pending_full++;
        return;
    }
    memset(&state->pending[slot], 0, sizeof state->pending[slot]);
    state->pending[slot].seq = head->seq;
    state->pending[slot].kind = event->kind;
    state->pending[slot].used = 1;
    memcpy(state->pending[slot].subject, event->subject, BOOKS_SUBJECT_BYTES);
}

void monthcheck_raises_on_opened(monthcheck_raises *state, const ev_head *head, const notify_opened *event) {
    uint32_t bit = 0;
    (void)head;
    if (!pair_of(state, event->kind, event->subject) || !monthcheck_pair_bit(event->kind, event->subject, &bit)) return;
    state->raised[bit / MONTHCHECK_WORD_BITS] |= (uint64_t)1 << (bit % MONTHCHECK_WORD_BITS);
    release(state, event->kind, event->subject);
}

void monthcheck_raises_on_rejected(monthcheck_raises *state, const ev_head *head, const notify_rejected *event) {
    (void)head;
    if (pair_of(state, event->kind, event->subject)) release(state, event->kind, event->subject);
}

void monthcheck_raises_on_raise_refused(monthcheck_raises *state, const ev_head *head,
                                        const books_raise_refused *event) {
    (void)head;
    if (pair_of(state, event->kind, event->subject)) release(state, event->kind, event->subject);
}

void monthcheck_raises_on_started(monthcheck_raises *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void monthcheck_raises_on_clock_tick(monthcheck_raises *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void monthcheck_raises_on_clock_wake(monthcheck_raises *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
