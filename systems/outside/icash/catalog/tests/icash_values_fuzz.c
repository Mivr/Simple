#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/outside/icash/catalog/icash_catalog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { BUFFER_BYTES = 512, OWN_ENTRIES = 10 };

static const ev_entry *const entries[OWN_ENTRIES] = {&icash_started_entry, &icash_ended_entry, &icash_parse_next_entry,
                                                      &icash_pull_again_entry, &icash_unsure_entry,
                                                      &icash_listed_entry, &icash_queued_entry,
                                                      &icash_refusal_text_entry, &icash_parse_slice_entry,
                                                      &icash_tills_set_entry};

static unsigned char buffer[BUFFER_BYTES];

static bool zeroes(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++)
        if (cursor[index] != 0) return false;
    return true;
}

static bool model_started(uint32_t length) {
    icash_started started;
    if (length != sizeof started) return false;
    memcpy(&started, buffer, sizeof started);
    return started.operation >= 1 && started.operation <= 10 && started.reserved == 0;
}

static bool model_ended(uint32_t length) {
    icash_ended ended;
    if (length != sizeof ended) return false;
    memcpy(&ended, buffer, sizeof ended);
    return ended.operation >= 1 && ended.operation <= 10 && ended.note <= 3 && ended.outcome <= 10 && ended.http_status <= 599 &&
           ended.retry_after_s <= 3600;
}

static bool model_parse_next(uint32_t length) {
    icash_parse_next next;
    if (length != sizeof next) return false;
    memcpy(&next, buffer, sizeof next);
    return next.operation >= 1 && next.operation <= 10 && next.phase <= 7 && next.reserved == 0 && next.offset <= 1048576 &&
           next.rows <= 1048576;
}

static bool model_pull_again(uint32_t length) {
    icash_pull_again again;
    if (length != sizeof again) return false;
    memcpy(&again, buffer, sizeof again);
    return again.operation >= 1 && again.operation <= 10 && zeroes(again.reserved, sizeof again.reserved);
}

static bool model_unsure(uint32_t length) {
    icash_unsure unsure;
    if (length != sizeof unsure) return false;
    memcpy(&unsure, buffer, sizeof unsure);
    return unsure.operation >= 6 && unsure.operation <= 10 && unsure.reserved == 0;
}

static bool model_listed(uint32_t length) {
    icash_listed listed;
    if (length != sizeof listed) return false;
    memcpy(&listed, buffer, sizeof listed);
    return listed.listing >= 1 && listed.listing <= 2 && listed.count <= 16 && listed.flags <= 3 && listed.reserved == 0;
}

static bool model_queued(uint32_t length) {
    icash_queued queued;
    if (length != sizeof queued) return false;
    memcpy(&queued, buffer, sizeof queued);
    return queued.listing >= 1 && queued.listing <= 2 && queued.count <= 16 && queued.overflow <= 1 &&
           queued.reserved == 0 && queued.reserved_tail == 0;
}

static bool model_refusal_text(uint32_t length) {
    return length == sizeof(icash_refusal_text);
}

static bool model_parse_slice(uint32_t length) {
    icash_parse_slice slice;
    if (length != sizeof slice) return false;
    memcpy(&slice, buffer, sizeof slice);
    return slice.phase <= 7 && slice.offset <= 1048576 && slice.rows <= 1048576 &&
           zeroes(slice.reserved, sizeof slice.reserved);
}

static bool model_tills_set(uint32_t length) {
    icash_tills_set tills;
    bool lengths = true;
    if (length != sizeof tills) return false;
    memcpy(&tills, buffer, sizeof tills);
    for (size_t index = 0; index < sizeof tills.tip_bytes; index++) lengths = lengths && tills.tip_bytes[index] <= 20;
    return lengths && tills.door_count <= 8 && tills.bar_count <= 8 && tills.cash_count <= 8 && tills.card_count <= 8 &&
           tills.tip_count <= 4 && zeroes(tills.reserved, sizeof tills.reserved);
}

static bool model(size_t which, uint32_t length) {
    static bool (*const models[OWN_ENTRIES])(uint32_t) = {model_started, model_ended, model_parse_next,
                                                           model_pull_again, model_unsure, model_listed,
                                                           model_queued, model_refusal_text, model_parse_slice,
                                                           model_tills_set};
    return models[which](length);
}

static int64_t pick(uint8_t selector, int64_t low, int64_t high, int64_t raw) {
    switch (selector % 6u) {
        case 0: return low - 1;
        case 1: return high + 1;
        case 2: return low;
        case 3: return high;
        default: return low + (int64_t)((uint64_t)raw % (uint64_t)(high - low + 1));
    }
}

static void put(const ev_field *field, int64_t value) {
    static const size_t widths[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};
    size_t width = widths[field->scalar];
    if (field->offset + width <= sizeof buffer) memcpy(buffer + field->offset, &value, width);
}

static void clear_reserved(const ev_field *field) {
    static const size_t widths[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};
    size_t bytes = widths[field->scalar] * field->count;
    if (field->offset + bytes <= sizeof buffer) memset(buffer + field->offset, 0, bytes);
}

static uint32_t shape(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t tail = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint8_t selector = data[index % size];
        int64_t value;
        if (field->role == EV_RESERVED) clear_reserved(field);
        if (!field->bounded) continue;
        value = pick(selector, field->low, field->high, (int64_t)selector * 977 + index);
        put(field, value);
        if (field->role == EV_TAIL_PART && value >= 0 && value <= field->high) tail += (uint32_t)value;
    }
    return entry->fixed_bytes + tail;
}

static void run_one(size_t which, const uint8_t *data, size_t size, bool shaped) {
    uint32_t length = (uint32_t)(size - 2 < BUFFER_BYTES ? size - 2 : BUFFER_BYTES);
    bool accepted;
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, data + 2, size - 2 < BUFFER_BYTES ? size - 2 : BUFFER_BYTES);
    if (shaped) length = shape(entries[which], data + 2, size - 2 > 0 ? size - 2 : 1);
    if (length > BUFFER_BYTES) length = BUFFER_BYTES;
    accepted = evcat_layout(entries[which], buffer, length) == EVCAT_VALID &&
               evcat_values(entries[which], buffer, length) == EVCAT_VALID;
    if (accepted != model(which, length)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3) return 0;
    run_one(data[0] % OWN_ENTRIES, data, size, (data[1] & 1u) != 0);
    return 0;
}
