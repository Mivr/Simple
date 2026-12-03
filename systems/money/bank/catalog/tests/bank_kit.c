#include "systems/money/bank/catalog/tests/bank_kit.h"

#include <string.h>

#include "systems/money/bank/catalog/bank_catalog.h"

static unsigned char storage[BANK_KIT_CAP];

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

int64_t bank_kit_scalar_min(ev_scalar scalar) {
    uint32_t bits = scalar_bytes(scalar) * 8;
    if (!scalar_signed(scalar)) return 0;
    if (bits == 64) return INT64_MIN;
    return -(int64_t)((uint64_t)1 << (bits - 1));
}

int64_t bank_kit_scalar_max(ev_scalar scalar) {
    uint32_t bits = scalar_bytes(scalar) * 8;
    if (bits == 64) return INT64_MAX;
    return (int64_t)(((uint64_t)1 << (scalar_signed(scalar) ? bits - 1 : bits)) - 1);
}

static uint64_t load_unsigned(const unsigned char *bytes, uint32_t offset, uint32_t size) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < size; index++) value |= (uint64_t)bytes[offset + index] << (8 * index);
    return value;
}

static int64_t load_value(const unsigned char *bytes, const ev_field *field, uint32_t element) {
    uint32_t size = scalar_bytes(field->scalar);
    uint64_t raw = load_unsigned(bytes, field->offset + element * size, size);
    if (!scalar_signed(field->scalar)) return (int64_t)raw;
    if (size == 8) return raw > (uint64_t)INT64_MAX ? -(int64_t)(UINT64_MAX - raw) - 1 : (int64_t)raw;
    return raw >= ((uint64_t)1 << (size * 8 - 1)) ? (int64_t)raw - (int64_t)((uint64_t)1 << (size * 8)) : (int64_t)raw;
}

static void store_value(unsigned char *bytes, const ev_field *field, int64_t value) {
    uint32_t size = scalar_bytes(field->scalar);
    for (uint32_t element = 0; element < field->count; element++) {
        for (uint32_t byte = 0; byte < size; byte++) {
            bytes[field->offset + element * size + byte] = (unsigned char)(((uint64_t)value >> (8 * byte)) & 0xFF);
        }
    }
}

uint64_t bank_kit_tail_bytes(const ev_entry *entry, const unsigned char *bytes) {
    uint64_t sum = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint64_t value = load_unsigned(bytes, field->offset, scalar_bytes(field->scalar));
        if (field->role == EV_TAIL_PART) sum += value;
        if (field->role == EV_TAIL_COUNT) sum += value * entry->tail_record_bytes;
    }
    return sum;
}

static void baseline_record(const ev_entry *entry, unsigned char *record) {
    memset(record, 0, entry->tail_record_bytes);
    for (uint16_t index = 0; index < entry->tail_field_count; index++) {
        if (entry->tail_fields[index].bounded) store_value(record, &entry->tail_fields[index], entry->tail_fields[index].low);
    }
}

static void fill_records(const ev_entry *entry, bank_kit_payload *payload) {
    uint64_t tail = bank_kit_tail_bytes(entry, payload->bytes);
    payload->length = entry->fixed_bytes + (uint32_t)tail;
    if (entry->tail != EV_TAIL_RECORDS || entry->fixed_bytes + tail > BANK_KIT_CAP) return;
    for (uint64_t offset = 0; offset < tail; offset += entry->tail_record_bytes) {
        baseline_record(entry, payload->bytes + entry->fixed_bytes + offset);
    }
}

void bank_kit_set(bank_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value) {
    store_value(payload->bytes, &entry->fields[index], value);
    fill_records(entry, payload);
}

void bank_kit_set_records(bank_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value) {
    for (uint32_t offset = entry->fixed_bytes; offset < payload->length; offset += entry->tail_record_bytes) {
        store_value(payload->bytes + offset, &entry->tail_fields[index], value);
    }
}

void bank_kit_baseline(const ev_entry *entry, bank_kit_payload *payload) {
    payload->bytes = storage;
    memset(storage, 0, sizeof storage);
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].bounded) store_value(storage, &entry->fields[index], entry->fields[index].low);
    }
    fill_records(entry, payload);
}

evcat_validity bank_kit_judge(const ev_entry *entry, const bank_kit_payload *payload) {
    evcat_validity layout = evcat_layout(entry, payload->bytes, payload->length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload->bytes, payload->length);
}

static bool part_holds(const ev_field *fields, uint16_t count, const unsigned char *bytes) {
    for (uint16_t index = 0; index < count; index++) {
        const ev_field *field = &fields[index];
        for (uint32_t element = 0; element < field->count; element++) {
            int64_t value = load_value(bytes, field, element);
            if (field->role == EV_RESERVED && value != 0) return false;
            if (field->bounded && (value < field->low || value > field->high)) return false;
        }
    }
    return true;
}

static bool records_hold(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    for (uint32_t offset = entry->fixed_bytes; offset < length; offset += entry->tail_record_bytes) {
        if (!part_holds(entry->tail_fields, entry->tail_field_count, bytes + offset)) return false;
    }
    return true;
}

bool bank_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length) {
    if (length < entry->fixed_bytes || (uint64_t)length > (uint64_t)entry->fixed_bytes + entry->tail_max_bytes) {
        return false;
    }
    if ((uint64_t)length - entry->fixed_bytes != bank_kit_tail_bytes(entry, bytes)) return false;
    if (!part_holds(entry->fields, entry->field_count, bytes)) return false;
    return entry->tail != EV_TAIL_RECORDS || records_hold(entry, bytes, length);
}

const ev_entry *bank_kit_own_entry(uint16_t index) {
    return index < BANK_OWN_ENTRIES ? bank_catalog.entries[index] : NULL;
}

static void baseline_with_record(const ev_entry *entry, bank_kit_payload *payload) {
    bank_kit_baseline(entry, payload);
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_COUNT && payload->length == entry->fixed_bytes) {
            bank_kit_set(payload, entry, index, 1);
        }
    }
}

static bool judged_valid(const ev_entry *entry, uint16_t index, int64_t value, bool in_records) {
    bank_kit_payload payload;
    if (in_records) baseline_with_record(entry, &payload);
    else bank_kit_baseline(entry, &payload);
    if (in_records) bank_kit_set_records(&payload, entry, index, value);
    else bank_kit_set(&payload, entry, index, value);
    return bank_kit_judge(entry, &payload) == EVCAT_VALID;
}

static int field_edges(const ev_entry *entry, const ev_field *field, uint16_t index, bool in_records) {
    int failures = 0;
    if (!judged_valid(entry, index, field->low, in_records)) failures++;
    if (!judged_valid(entry, index, field->high, in_records)) failures++;
    if (field->low > bank_kit_scalar_min(field->scalar) && judged_valid(entry, index, field->low - 1, in_records)) {
        failures++;
    }
    if (field->high < bank_kit_scalar_max(field->scalar) && judged_valid(entry, index, field->high + 1, in_records)) {
        failures++;
    }
    return failures;
}

int bank_kit_edges(const ev_entry *entry) {
    int failures = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->bounded) failures += field_edges(entry, field, index, false);
    }
    return failures;
}

int bank_kit_record_edges(const ev_entry *entry) {
    int failures = 0;
    for (uint16_t index = 0; index < entry->tail_field_count; index++) {
        const ev_field *field = &entry->tail_fields[index];
        if (field->bounded) failures += field_edges(entry, field, index, true);
    }
    return failures;
}

uint16_t bank_kit_index(const ev_field *fields, uint16_t count, const char *name) {
    for (uint16_t index = 0; index < count; index++) {
        if (strcmp(fields[index].name, name) == 0) return index;
    }
    return EVCAT_NO_INDEX;
}

const ev_field *bank_kit_field(const ev_entry *entry, const char *name) {
    uint16_t index = bank_kit_index(entry->fields, entry->field_count, name);
    return index == EVCAT_NO_INDEX ? NULL : &entry->fields[index];
}

evcat_validity bank_kit_with(const ev_entry *entry, const char *name, int64_t value) {
    bank_kit_payload payload;
    uint16_t index = bank_kit_index(entry->fields, entry->field_count, name);
    bank_kit_baseline(entry, &payload);
    if (index == EVCAT_NO_INDEX) return EVCAT_SHORT;
    bank_kit_set(&payload, entry, index, value);
    return bank_kit_judge(entry, &payload);
}

evcat_validity bank_kit_with_records(const ev_entry *entry, const char *name, int64_t value) {
    bank_kit_payload payload;
    uint16_t index = bank_kit_index(entry->tail_fields, entry->tail_field_count, name);
    baseline_with_record(entry, &payload);
    if (index == EVCAT_NO_INDEX) return EVCAT_SHORT;
    bank_kit_set_records(&payload, entry, index, value);
    return bank_kit_judge(entry, &payload);
}
