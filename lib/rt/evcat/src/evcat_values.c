#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/src/evcat_internal.h"

static bool unsigned_in_range(const ev_field *field, uint64_t value) {
    bool above_low = field->low <= 0 || value >= (uint64_t)field->low;
    return above_low && field->high >= 0 && value <= (uint64_t)field->high;
}

static bool element_in_range(const ev_field *field, const unsigned char *element, uint32_t size) {
    int64_t value = 0;
    if (!evcat_scalar_signed(field->scalar)) return unsigned_in_range(field, evcat_load_unsigned(element, size));
    value = evcat_load_signed(element, size);
    return value >= field->low && value <= field->high;
}

static evcat_validity field_values(const ev_field *field, const unsigned char *part, uint64_t part_bytes) {
    evcat_span span;
    if (!field->bounded) return EVCAT_VALID;
    if (!evcat_field_span(field, 0, part_bytes, &span)) return EVCAT_SHORT;
    for (uint64_t offset = 0; offset < span.bytes; offset += span.size) {
        if (!element_in_range(field, part + span.start + offset, span.size)) return EVCAT_OUT_OF_RANGE;
    }
    return EVCAT_VALID;
}

static evcat_validity part_values(const ev_field *fields, uint16_t count, const unsigned char *part,
                                  uint64_t part_bytes) {
    for (uint16_t index = 0; index < count; index++) {
        evcat_validity validity = field_values(&fields[index], part, part_bytes);
        if (validity != EVCAT_VALID) return validity;
    }
    return EVCAT_VALID;
}

evcat_validity evcat_values(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    uint64_t records;
    evcat_validity validity;
    if (!evcat_payload_present(entry, payload, len)) return EVCAT_SHORT;
    validity = part_values(entry->fields, entry->field_count, payload, entry->fixed_bytes);
    records = evcat_record_count(entry, len);
    for (uint64_t record = 0; record < records && validity == EVCAT_VALID; record++) {
        const unsigned char *part = payload + entry->fixed_bytes + record * entry->tail_record_bytes;
        validity = part_values(entry->tail_fields, entry->tail_field_count, part, entry->tail_record_bytes);
    }
    return validity;
}
