#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthchange/src/monthchange_inner.h"

enum { NO_SLOT = MONTHCHANGE_PENDING_CAP, MONTH_BYTES = 4, BYTE_BITS = 8 };

static bool zero_after(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t from) {
    for (uint32_t index = from; index < BOOKS_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    return true;
}

bool monthchange_subject_of(const uint8_t subject[BOOKS_SUBJECT_BYTES], monthchange_key *key) {
    uint32_t bits = 0;
    for (uint32_t index = 0; index < MONTH_BYTES; index++) bits |= (uint32_t)subject[index] << (BYTE_BITS * index);
    key->month = (int32_t)bits;
    key->closes = subject[MONTHCHANGE_CLOSES_AT];
    return monthcheck_month_index(key->month) >= 0 && zero_after(subject, MONTHCHANGE_CLOSES_AT + 1);
}

void monthchange_subject_put(uint8_t subject[BOOKS_SUBJECT_BYTES], monthchange_key key) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    monthcheck_subject_month(subject, 0, key.month);
    subject[MONTHCHANGE_CLOSES_AT] = key.closes;
}

static bool bit_of(monthchange_key key, uint32_t *bit) {
    int32_t index = monthcheck_month_index(key.month);
    if (index < 0) return false;
    *bit = (uint32_t)key.closes * MONTHCHECK_MONTHS + (uint32_t)index;
    return true;
}

bool monthchange_raised(const monthchange_raises *raises, int32_t month, uint8_t closes) {
    monthchange_key key = {.month = month, .closes = closes};
    uint32_t bit = 0;
    if (raises == NULL || !bit_of(key, &bit)) return false;
    return ((raises->raised[bit / MONTHCHANGE_WORD_BITS] >> (bit % MONTHCHANGE_WORD_BITS)) & 1u) != 0;
}

static uint32_t pending_slot(const monthchange_raises *raises, monthchange_key key) {
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        const monthchange_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->month == key.month && pending->closes == key.closes) return slot;
    }
    return NO_SLOT;
}

static uint32_t free_slot(const monthchange_raises *raises) {
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return NO_SLOT;
}

bool monthchange_waiting(const monthchange_raises *raises, int32_t month, uint8_t closes) {
    monthchange_key key = {.month = month, .closes = closes};
    return raises != NULL && pending_slot(raises, key) != NO_SLOT;
}

bool monthchange_pending_room(const monthchange_raises *raises) {
    return free_slot(raises) != NO_SLOT;
}

const monthchange_pending *monthchange_pending_by_seq(const monthchange_raises *raises, uint64_t seq) {
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        const monthchange_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->seq == seq && monthcheck_month_index(pending->month) >= 0) return pending;
    }
    return NULL;
}

static bool ours(monthchange_raises *state, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], monthchange_key *key) {
    if (kind != BOOKS_NOTIFY_CLOSED_CHANGED) return false;
    if (monthchange_subject_of(subject, key)) return true;
    if (state->n_ignored < UINT32_MAX) state->n_ignored++;
    return false;
}

static void release(monthchange_raises *state, monthchange_key key) {
    uint32_t slot = pending_slot(state, key);
    if (slot != NO_SLOT) memset(&state->pending[slot], 0, sizeof state->pending[slot]);
}

void monthchange_raises_on_raise(monthchange_raises *state, const ev_head *head, const notify_raise *event) {
    monthchange_key key = {0};
    uint32_t slot;
    if (!ours(state, event->kind, event->subject, &key)) return;
    slot = pending_slot(state, key);
    if (slot == NO_SLOT) slot = free_slot(state);
    if (slot == NO_SLOT) {
        if (state->n_pending_full < UINT32_MAX) state->n_pending_full++;
        return;
    }
    state->pending[slot] = (monthchange_pending){.seq = head->seq, .month = key.month, .closes = key.closes, .used = 1};
}

void monthchange_raises_on_opened(monthchange_raises *state, const ev_head *head, const notify_opened *event) {
    monthchange_key key = {0};
    uint32_t bit = 0;
    (void)head;
    if (!ours(state, event->kind, event->subject, &key) || !bit_of(key, &bit)) return;
    state->raised[bit / MONTHCHANGE_WORD_BITS] |= (uint64_t)1 << (bit % MONTHCHANGE_WORD_BITS);
    release(state, key);
}

void monthchange_raises_on_rejected(monthchange_raises *state, const ev_head *head, const notify_rejected *event) {
    monthchange_key key = {0};
    (void)head;
    if (ours(state, event->kind, event->subject, &key)) release(state, key);
}

void monthchange_raises_on_raise_refused(monthchange_raises *state, const ev_head *head, const books_raise_refused *event) {
    monthchange_key key = {0};
    (void)head;
    if (ours(state, event->kind, event->subject, &key)) release(state, key);
}

void monthchange_raises_on_started(monthchange_raises *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void monthchange_raises_on_clock_tick(monthchange_raises *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void monthchange_raises_on_clock_wake(monthchange_raises *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
