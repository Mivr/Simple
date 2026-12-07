#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

enum { PAYLOAD_CAP = 512, ENTRIES = 13, SEEDS = 6, SEED_BYTES = 64, HEADER_BYTES = 3 };

typedef struct payload_seed {
    uint8_t entry;
    uint8_t len;
    uint8_t bytes[SEED_BYTES];
} payload_seed;

static const payload_seed SEEDS_LIST[SEEDS] = {
    {10, 16, {0xFF, 0xFF, 0xFF, 0xFF, 9, 0, 0, 0}},
    {10, 16, {9, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF}},
    {11, 24, {0x01, 0, 0, 0x10}},
    {11, 8, {0, 0, 0, 0x10}},
    {9, 48, {[24] = 2, [32] = 7, [40] = 8}},
    {2, 29, {7, [8] = 3, [12] = 0xFE, 0xFF, 0xFF, 0xFF, 5}},
};

static unsigned char buffer[PAYLOAD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static const ev_entry *pick_entry(uint8_t choice) {
    const ev_entry *entries[ENTRIES] = {
        &ev_rt_step_refused_entry, &ev_rt_started_entry, &evcat_counts_add_entry,    &evcat_counts_added_entry,
        &evcat_counts_refused_entry,     &evcat_roll_present_entry,  &evcat_desk_ask_entry,      &evcat_desk_waiting_entry,
        &evcat_desk_answer_entry,        &probe_nested_entry,  kit_wrap_parts_entry(), kit_wrap_records_entry(),
        kit_wide_entry(),
    };
    return entries[choice % ENTRIES];
}

static uint64_t load(const unsigned char *payload, uint64_t offset, uint32_t size) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < size; index++) value |= (uint64_t)payload[offset + index] << (8 * index);
    return value;
}

static uint32_t size_of(ev_scalar scalar) {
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

static bool zero_reserved(const ev_field *fields, uint16_t count, const unsigned char *part) {
    for (uint16_t index = 0; index < count; index++) {
        uint64_t bytes = (uint64_t)size_of(fields[index].scalar) * fields[index].count;
        if (fields[index].role != EV_RESERVED) continue;
        for (uint64_t byte = 0; byte < bytes; byte++) {
            if (part[fields[index].offset + byte] != 0) return false;
        }
    }
    return true;
}

static uint64_t role_sum(const ev_entry *entry, const unsigned char *payload, ev_role role) {
    uint64_t sum = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->role == role) sum += load(payload, field->offset, size_of(field->scalar));
    }
    return sum;
}

static bool tail_fits(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    uint64_t tail = (uint64_t)len - entry->fixed_bytes;
    if (entry->tail == EV_TAIL_TEXT) return role_sum(entry, payload, EV_TAIL_PART) == tail;
    if (entry->tail == EV_TAIL_RECORDS) return role_sum(entry, payload, EV_TAIL_COUNT) * entry->tail_record_bytes == tail;
    return tail == 0;
}

static bool records_zero(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    if (entry->tail != EV_TAIL_RECORDS) return true;
    for (uint64_t record_start = entry->fixed_bytes; record_start + entry->tail_record_bytes <= len; record_start += entry->tail_record_bytes) {
        if (!zero_reserved(entry->tail_fields, entry->tail_field_count, payload + record_start)) return false;
    }
    return true;
}

static bool oracle(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    if (len < entry->fixed_bytes || len > evcat_payload_max(entry)) return false;
    if (!zero_reserved(entry->fields, entry->field_count, payload)) return false;
    return tail_fits(entry, payload, len) && records_zero(entry, payload, len);
}

static void check_payload(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    evcat_validity layout = evcat_layout(entry, payload, len);
    evcat_validity values = evcat_values(entry, payload, len);
    require(evcat_entry_check(entry, NULL) == EVCAT_OK);
    require((uint32_t)layout <= EVCAT_TAIL_MISMATCH && (uint32_t)values <= EVCAT_OUT_OF_RANGE);
    require((layout == EVCAT_VALID) == oracle(entry, payload, len));
    require((layout == EVCAT_SHORT) == (len < entry->fixed_bytes));
    require(values == EVCAT_VALID || values == EVCAT_OUT_OF_RANGE || values == EVCAT_SHORT);
    require((values == EVCAT_SHORT) == (len < entry->fixed_bytes));
}

static uint32_t seeded(const uint8_t *data, size_t size, const ev_entry **entry) {
    const payload_seed *seed = &SEEDS_LIST[data[0] % SEEDS];
    size_t position = data[2] % (seed->len + 1u);
    size_t insert = size - HEADER_BYTES;
    size_t len = seed->len;
    *entry = pick_entry(seed->entry);
    if (insert > PAYLOAD_CAP - position) insert = PAYLOAD_CAP - position;
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, seed->bytes, seed->len);
    memcpy(buffer + position, data + HEADER_BYTES, insert);
    if (position + insert > len) len = position + insert;
    memmove(buffer + PAYLOAD_CAP - len, buffer, len);
    return (uint32_t)len;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const ev_entry *entry = NULL;
    uint32_t len;
    if (size < HEADER_BYTES) return 0;
    if (data[1] % 2 == 0) {
        entry = pick_entry(data[0]);
        len = (uint32_t)(size - HEADER_BYTES < PAYLOAD_CAP ? size - HEADER_BYTES : PAYLOAD_CAP);
        memcpy(buffer + PAYLOAD_CAP - len, data + HEADER_BYTES, len);
    } else {
        len = seeded(data, size, &entry);
    }
    check_payload(entry, buffer + PAYLOAD_CAP - len, len);
    return 0;
}
