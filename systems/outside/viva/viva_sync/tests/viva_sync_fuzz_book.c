#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

enum { ADAPTER = 4, NIGHT_AT = 4, USED_BYTES = 8 };

static viva_sync_sync expected;

static uint32_t word_at(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

void fuzz_subject(int32_t night, uint8_t *subject) {
    uint32_t value = (uint32_t)night;
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    subject[0] = ADAPTER;
    for (uint32_t index = 0; index < 4; index++) subject[NIGHT_AT + index] = (uint8_t)(value >> (8u * index));
}

bool fuzz_ours(uint16_t kind, const uint8_t *subject, int32_t *night) {
    if (kind != VIVA_NOTIFY_ADAPTER_FAILING || word_at(subject) != ADAPTER) return false;
    for (uint32_t index = USED_BYTES; index < NOTIFY_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    *night = (int32_t)word_at(subject + NIGHT_AT);
    return true;
}

bool fuzz_is_raised(const viva_sync_sync *sync, int32_t night) {
    uint32_t count = sync->n_raised < VIVA_SYNC_RAISED_CAP ? sync->n_raised : VIVA_SYNC_RAISED_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (sync->raised[index] == night) return true;
    }
    return false;
}

static void release_model(int32_t night) {
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        if (expected.pending[slot].used != 0 && expected.pending[slot].night == night) {
            memset(&expected.pending[slot], 0, sizeof expected.pending[slot]);
        }
    }
}

static void raise_model(int32_t night, uint64_t seq) {
    uint32_t chosen = VIVA_SYNC_PENDING_CAP;
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP && chosen == VIVA_SYNC_PENDING_CAP; slot++) {
        if (expected.pending[slot].used != 0 && expected.pending[slot].night == night) chosen = slot;
    }
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP && chosen == VIVA_SYNC_PENDING_CAP; slot++) {
        if (expected.pending[slot].used == 0) chosen = slot;
    }
    if (chosen == VIVA_SYNC_PENDING_CAP) return;
    memset(&expected.pending[chosen], 0, sizeof expected.pending[chosen]);
    expected.pending[chosen].seq = seq;
    expected.pending[chosen].night = night;
    expected.pending[chosen].used = 1;
}

static void opened_model(int32_t night) {
    uint32_t count = expected.n_raised < VIVA_SYNC_RAISED_CAP ? expected.n_raised : VIVA_SYNC_RAISED_CAP;
    uint32_t oldest = 0;
    release_model(night);
    if (fuzz_is_raised(&expected, night)) return;
    if (count < VIVA_SYNC_RAISED_CAP) {
        expected.raised[count] = night;
        expected.n_raised = count + 1u;
        return;
    }
    for (uint32_t index = 1; index < VIVA_SYNC_RAISED_CAP; index++) {
        if (expected.raised[index] < expected.raised[oldest]) oldest = index;
    }
    if (expected.raised[oldest] < night) expected.raised[oldest] = night;
}

static bool pair_of(const ev_entry *entry, const unsigned char *payload, uint16_t *kind, const uint8_t **subject) {
    if (entry == &notify_raise_entry || entry == &notify_opened_entry) {
        memcpy(kind, payload + offsetof(notify_raise, kind), sizeof *kind);
        *subject = payload + offsetof(notify_raise, subject);
        return true;
    }
    if (entry == &notify_rejected_entry) {
        memcpy(kind, payload + offsetof(notify_rejected, kind), sizeof *kind);
        *subject = payload + offsetof(notify_rejected, subject);
        return true;
    }
    if (entry != &viva_raise_refused_entry) return false;
    memcpy(kind, payload + offsetof(viva_raise_refused, kind), sizeof *kind);
    *subject = payload + offsetof(viva_raise_refused, subject);
    return true;
}

bool fuzz_book_holds(const viva_sync_sync *before, const viva_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record) {
    uint16_t kind = 0;
    const uint8_t *subject = NULL;
    int32_t night = 0;
    if (!pair_of(entry, record->payload, &kind, &subject)) return fuzz_calls_hold(before, after, entry, record);
    expected = *before;
    if (!fuzz_ours(kind, subject, &night)) {
        if (kind == VIVA_NOTIFY_ADAPTER_FAILING && expected.n_ignored != UINT32_MAX) expected.n_ignored++;
    } else if (entry == &notify_raise_entry) {
        raise_model(night, record->seq);
    } else if (entry == &notify_opened_entry) {
        opened_model(night);
    } else {
        release_model(night);
    }
    return memcmp(&expected, after, sizeof expected) == 0;
}
