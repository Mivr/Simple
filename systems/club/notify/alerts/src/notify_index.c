#include <string.h>

#include "systems/club/notify/alerts/src/notify_internal.h"

enum { NOTIFY_SLOT_MASK = NOTIFY_INDEX_SLOTS - 1, NOTIFY_BYTE_MASK = 0xFF, NOTIFY_HIGH_BYTE_SHIFT = 8 };

static const uint32_t notify_fnv_offset_basis = 2166136261u;
static const uint32_t notify_fnv_prime = 16777619u;

static uint32_t fnv_step(uint32_t hash, uint8_t byte) {
    return (hash ^ byte) * notify_fnv_prime;
}

static uint32_t first_slot(uint16_t kind, const uint8_t subject[CLUB_ID_BYTES]) {
    uint32_t hash = notify_fnv_offset_basis;
    size_t position;
    hash = fnv_step(hash, (uint8_t)(kind & NOTIFY_BYTE_MASK));
    hash = fnv_step(hash, (uint8_t)(kind >> NOTIFY_HIGH_BYTE_SHIFT));
    for (position = 0; position < CLUB_ID_BYTES; position++) hash = fnv_step(hash, subject[position]);
    return hash & NOTIFY_SLOT_MASK;
}

static bool names_pair(const notify_slice_t *slice, uint16_t notification, uint16_t kind,
                       const uint8_t subject[CLUB_ID_BYTES]) {
    const notify_record_t *record;
    if (notification > NOTIFY_CAP) return false;
    record = &slice->records[notification - 1u];
    return record->kind == kind && memcmp(record->subject, subject, CLUB_ID_BYTES) == 0;
}

uint32_t notify_index_find(const notify_slice_t *slice, uint16_t kind, const uint8_t subject[CLUB_ID_BYTES]) {
    uint32_t slot = first_slot(kind, subject);
    uint32_t probes;
    for (probes = 0; probes < NOTIFY_INDEX_SLOTS; probes++) {
        uint16_t notification = slice->index[slot];
        if (notification == 0) return 0;
        if (names_pair(slice, notification, kind, subject)) return notification;
        slot = (slot + 1u) & NOTIFY_SLOT_MASK;
    }
    return 0;
}

void notify_index_insert(notify_slice_t *slice, uint16_t kind, const uint8_t subject[CLUB_ID_BYTES],
                         uint16_t notification) {
    uint32_t slot = first_slot(kind, subject);
    uint32_t probes;
    for (probes = 0; probes < NOTIFY_INDEX_SLOTS; probes++) {
        if (slice->index[slot] == 0) {
            slice->index[slot] = notification;
            return;
        }
        slot = (slot + 1u) & NOTIFY_SLOT_MASK;
    }
}
