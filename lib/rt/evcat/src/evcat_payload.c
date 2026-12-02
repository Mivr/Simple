#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "payload values are read as little-endian");

bool evcat_lists_present(const ev_entry *entry) {
    if (entry->fields == NULL && entry->field_count > 0) return false;
    return entry->tail_fields != NULL || entry->tail_field_count == 0;
}

bool evcat_payload_present(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    if (entry == NULL || (payload == NULL && len > 0)) return false;
    return evcat_lists_present(entry) && len >= entry->fixed_bytes;
}

bool evcat_field_span(const ev_field *field, uint64_t base, uint64_t limit, evcat_span *span) {
    uint32_t size = evcat_scalar_bytes(field->scalar);
    uint64_t bytes = (uint64_t)size * field->count;
    if (size == 0 || field->offset > limit || bytes > limit - field->offset) return false;
    span->start = base + field->offset;
    span->bytes = bytes;
    span->size = size;
    return true;
}

uint64_t evcat_load_unsigned(const unsigned char *element, uint32_t size) {
    uint8_t one = 0;
    uint16_t two = 0;
    uint32_t four = 0;
    uint64_t eight = 0;
    switch (size) {
    case 1: memcpy(&one, element, sizeof one); return one;
    case 2: memcpy(&two, element, sizeof two); return two;
    case 4: memcpy(&four, element, sizeof four); return four;
    case 8: memcpy(&eight, element, sizeof eight); return eight;
    default: return 0;
    }
}

int64_t evcat_load_signed(const unsigned char *element, uint32_t size) {
    int8_t one = 0;
    int16_t two = 0;
    int32_t four = 0;
    int64_t eight = 0;
    switch (size) {
    case 1: memcpy(&one, element, sizeof one); return one;
    case 2: memcpy(&two, element, sizeof two); return two;
    case 4: memcpy(&four, element, sizeof four); return four;
    case 8: memcpy(&eight, element, sizeof eight); return eight;
    default: return 0;
    }
}

uint64_t evcat_record_count(const ev_entry *entry, uint32_t len) {
    if (entry->tail != EV_TAIL_RECORDS || entry->tail_record_bytes == 0 || len < entry->fixed_bytes) return 0;
    return ((uint64_t)len - entry->fixed_bytes) / entry->tail_record_bytes;
}
