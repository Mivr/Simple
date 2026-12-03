#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

enum { ALERTS_SLOT_MASK = ALERTS_INDEX_SLOTS - 1, ALERTS_BYTE_MASK = 0xFF, ALERTS_HIGH_BYTE_SHIFT = 8 };

static const uint32_t alerts_fnv_offset_basis = 2166136261u;
static const uint32_t alerts_fnv_prime = 16777619u;

static uint32_t alerts_fnv_step(uint32_t hash, uint8_t byte) {
    return (hash ^ byte) * alerts_fnv_prime;
}

static uint32_t alerts_first_slot(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    uint32_t hash = alerts_fnv_offset_basis;
    hash = alerts_fnv_step(hash, (uint8_t)(kind & ALERTS_BYTE_MASK));
    hash = alerts_fnv_step(hash, (uint8_t)(kind >> ALERTS_HIGH_BYTE_SHIFT));
    for (size_t place = 0; place < NOTIFY_SUBJECT_BYTES; place++) hash = alerts_fnv_step(hash, subject[place]);
    return hash & ALERTS_SLOT_MASK;
}

static bool alerts_names_pair(const alerts_list *list, uint16_t notification, uint16_t kind,
                              const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    const alerts_record *record = alerts_get(list, notification);
    return record != NULL && record->kind == kind && memcmp(record->subject, subject, NOTIFY_SUBJECT_BYTES) == 0;
}

uint32_t alerts_index_find(const alerts_list *list, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    uint32_t slot = alerts_first_slot(kind, subject);
    for (uint32_t probes = 0; probes < ALERTS_INDEX_SLOTS; probes++) {
        uint16_t notification = list->index[slot];
        if (notification == 0u) return 0;
        if (alerts_names_pair(list, notification, kind, subject)) return notification;
        slot = (slot + 1u) & ALERTS_SLOT_MASK;
    }
    return 0;
}

void alerts_index_insert(alerts_list *list, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES],
                         uint16_t notification) {
    uint32_t slot = alerts_first_slot(kind, subject);
    for (uint32_t probes = 0; probes < ALERTS_INDEX_SLOTS; probes++) {
        if (list->index[slot] == 0u) {
            list->index[slot] = notification;
            return;
        }
        slot = (slot + 1u) & ALERTS_SLOT_MASK;
    }
}
