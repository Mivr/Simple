#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

static bool origin_end(const evlink *links, const rawfile_record *record, uint64_t *end) {
    uint64_t bytes = EV_RECORD_EVENT_OVERHEAD + evlink_round8(record->head.len);
    if (record->origin.offset < evlink_floor(links) || record->origin.offset > UINT64_MAX - bytes) return false;
    *end = record->origin.offset + bytes;
    return *end <= record->offset;
}

evlink_rc evlink_recover_received(evlink *links, const rawfile_record *record, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    uint64_t end = 0;
    if (!origin_end(links, record, &end)) return EVLINK_CORRUPT;
    if (end > slot->next) {
        slot->next = end;
        slot->ready = false;
    }
    return EVLINK_OK;
}

static bool same_origin(const rawfile_record *origin, const rawfile_record *record) {
    if (origin->system != record->origin.system || origin->head.seq != record->origin.seq) return false;
    if (origin->offset != record->origin.offset) return false;
    return (uint64_t)origin->size <= record->offset && origin->offset <= record->offset - origin->size;
}

static bool same_content(const evlink_delivery *delivery, const rawfile_record *record) {
    const rawfile_record *origin = &delivery->record;
    if (delivery->kind != record->head.kind || origin->head.len != record->head.len) return false;
    if (origin->head.time_us != record->head.time_us) return false;
    if (origin->head.len == 0) return true;
    if (origin->payload == NULL || record->payload == NULL) return false;
    return memcmp(origin->payload, record->payload, origin->head.len) == 0;
}

evlink_rc evlink_model_received(evlink *links, const rawfile_record *record, uint16_t target) {
    evlink_delivery delivery;
    evlink_rc result;
    if (!links->targets[target].known) return EVLINK_MISMATCH;
    result = evlink_peek(links, target, &delivery);
    if (result == EVLINK_END) return EVLINK_MISMATCH;
    if (result != EVLINK_OK) return result;
    if (!same_origin(&delivery.record, record) || !same_content(&delivery, record)) return EVLINK_MISMATCH;
    evlink_take(links, target);
    return EVLINK_OK;
}

evlink_rc evlink_model_skips(evlink *links, uint16_t target, uint64_t position) {
    evlink_target *slot = &links->targets[target];
    uint64_t saved = slot->next;
    evlink_rc result = evlink_find(links, target);
    bool skipped = result == EVLINK_OK && slot->record.offset < position;
    slot->next = saved;
    slot->ready = false;
    if (result != EVLINK_OK && result != EVLINK_END) return result;
    return skipped ? EVLINK_SKIPPED : EVLINK_OK;
}
