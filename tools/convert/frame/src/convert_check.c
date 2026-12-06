#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/frame/src/convert_internal.h"

typedef struct field_part {
    const ev_field *fields;
    uint16_t count;
    const unsigned char *part;
    uint64_t part_bytes;
    bool in_tail;
} field_part;

static const uint8_t SCALAR_BYTES[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};

static uint32_t scalar_bytes(ev_scalar scalar) {
    if ((uint32_t)scalar >= sizeof SCALAR_BYTES) return 0;
    return SCALAR_BYTES[scalar];
}

static bool scalar_signed(ev_scalar scalar) {
    return scalar == EV_I8 || scalar == EV_I16 || scalar == EV_I32 || scalar == EV_I64;
}

static int64_t signed_of(uint64_t bits, uint32_t size) {
    uint64_t sign = (uint64_t)1 << (8u * size - 1u);
    uint64_t mask = size == 8u ? UINT64_MAX : ((uint64_t)1 << (8u * size)) - 1u;
    uint64_t value = bits & mask;
    if ((value & sign) == 0) return (int64_t)value;
    if (size == 8u) return (int64_t)(value - sign) - INT64_MAX - 1;
    return (int64_t)value - (int64_t)(mask + 1u);
}

static bool element_in_range(const ev_field *field, uint64_t bits, uint32_t size) {
    int64_t value;
    if (!scalar_signed(field->scalar)) {
        bool above_low = field->low <= 0 || bits >= (uint64_t)field->low;
        return above_low && field->high >= 0 && bits <= (uint64_t)field->high;
    }
    value = signed_of(bits, size);
    return value >= field->low && value <= field->high;
}

static bool field_out(convert *frame, const field_part *part, const ev_field *field) {
    uint32_t size = scalar_bytes(field->scalar);
    uint64_t bytes = (uint64_t)size * field->count;
    if (!field->bounded || size == 0 || field->offset > part->part_bytes || bytes > part->part_bytes - field->offset) {
        return false;
    }
    for (uint64_t position = 0; position < bytes; position += size) {
        uint64_t bits = convert_load(part->part + field->offset + position, size);
        if (element_in_range(field, bits, size)) continue;
        frame->report.field = field->name;
        frame->report.in_tail = part->in_tail;
        frame->report.value = bits;
        return true;
    }
    return false;
}

static bool part_out(convert *frame, const field_part *part) {
    for (uint16_t index = 0; index < part->count; index++) {
        if (field_out(frame, part, &part->fields[index])) return true;
    }
    return false;
}

static void name_the_field(convert *frame, const convert_item *item) {
    const ev_entry *entry = item->entry;
    field_part part = {entry->fields, entry->field_count, item->payload, entry->fixed_bytes, false};
    uint64_t records = 0;
    if (part_out(frame, &part)) return;
    if (entry->tail == EV_TAIL_RECORDS && entry->tail_record_bytes > 0) {
        records = (item->len - entry->fixed_bytes) / entry->tail_record_bytes;
    }
    part = (field_part){entry->tail_fields, entry->tail_field_count, NULL, entry->tail_record_bytes, true};
    for (uint64_t record = 0; record < records; record++) {
        part.part = item->payload + entry->fixed_bytes + record * entry->tail_record_bytes;
        if (part_out(frame, &part)) return;
    }
}

convert_rc convert_check(convert *frame, const convert_item *item) {
    evcat_validity validity = evcat_layout(item->entry, item->payload, item->len);
    frame->report.system = item->system;
    frame->report.kind = item->kind;
    frame->report.validity = validity;
    if (validity != EVCAT_VALID) return convert_fail(frame, CONVERT_LAYOUT);
    validity = evcat_values(item->entry, item->payload, item->len);
    frame->report.validity = validity;
    if (validity == EVCAT_VALID) return CONVERT_OK;
    if (validity == EVCAT_OUT_OF_RANGE) name_the_field(frame, item);
    return convert_fail(frame, validity == EVCAT_OUT_OF_RANGE ? CONVERT_RANGE : CONVERT_LAYOUT);
}

convert_rc convert_time_of(convert *frame, int64_t seconds, int64_t *micros) {
    if (seconds > INT64_MAX / CONVERT_MICROS || seconds < INT64_MIN / CONVERT_MICROS) {
        frame->report.value = (uint64_t)seconds;
        return convert_fail(frame, CONVERT_TIME);
    }
    *micros = seconds * CONVERT_MICROS;
    return CONVERT_OK;
}
