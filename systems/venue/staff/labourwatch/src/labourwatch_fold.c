#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

enum { LABOURWATCH_NO_SLOT = LABOURWATCH_PENDING_CAP };

static void count_up(uint32_t *count) {
    if (*count < UINT32_MAX) (*count)++;
}

static bool pair_in(labourwatch_raises *state, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES],
                    labourwatch_pair *pair) {
    if (labourwatch_pair_of(kind, subject, pair)) return true;
    if (labourwatch_labour_kind(kind)) count_up(&state->n_ignored);
    return false;
}

static uint32_t slot_of(const labourwatch_raises *state, const labourwatch_pair *pair) {
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        const labourwatch_pending *pending = &state->pending[slot];
        if (pending->used != 0 && pending->pair.kind == pair->kind &&
            memcmp(pending->pair.subject, pair->subject, NOTIFY_SUBJECT_BYTES) == 0) {
            return slot;
        }
    }
    return LABOURWATCH_NO_SLOT;
}

static uint32_t free_slot(const labourwatch_raises *state) {
    for (uint32_t slot = 0; slot < LABOURWATCH_PENDING_CAP; slot++) {
        if (state->pending[slot].used == 0) return slot;
    }
    return LABOURWATCH_NO_SLOT;
}

static void release(labourwatch_raises *state, const labourwatch_pair *pair) {
    uint32_t slot = slot_of(state, pair);
    if (slot != LABOURWATCH_NO_SLOT) memset(&state->pending[slot], 0, sizeof state->pending[slot]);
}

static void mark_raised(labourwatch_raises *state, const labourwatch_pair *pair) {
    uint32_t count = labourwatch_raised_count(state);
    if (labourwatch_raised(state, pair->kind, pair->subject)) return;
    if (count >= LABOURWATCH_RAISED_CAP) {
        count_up(&state->n_raised_full);
        return;
    }
    state->raised[count] = *pair;
    state->n_raised = count + 1u;
}

void labourwatch_raises_on_raise(labourwatch_raises *state, const ev_head *head, const notify_raise *event,
                                 ev_bytes tail) {
    labourwatch_pair pair;
    uint32_t slot;
    (void)tail;
    if (!pair_in(state, event->kind, event->subject, &pair)) return;
    slot = slot_of(state, &pair);
    if (slot == LABOURWATCH_NO_SLOT) slot = free_slot(state);
    if (slot == LABOURWATCH_NO_SLOT) {
        count_up(&state->n_pending_full);
        return;
    }
    state->pending[slot] = (labourwatch_pending){.seq = head->seq, .pair = pair, .used = 1};
}

void labourwatch_raises_on_opened(labourwatch_raises *state, const ev_head *head, const notify_opened *event,
                                  ev_bytes tail) {
    labourwatch_pair pair;
    (void)head;
    (void)tail;
    if (!pair_in(state, event->kind, event->subject, &pair)) return;
    mark_raised(state, &pair);
    release(state, &pair);
}

void labourwatch_raises_on_rejected(labourwatch_raises *state, const ev_head *head, const notify_rejected *event) {
    labourwatch_pair pair;
    (void)head;
    if (pair_in(state, event->kind, event->subject, &pair)) release(state, &pair);
}

void labourwatch_raises_on_raise_refused(labourwatch_raises *state, const ev_head *head,
                                         const staff_raise_refusal *event) {
    labourwatch_pair pair;
    (void)head;
    if (pair_in(state, event->kind, event->subject, &pair)) release(state, &pair);
}

void labourwatch_raises_on_started(labourwatch_raises *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void labourwatch_raises_on_clock_tick(labourwatch_raises *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void labourwatch_raises_on_clock_wake(labourwatch_raises *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
