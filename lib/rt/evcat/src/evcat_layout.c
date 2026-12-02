#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/src/evcat_internal.h"

static bool zero_bytes(const unsigned char *region, uint64_t bytes) {
    for (uint64_t index = 0; index < bytes; index++) {
        if (region[index] != 0) return false;
    }
    return true;
}

static evcat_validity part_reserved(const ev_field *fields, uint16_t count, const unsigned char *part,
                                    uint64_t part_bytes) {
    for (uint16_t index = 0; index < count; index++) {
        evcat_span span;
        if (fields[index].role != EV_RESERVED) continue;
        if (!evcat_field_span(&fields[index], 0, part_bytes, &span)) return EVCAT_SHORT;
        if (!zero_bytes(part + span.start, span.bytes)) return EVCAT_NOT_ZERO;
    }
    return EVCAT_VALID;
}

static bool load_role(const ev_entry *entry, uint16_t index, const unsigned char *payload, uint64_t *value) {
    evcat_span span;
    if (!evcat_field_span(&entry->fields[index], 0, entry->fixed_bytes, &span)) return false;
    *value = evcat_load_unsigned(payload + span.start, span.size);
    return true;
}

static evcat_validity text_tail(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    uint64_t remaining = (uint64_t)len - entry->fixed_bytes;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        uint64_t part = 0;
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        if (!load_role(entry, index, payload, &part)) return EVCAT_SHORT;
        if (part > remaining) return EVCAT_TAIL_MISMATCH;
        remaining -= part;
    }
    return remaining == 0 ? EVCAT_VALID : EVCAT_TAIL_MISMATCH;
}

static uint16_t count_field(const ev_entry *entry) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_COUNT) return index;
    }
    return EVCAT_NO_INDEX;
}

static evcat_validity records_tail(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    uint64_t tail = (uint64_t)len - entry->fixed_bytes;
    uint64_t record_bytes = entry->tail_record_bytes;
    uint64_t count = 0;
    uint16_t index = count_field(entry);
    if (index == EVCAT_NO_INDEX || record_bytes == 0) return EVCAT_TAIL_MISMATCH;
    if (!load_role(entry, index, payload, &count)) return EVCAT_SHORT;
    if (count > tail / record_bytes || count * record_bytes != tail) return EVCAT_TAIL_MISMATCH;
    return EVCAT_VALID;
}

static evcat_validity tail_shape(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    switch (entry->tail) {
    case EV_TAIL_NONE: return len == entry->fixed_bytes ? EVCAT_VALID : EVCAT_LONG;
    case EV_TAIL_TEXT: return text_tail(entry, payload, len);
    case EV_TAIL_RECORDS: return records_tail(entry, payload, len);
    default: return EVCAT_TAIL_MISMATCH;
    }
}

static evcat_validity records_reserved(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    uint64_t records = evcat_record_count(entry, len);
    for (uint64_t record = 0; record < records; record++) {
        const unsigned char *part = payload + entry->fixed_bytes + record * entry->tail_record_bytes;
        evcat_validity validity = part_reserved(entry->tail_fields, entry->tail_field_count, part,
                                                entry->tail_record_bytes);
        if (validity != EVCAT_VALID) return validity;
    }
    return EVCAT_VALID;
}

evcat_validity evcat_layout(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    evcat_validity validity;
    if (!evcat_payload_present(entry, payload, len)) return EVCAT_SHORT;
    if ((uint64_t)len > (uint64_t)entry->fixed_bytes + entry->tail_max_bytes) return EVCAT_LONG;
    validity = part_reserved(entry->fields, entry->field_count, payload, entry->fixed_bytes);
    if (validity == EVCAT_VALID) validity = tail_shape(entry, payload, len);
    if (validity == EVCAT_VALID) validity = records_reserved(entry, payload, len);
    return validity;
}
