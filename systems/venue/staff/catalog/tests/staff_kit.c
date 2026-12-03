#include "systems/venue/staff/catalog/tests/staff_kit.h"

#include <string.h>

#include "systems/venue/staff/catalog/staff_catalog.h"

static unsigned char storage[STAFF_KIT_CAP];

static uint32_t scalar_bytes(ev_scalar scalar) {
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

static bool scalar_signed(ev_scalar scalar) {
    return scalar == EV_I8 || scalar == EV_I16 || scalar == EV_I32 || scalar == EV_I64;
}

int64_t staff_kit_scalar_min(ev_scalar scalar) {
    uint32_t bits = scalar_bytes(scalar) * 8;
    if (!scalar_signed(scalar)) return 0;
    if (bits == 64) return INT64_MIN;
    return -(int64_t)((uint64_t)1 << (bits - 1));
}

int64_t staff_kit_scalar_max(ev_scalar scalar) {
    uint32_t bits = scalar_bytes(scalar) * 8;
    if (bits == 64) return INT64_MAX;
    return (int64_t)(((uint64_t)1 << (scalar_signed(scalar) ? bits - 1 : bits)) - 1);
}

static uint64_t load_unsigned(const unsigned char *bytes, uint32_t offset, uint32_t size) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < size; index++) value |= (uint64_t)bytes[offset + index] << (8 * index);
    return value;
}

static void store(unsigned char *bytes, const ev_field *field, int64_t value) {
    uint32_t size = scalar_bytes(field->scalar);
    for (uint32_t byte = 0; byte < size; byte++) {
        bytes[field->offset + byte] = (unsigned char)(((uint64_t)value >> (8 * byte)) & 0xFF);
    }
}

uint64_t staff_kit_tail_total(const ev_entry *entry, const unsigned char *bytes) {
    uint64_t total = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint64_t value = load_unsigned(bytes, field->offset, scalar_bytes(field->scalar));
        if (field->role == EV_TAIL_PART) total += value;
        if (field->role == EV_TAIL_COUNT) total += value * entry->tail_record_bytes;
    }
    return total;
}

uint16_t staff_kit_index(const ev_entry *entry, const char *name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return index;
    }
    return EVCAT_NO_INDEX;
}

const ev_field *staff_kit_field(const ev_entry *entry, const char *name) {
    uint16_t index = staff_kit_index(entry, name);
    return index == EVCAT_NO_INDEX ? NULL : &entry->fields[index];
}

const ev_entry *staff_kit_own_entry(uint16_t index) {
    return index < staff_catalog.entry_count ? staff_catalog.entries[index] : NULL;
}

static void low_records(const ev_entry *entry, staff_kit_payload *payload) {
    uint64_t records = entry->tail_record_bytes == 0 ? 0 : (payload->length - entry->fixed_bytes) / entry->tail_record_bytes;
    for (uint64_t record = 0; record < records; record++) {
        unsigned char *part = payload->bytes + entry->fixed_bytes + record * entry->tail_record_bytes;
        for (uint16_t index = 0; index < entry->tail_field_count; index++) {
            if (entry->tail_fields[index].bounded) store(part, &entry->tail_fields[index], entry->tail_fields[index].low);
        }
    }
}

void staff_kit_set(staff_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value) {
    store(payload->bytes, &entry->fields[index], value);
    payload->length = entry->fixed_bytes + (uint32_t)staff_kit_tail_total(entry, payload->bytes);
    low_records(entry, payload);
}

void staff_kit_set_named(staff_kit_payload *payload, const ev_entry *entry, const char *name, int64_t value) {
    staff_kit_set(payload, entry, staff_kit_index(entry, name), value);
}

void staff_kit_baseline(const ev_entry *entry, staff_kit_payload *payload) {
    payload->bytes = storage;
    memset(storage, 0, sizeof storage);
    payload->length = entry->fixed_bytes;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].bounded) staff_kit_set(payload, entry, index, entry->fields[index].low);
    }
}

void staff_kit_set_records(staff_kit_payload *payload, const ev_entry *entry, uint32_t count) {
    uint16_t index = EVCAT_NO_INDEX;
    for (uint16_t field = 0; field < entry->field_count; field++) {
        if (entry->fields[field].role == EV_TAIL_COUNT) index = field;
    }
    staff_kit_set(payload, entry, index, (int64_t)count);
}

void staff_kit_set_record_field(staff_kit_payload *payload, const ev_entry *entry, staff_kit_slot slot, int64_t value) {
    unsigned char *part = payload->bytes + entry->fixed_bytes + (uint64_t)slot.record * entry->tail_record_bytes;
    store(part, &entry->tail_fields[slot.index], value);
}

evcat_validity staff_kit_judge(const ev_entry *entry, const staff_kit_payload *payload) {
    evcat_validity layout = evcat_layout(entry, payload->bytes, payload->length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload->bytes, payload->length);
}

evcat_validity staff_kit_with(const ev_entry *entry, const char *name, int64_t value) {
    staff_kit_payload payload;
    uint16_t index = staff_kit_index(entry, name);
    staff_kit_baseline(entry, &payload);
    if (index == EVCAT_NO_INDEX) return EVCAT_SHORT;
    staff_kit_set(&payload, entry, index, value);
    return staff_kit_judge(entry, &payload);
}
