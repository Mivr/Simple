#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { NO_SLOT = VIVA_SYNC_PENDING_CAP };

static bool night_of(viva_sync_sync *state, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES],
                     int32_t *night) {
    if (viva_sync_pair_ours(kind, subject, night)) return true;
    if (kind == VIVA_NOTIFY_ADAPTER_FAILING) state->n_ignored = viva_sync_add(state->n_ignored, 1);
    return false;
}

static uint32_t slot_of(const viva_sync_sync *state, int32_t night) {
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        if (state->pending[slot].used != 0 && state->pending[slot].night == night) return slot;
    }
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        if (state->pending[slot].used == 0) return slot;
    }
    return NO_SLOT;
}

static void release(viva_sync_sync *state, int32_t night) {
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        viva_sync_pending *pending = &state->pending[slot];
        if (pending->used != 0 && pending->night == night) memset(pending, 0, sizeof *pending);
    }
}

static uint32_t oldest_raised(const viva_sync_sync *state) {
    uint32_t oldest = 0;
    for (uint32_t index = 1; index < VIVA_SYNC_RAISED_CAP; index++) {
        if (state->raised[index] < state->raised[oldest]) oldest = index;
    }
    return oldest;
}

static void mark_raised(viva_sync_sync *state, int32_t night) {
    uint32_t count = state->n_raised < VIVA_SYNC_RAISED_CAP ? state->n_raised : VIVA_SYNC_RAISED_CAP;
    uint32_t oldest;
    if (viva_sync_raised(state, night)) return;
    if (count < VIVA_SYNC_RAISED_CAP) {
        state->raised[count] = night;
        state->n_raised = count + 1u;
        return;
    }
    oldest = oldest_raised(state);
    if (state->raised[oldest] < night) state->raised[oldest] = night;
}

void viva_sync_sync_on_raise(viva_sync_sync *state, const ev_head *head, const notify_raise *event, ev_bytes tail) {
    int32_t night = 0;
    uint32_t slot;
    (void)tail;
    if (!night_of(state, event->kind, event->subject, &night)) return;
    slot = slot_of(state, night);
    if (slot == NO_SLOT) return;
    state->pending[slot] = (viva_sync_pending){.seq = head->seq, .night = night, .used = 1};
}

void viva_sync_sync_on_opened(viva_sync_sync *state, const ev_head *head, const notify_opened *event, ev_bytes tail) {
    int32_t night = 0;
    (void)head;
    (void)tail;
    if (!night_of(state, event->kind, event->subject, &night)) return;
    mark_raised(state, night);
    release(state, night);
}

void viva_sync_sync_on_rejected(viva_sync_sync *state, const ev_head *head, const notify_rejected *event) {
    int32_t night = 0;
    (void)head;
    if (night_of(state, event->kind, event->subject, &night)) release(state, night);
}

void viva_sync_sync_on_raise_refused(viva_sync_sync *state, const ev_head *head, const viva_raise_refused *event) {
    int32_t night = 0;
    (void)head;
    if (night_of(state, event->kind, event->subject, &night)) release(state, night);
}
