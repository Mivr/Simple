#include "systems/venue/reservations/catalog/tests/reservations_kit.h"

#include <string.h>

#include "systems/venue/reservations/catalog/reservations_catalog.h"

static unsigned char storage[RESERVATIONS_KIT_CAP];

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

int64_t reservations_kit_scalar_min(ev_scalar scalar) {
    uint32_t bits = scalar_bytes(scalar) * 8;
    if (!scalar_signed(scalar)) return 0;
    if (bits == 64) return INT64_MIN;
    return -(int64_t)((uint64_t)1 << (bits - 1));
}

int64_t reservations_kit_scalar_max(ev_scalar scalar) {
    uint32_t bits = scalar_bytes(scalar) * 8;
    if (bits == 64) return INT64_MAX;
    return (int64_t)(((uint64_t)1 << (scalar_signed(scalar) ? bits - 1 : bits)) - 1);
}

static uint64_t load_unsigned(const unsigned char *bytes, uint32_t offset, uint32_t size) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < size; index++) value |= (uint64_t)bytes[offset + index] << (8 * index);
    return value;
}

static int64_t load_value(const unsigned char *bytes, const ev_field *field) {
    uint32_t size = scalar_bytes(field->scalar);
    uint64_t raw = load_unsigned(bytes, field->offset, size);
    if (!scalar_signed(field->scalar)) return (int64_t)raw;
    if (size == 8) return raw > (uint64_t)INT64_MAX ? -(int64_t)(UINT64_MAX - raw) - 1 : (int64_t)raw;
    return raw >= ((uint64_t)1 << (size * 8 - 1)) ? (int64_t)raw - (int64_t)((uint64_t)1 << (size * 8)) : (int64_t)raw;
}

uint64_t reservations_kit_tail_sum(const ev_entry *entry, const unsigned char *bytes) {
    uint64_t sum = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->role == EV_TAIL_PART) sum += load_unsigned(bytes, field->offset, scalar_bytes(field->scalar));
    }
    return sum;
}

void reservations_kit_set(reservations_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value) {
    const ev_field *field = &entry->fields[index];
    uint32_t size = scalar_bytes(field->scalar);
    for (uint32_t byte = 0; byte < size; byte++) {
        payload->bytes[field->offset + byte] = (unsigned char)(((uint64_t)value >> (8 * byte)) & 0xFF);
    }
    payload->length = entry->fixed_bytes + (uint32_t)reservations_kit_tail_sum(entry, payload->bytes);
}

void reservations_kit_baseline(const ev_entry *entry, reservations_kit_payload *payload) {
    payload->bytes = storage;
    for (uint32_t byte = 0; byte < RESERVATIONS_KIT_CAP; byte++) payload->bytes[byte] = 0;
    payload->length = entry->fixed_bytes;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].bounded) reservations_kit_set(payload, entry, index, entry->fields[index].low);
    }
}

evcat_validity reservations_kit_judge(const ev_entry *entry, const reservations_kit_payload *payload) {
    evcat_validity layout = evcat_layout(entry, payload->bytes, payload->length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload->bytes, payload->length);
}

static bool reserved_zero(const ev_entry *entry, const unsigned char *bytes) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint32_t total = scalar_bytes(field->scalar) * field->count;
        if (field->role != EV_RESERVED) continue;
        for (uint32_t byte = 0; byte < total; byte++) {
            if (bytes[field->offset + byte] != 0) return false;
        }
    }
    return true;
}

static bool in_range(const ev_entry *entry, const unsigned char *bytes) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        int64_t value;
        if (!field->bounded) continue;
        value = load_value(bytes, field);
        if (value < field->low || value > field->high) return false;
    }
    return true;
}

static bool tail_fits(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    if (entry->tail == EV_TAIL_NONE) return length == entry->fixed_bytes;
    if ((uint64_t)length > (uint64_t)entry->fixed_bytes + entry->tail_max_bytes) return false;
    return (uint64_t)length - entry->fixed_bytes == reservations_kit_tail_sum(entry, bytes);
}

bool reservations_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    if (length < entry->fixed_bytes) return false;
    return tail_fits(entry, bytes, length) && reserved_zero(entry, bytes) && in_range(entry, bytes);
}

const ev_entry *reservations_kit_own_entry(uint16_t index) {
    return index < reservations_catalog.entry_count ? reservations_catalog.entries[index] : NULL;
}

static bool outside_is_refused(const ev_entry *entry, uint16_t index, int64_t value) {
    reservations_kit_payload payload;
    reservations_kit_baseline(entry, &payload);
    reservations_kit_set(&payload, entry, index, value);
    return reservations_kit_judge(entry, &payload) != EVCAT_VALID;
}

static bool inside_is_valid(const ev_entry *entry, uint16_t index, int64_t value) {
    reservations_kit_payload payload;
    reservations_kit_baseline(entry, &payload);
    reservations_kit_set(&payload, entry, index, value);
    return reservations_kit_judge(entry, &payload) == EVCAT_VALID;
}

static int field_edges(const ev_entry *entry, uint16_t index) {
    const ev_field *field = &entry->fields[index];
    int failures = 0;
    if (!inside_is_valid(entry, index, field->low)) failures++;
    if (!inside_is_valid(entry, index, field->high)) failures++;
    if (field->low > reservations_kit_scalar_min(field->scalar) && !outside_is_refused(entry, index, field->low - 1)) {
        failures++;
    }
    if (field->high < reservations_kit_scalar_max(field->scalar) && !outside_is_refused(entry, index, field->high + 1)) {
        failures++;
    }
    return failures;
}

int reservations_kit_edges(const ev_entry *entry) {
    int failures = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].bounded) failures += field_edges(entry, index);
    }
    return failures;
}

uint16_t reservations_kit_index(const ev_entry *entry, const char *name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return index;
    }
    return EVCAT_NO_INDEX;
}

const ev_field *reservations_kit_field(const ev_entry *entry, const char *name) {
    uint16_t index = reservations_kit_index(entry, name);
    return index == EVCAT_NO_INDEX ? NULL : &entry->fields[index];
}

evcat_validity reservations_kit_with(const ev_entry *entry, const char *name, int64_t value) {
    reservations_kit_payload payload;
    uint16_t index = reservations_kit_index(entry, name);
    reservations_kit_baseline(entry, &payload);
    if (index == EVCAT_NO_INDEX) return EVCAT_SHORT;
    reservations_kit_set(&payload, entry, index, value);
    return reservations_kit_judge(entry, &payload);
}
