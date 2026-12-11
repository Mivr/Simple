#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { BUFFER_BYTES = 512, OWN_ENTRIES = 8 };

static const ev_entry *const entries[OWN_ENTRIES] = {&viva_started_entry, &viva_ended_entry, &viva_parse_next_entry,
                                                      &viva_pull_again_entry, &viva_unsure_entry, &viva_raise_refused_entry,
                                                      &viva_parse_slice_entry, &viva_config_set_entry};

static unsigned char buffer[BUFFER_BYTES];

static bool zeroes(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++)
        if (cursor[index] != 0) return false;
    return true;
}

static bool model_started(uint32_t length) {
    viva_started started;
    if (length != sizeof started) return false;
    memcpy(&started, buffer, sizeof started);
    return started.operation >= 1 && started.operation <= 5 && started.reserved == 0;
}

static bool model_ended(uint32_t length) {
    viva_ended ended;
    if (length != sizeof ended) return false;
    memcpy(&ended, buffer, sizeof ended);
    return ended.operation >= 1 && ended.operation <= 5 && ended.note <= 3 && ended.outcome <= 10 &&
           ended.http_status <= 599 && ended.retry_after_s <= 3600;
}

static bool model_parse_next(uint32_t length) {
    viva_parse_next next;
    if (length != sizeof next) return false;
    memcpy(&next, buffer, sizeof next);
    return next.operation >= 1 && next.operation <= 4 && next.phase <= 7 && next.reserved == 0 && next.offset <= 1048576 &&
           next.rows <= 1048576;
}

static bool model_pull_again(uint32_t length) {
    viva_pull_again again;
    if (length != sizeof again) return false;
    memcpy(&again, buffer, sizeof again);
    return again.operation >= 1 && again.operation <= 4 && zeroes(again.reserved, sizeof again.reserved);
}

static bool model_unsure(uint32_t length) {
    viva_unsure unsure;
    if (length != sizeof unsure) return false;
    memcpy(&unsure, buffer, sizeof unsure);
    return unsure.operation >= 1 && unsure.operation <= 5 && unsure.reserved == 0;
}

static bool model_raise_refused(uint32_t length) {
    viva_raise_refused refused;
    if (length != sizeof refused) return false;
    memcpy(&refused, buffer, sizeof refused);
    return refused.kind == VIVA_NOTIFY_ADAPTER_FAILING && zeroes(refused.reserved, sizeof refused.reserved);
}

static bool model_parse_slice(uint32_t length) {
    viva_parse_slice slice;
    if (length != sizeof slice) return false;
    memcpy(&slice, buffer, sizeof slice);
    return slice.phase <= 7 && slice.offset <= 1048576 && slice.rows <= 1048576 &&
           zeroes(slice.reserved, sizeof slice.reserved);
}

static bool model_config_set(uint32_t length) {
    viva_config_set config;
    if (length != sizeof config) return false;
    memcpy(&config, buffer, sizeof config);
    return config.terminal_count <= 16 && config.start_set <= 1 && zeroes(config.reserved, sizeof config.reserved);
}

static bool model(size_t which, uint32_t length) {
    static bool (*const models[OWN_ENTRIES])(uint32_t) = {model_started, model_ended, model_parse_next,
                                                           model_pull_again, model_unsure, model_raise_refused,
                                                           model_parse_slice, model_config_set};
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

static void check_token_done(const uint8_t *data, size_t size) {
    viva_done_token done;
    uint8_t bytes[sizeof done] = {0};
    bool model;
    memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    memcpy(&done, bytes, sizeof done);
    model = done.expires_in_s >= 300 && done.expires_in_s <= 86400 && done.answer == VIVA_ANSWER_TOKEN &&
            done.error_code == 0 && done.flags == 0 && zeroes(done.reserved_gap, sizeof done.reserved_gap) &&
            zeroes(done.reserved, sizeof done.reserved);
    if (viva_done_token_valid(&done) != model) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3) return 0;
    check_token_done(data + 2, size - 2);
    run_one(data[0] % OWN_ENTRIES, data, size, (data[1] & 1u) != 0);
    return 0;
}
