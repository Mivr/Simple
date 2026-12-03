#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/tests/staff_kit.h"

enum { HEADER_BYTES = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void small_counts(const ev_entry *entry, staff_kit_payload *payload, const uint8_t *data) {
    if ((data[1] & 2) == 0) return;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role != EV_TAIL_COUNT) continue;
        payload->bytes[entry->fields[index].offset] = (uint8_t)(data[2] % 14);
        payload->bytes[entry->fields[index].offset + 1] = 0;
    }
}

static uint32_t chosen_length(const ev_entry *entry, const uint8_t *data, const staff_kit_payload *payload) {
    uint32_t wanted = (uint32_t)data[1] | ((uint32_t)data[2] << 8);
    uint64_t tail = staff_kit_tail_total(entry, payload->bytes);
    if ((data[1] & 1) != 0 && tail < STAFF_KIT_CAP - entry->fixed_bytes) return entry->fixed_bytes + (uint32_t)tail;
    return wanted % (STAFF_KIT_CAP + 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    staff_kit_payload payload;
    const ev_entry *entry;
    evcat_validity layout;
    bool accepted;
    if (size < HEADER_BYTES) return 0;
    entry = staff_catalog.entries[data[0] % staff_catalog.entry_count];
    staff_kit_baseline(entry, &payload);
    for (size_t byte = HEADER_BYTES; byte < size && byte - HEADER_BYTES < STAFF_KIT_CAP; byte++) {
        payload.bytes[byte - HEADER_BYTES] = data[byte];
    }
    small_counts(entry, &payload, data);
    payload.length = chosen_length(entry, data, &payload);
    layout = evcat_layout(entry, payload.bytes, payload.length);
    accepted = layout == EVCAT_VALID && evcat_values(entry, payload.bytes, payload.length) == EVCAT_VALID;
    require(accepted == staff_kit_model_valid(entry, payload.bytes, payload.length));
    return 0;
}
