#include <stdbool.h>

#include "systems/venue/staff/catalog/tests/staff_kit.h"

static uint32_t size_of_scalar(ev_scalar scalar) {
    switch (scalar) {
    case EV_U64:
    case EV_I64: return 8;
    case EV_U32:
    case EV_I32: return 4;
    case EV_U16:
    case EV_I16: return 2;
    default: return 1;
    }
}

static bool signed_scalar(ev_scalar scalar) {
    return scalar == EV_I8 || scalar == EV_I16 || scalar == EV_I32 || scalar == EV_I64;
}

static int64_t read_value(const unsigned char *bytes, const ev_field *field) {
    uint32_t size = size_of_scalar(field->scalar);
    uint64_t raw = 0;
    for (uint32_t index = 0; index < size; index++) raw |= (uint64_t)bytes[field->offset + index] << (8 * index);
    if (!signed_scalar(field->scalar)) return (int64_t)raw;
    if (size == 8) return raw > (uint64_t)INT64_MAX ? -(int64_t)(UINT64_MAX - raw) - 1 : (int64_t)raw;
    return raw >= ((uint64_t)1 << (size * 8 - 1)) ? (int64_t)raw - (int64_t)((uint64_t)1 << (size * 8)) : (int64_t)raw;
}

static bool reserved_clean(const ev_field *field, const unsigned char *part) {
    uint32_t total = size_of_scalar(field->scalar) * field->count;
    if (field->role != EV_RESERVED) return true;
    for (uint32_t byte = 0; byte < total; byte++) {
        if (part[field->offset + byte] != 0) return false;
    }
    return true;
}

static bool range_clean(const ev_field *field, const unsigned char *part) {
    int64_t value;
    if (!field->bounded || field->count != 1) return true;
    value = read_value(part, field);
    return value >= field->low && value <= field->high;
}

static bool part_clean(const ev_field *fields, uint16_t count, const unsigned char *part) {
    for (uint16_t index = 0; index < count; index++) {
        if (!reserved_clean(&fields[index], part) || !range_clean(&fields[index], part)) return false;
    }
    return true;
}

static bool tail_fits(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    if (entry->tail == EV_TAIL_NONE) return length == entry->fixed_bytes;
    if ((uint64_t)length > (uint64_t)entry->fixed_bytes + entry->tail_max_bytes) return false;
    return (uint64_t)length - entry->fixed_bytes == staff_kit_tail_total(entry, bytes);
}

static bool records_clean(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    uint32_t record_bytes = entry->tail_record_bytes;
    if (entry->tail != EV_TAIL_RECORDS) return true;
    for (uint32_t offset = entry->fixed_bytes; offset + record_bytes <= length; offset += record_bytes) {
        if (!part_clean(entry->tail_fields, entry->tail_field_count, bytes + offset)) return false;
    }
    return true;
}

bool staff_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    if (length < entry->fixed_bytes) return false;
    if (!tail_fits(entry, bytes, length)) return false;
    return part_clean(entry->fields, entry->field_count, bytes) && records_clean(entry, bytes, length);
}

static bool refused_at(const ev_entry *entry, uint16_t index, int64_t value) {
    staff_kit_payload payload;
    staff_kit_baseline(entry, &payload);
    staff_kit_set(&payload, entry, index, value);
    return staff_kit_judge(entry, &payload) != EVCAT_VALID;
}

static bool valid_at(const ev_entry *entry, uint16_t index, int64_t value) {
    staff_kit_payload payload;
    staff_kit_baseline(entry, &payload);
    staff_kit_set(&payload, entry, index, value);
    return staff_kit_judge(entry, &payload) == EVCAT_VALID;
}

static int field_edges(const ev_entry *entry, uint16_t index) {
    const ev_field *field = &entry->fields[index];
    int failures = 0;
    if (!valid_at(entry, index, field->low)) failures++;
    if (!valid_at(entry, index, field->high)) failures++;
    if (field->low > staff_kit_scalar_min(field->scalar) && !refused_at(entry, index, field->low - 1)) failures++;
    if (field->high < staff_kit_scalar_max(field->scalar) && !refused_at(entry, index, field->high + 1)) failures++;
    return failures;
}

int staff_kit_edges(const ev_entry *entry) {
    int failures = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].bounded) failures += field_edges(entry, index);
    }
    return failures;
}

static bool record_judges(const ev_entry *entry, uint16_t index, int64_t value, evcat_validity wanted) {
    staff_kit_payload payload;
    staff_kit_baseline(entry, &payload);
    staff_kit_set_records(&payload, entry, 1);
    staff_kit_set_record_field(&payload, entry, (staff_kit_slot){0, index, 0}, value);
    return staff_kit_judge(entry, &payload) == wanted;
}

static int record_field_edges(const ev_entry *entry, uint16_t index) {
    const ev_field *field = &entry->tail_fields[index];
    int failures = 0;
    if (!record_judges(entry, index, field->low, EVCAT_VALID)) failures++;
    if (!record_judges(entry, index, field->high, EVCAT_VALID)) failures++;
    if (field->low > staff_kit_scalar_min(field->scalar) && !record_judges(entry, index, field->low - 1, EVCAT_OUT_OF_RANGE)) failures++;
    if (field->high < staff_kit_scalar_max(field->scalar) && !record_judges(entry, index, field->high + 1, EVCAT_OUT_OF_RANGE)) failures++;
    return failures;
}

int staff_kit_record_edges(const ev_entry *entry) {
    int failures = 0;
    for (uint16_t index = 0; index < entry->tail_field_count; index++) {
        if (entry->tail_fields[index].bounded) failures += record_field_edges(entry, index);
    }
    return failures;
}
