#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/tests/invoices_kit.h"

enum { HEADER_BYTES = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t chosen_length(const ev_entry *entry, const uint8_t *data, const invoices_kit_payload *payload) {
    uint32_t wanted = (uint32_t)data[1] | ((uint32_t)data[2] << 8);
    uint64_t tail = invoices_kit_tail_bytes(entry, payload->bytes);
    if ((data[1] & 1) != 0 && tail < INVOICES_KIT_CAP - entry->fixed_bytes) return entry->fixed_bytes + (uint32_t)tail;
    return wanted % (INVOICES_KIT_CAP + 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    invoices_kit_payload payload;
    const ev_entry *entry;
    evcat_validity layout;
    bool accepted;
    if (size < HEADER_BYTES) return 0;
    entry = invoices_kit_own_entry(data[0] % INVOICES_OWN_ENTRIES);
    invoices_kit_baseline(entry, &payload);
    for (size_t byte = HEADER_BYTES; byte < size && byte - HEADER_BYTES < INVOICES_KIT_CAP; byte++) {
        payload.bytes[byte - HEADER_BYTES] = data[byte];
    }
    payload.length = chosen_length(entry, data, &payload);
    layout = evcat_layout(entry, payload.bytes, payload.length);
    accepted = layout == EVCAT_VALID && evcat_values(entry, payload.bytes, payload.length) == EVCAT_VALID;
    require(accepted == invoices_kit_model_valid(entry, payload.bytes, payload.length));
    return 0;
}
