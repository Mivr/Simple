#include "lib/rt/evcat/tests/kit.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static kit_entry entry_slots[KIT_SLOTS];
static kit_catalog catalog_slots[KIT_SLOTS];

kit_entry *kit_entry_copy(uint32_t slot, const ev_entry *source) {
    kit_entry *copy = &entry_slots[slot % KIT_SLOTS];
    memset(copy, 0, sizeof *copy);
    copy->entry = *source;
    if (source->field_count > 0) memcpy(copy->fields, source->fields, source->field_count * sizeof(ev_field));
    if (source->tail_field_count > 0) {
        memcpy(copy->tail_fields, source->tail_fields, source->tail_field_count * sizeof(ev_field));
    }
    copy->entry.fields = copy->fields;
    copy->entry.tail_fields = copy->tail_fields;
    return copy;
}

kit_catalog *kit_catalog_copy(uint32_t slot, const ev_catalog *source) {
    kit_catalog *copy = &catalog_slots[slot % KIT_SLOTS];
    memset(copy, 0, sizeof *copy);
    copy->catalog = *source;
    memcpy(copy->entries, source->entries, source->entry_count * sizeof(const ev_entry *));
    if (source->library_count > 0) {
        memcpy(copy->libraries, source->libraries, source->library_count * sizeof(const ev_catalog *));
    }
    copy->catalog.entries = copy->entries;
    copy->catalog.libraries = copy->libraries;
    return copy;
}

kit_catalog *kit_catalog_of(const char *name, uint16_t scope, const ev_entry *entry) {
    kit_catalog *copy = &catalog_slots[0];
    memset(copy, 0, sizeof *copy);
    copy->entries[0] = entry;
    copy->catalog.name = name;
    copy->catalog.scope = scope;
    copy->catalog.entries = copy->entries;
    copy->catalog.entry_count = 1;
    copy->catalog.libraries = copy->libraries;
    return copy;
}

static const ev_field wrap_parts_fields[] = {
    {.name = "first_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = 0, .count = 1},
    {.name = "second_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = 4, .count = 1},
};

static const ev_entry wrap_parts = {
    .name = "wrap.parts", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = wrap_parts_fields,
    .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = 64};

static const ev_field wrap_records_fields[] = {
    {.name = "count", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = 0, .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 4, .count = 1},
};

static const ev_field wrap_record_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = 0, .count = 1},
    {.name = "reserved", .scalar = EV_U64, .role = EV_RESERVED, .offset = 8, .count = 1},
};

static const ev_entry wrap_records = {
    .name = "wrap.records", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8,
    .fields = wrap_records_fields, .field_count = 2, .tail = EV_TAIL_RECORDS, .tail_max_bytes = 64,
    .tail_record_bytes = 16, .tail_fields = wrap_record_fields, .tail_field_count = 2};

static const ev_field wide_fields[] = {
    {.name = "big", .scalar = EV_U64, .offset = 0, .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "full", .scalar = EV_U32, .offset = 8, .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "small", .scalar = EV_I16, .offset = 12, .count = 1, .bounded = true, .low = -5, .high = 5},
    {.name = "grid", .scalar = EV_U8, .offset = 14, .count = 2, .bounded = true, .low = 1, .high = 3},
    {.name = "count", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = 16, .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 20, .count = 1},
};

static const ev_field wide_record_fields[] = {
    {.name = "level", .scalar = EV_I32, .offset = 0, .count = 1, .bounded = true, .low = -1, .high = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 4, .count = 1},
};

static const ev_entry wide = {
    .name = "wide.values", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 24, .fields = wide_fields,
    .field_count = 6, .tail = EV_TAIL_RECORDS, .tail_max_bytes = 32, .tail_record_bytes = 8,
    .tail_fields = wide_record_fields, .tail_field_count = 2};

const ev_entry *kit_wrap_parts_entry(void) {
    return &wrap_parts;
}

const ev_entry *kit_wrap_records_entry(void) {
    return &wrap_records;
}

const ev_entry *kit_wide_entry(void) {
    return &wide;
}

const uint8_t *evcat_kit_text(const char *text) {
    return (const uint8_t *)text;
}

size_t kit_len(const char *text) {
    return strlen(text);
}
