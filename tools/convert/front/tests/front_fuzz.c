#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/front/notify/alerts/alerts.h"
#include "tools/convert/front/old/old_notify.h"
#include "tools/convert/front/tests/front_direct_kit.h"
#include "tools/convert/front/tests/front_fuzz_app.h"
#include "tools/convert/front/tests/front_kit.h"
#include "tools/convert/front/tests/front_model.h"

enum {
    CHUNK = 28,
    CHUNK_PAYLOAD = CHUNK - 4,
    PAYLOAD_AT = 4,
    MAX_RECORDS = 48,
    OPS = 12,
    RAW_OPS = 4,
    NOW = 1767200000,
    MICROS = 1000000,
    PART_BYTES = 52,
    KIND_COUNT = 12,
    LETTERS = 26,
    FULL_ONE_IN = 16
};

typedef struct chunk {
    uint8_t operation;
    uint8_t flags;
    uint8_t first;
    uint8_t second;
    const uint8_t *payload;
} chunk;

static const uint16_t STORED[RAW_OPS] = {OLD_NOTIFY_OPENED, OLD_NOTIFY_DONE, OLD_NOTIFY_NOTE_SET, OLD_NOTIFY_REJECTED};
static const uint16_t SIZES[RAW_OPS] = {72, 24, 72, 8};
static const uint16_t KINDS[KIND_COUNT] = {0x0601, 0x0602, 0x0603, 0x0C01, 0x0C02, 0x0D01, 0x0E01, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005};
static const uint16_t COMMANDS[3] = {OLD_NOTIFY_MARK_DONE, OLD_NOTIFY_PUT_NOTE, OLD_NOTIFY_RAISE};

static uint32_t current_corr;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds, const char *what) {
    if (holds) return;
    fputs(what, stderr);
    fputc('\n', stderr);
    abort();
}

static void store(uint8_t *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (uint8_t)(value >> (8u * index));
}

static uint32_t corr_of(const chunk *part) {
    return (part->flags & 1u) != 0 ? current_corr : 0;
}

static void put(uint16_t type, uint8_t version, uint32_t corr, const uint8_t *payload) {
    kit_old old = {type, version, corr, payload, CONVERT_OLD_PAYLOAD_BYTES};
    convert_front_kit_log_raw(&old);
    model_feed(type, version, corr, payload);
}

static void raw(const chunk *part) {
    uint8_t padded[CONVERT_OLD_PAYLOAD_BYTES];
    uint8_t which = (uint8_t)(part->operation % RAW_OPS);
    memcpy(padded, part->payload, sizeof padded);
    if ((part->flags & 2u) == 0) memset(padded + SIZES[which], 0, sizeof padded - SIZES[which]);
    put(STORED[which], (part->flags & 4u) != 0 ? 2 : 1, corr_of(part), padded);
}

static void letters(char *text, uint32_t count, const uint8_t *seed) {
    for (uint32_t index = 0; index < count; index++) text[index] = (char)('a' + seed[index % 16u] % LETTERS);
}

static void damage_opened(uint8_t *payload, uint8_t damage) {
    if (damage == 1) store(payload + 68, 0x0604u + damage, 2);
    if (damage == 2) payload[70] = 1;
    if (damage == 3) payload[60] = 'z';
    if (damage == 4) payload[34] = 0x07;
    if (damage == 5) memset(payload + 16, 0, 16);
    if (damage == 6) payload[33] = 0xC3;
    if (damage == 7) payload[32] = 0;
    if (damage == 8) memcpy(payload + 32, "\xD0\x9C\xD0\xB5\xD1\x81", 6);
    if (damage == 9) payload[36] = 0x7F;
}

static void opened(const chunk *part) {
    uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    uint16_t kind = KINDS[part->first % KIND_COUNT];
    uint32_t length = 3u + part->payload[0] % (OLD_NOTIFY_TITLE_BYTES - 2u);
    store(payload, part->payload[2] % 4u == 0 ? (uint64_t)part->payload[3] << 40 : (uint64_t)NOW + part->payload[2], 8);
    store(payload + 8, (uint64_t)part->payload[4] * 100u, 8);
    store(payload + 16, part->second, 4);
    store(payload + 20, (uint64_t)part->payload[5] + 1u, 4);
    letters((char *)payload + 32, length, part->payload + 6);
    store(payload + 64, part->payload[1] == 0 ? 0xFFFFFFFFu : 20000u + part->payload[1], 4);
    store(payload + 68, kind, 2);
    damage_opened(payload, part->payload[7] % 32u);
    put(OLD_NOTIFY_OPENED, 1, corr_of(part), payload);
}

static void put_part(uint32_t corr, uint32_t notification, const uint8_t *text, const uint8_t *shape) {
    uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    store(payload, notification + (shape[3] == 1 ? 1u : 0u), 4);
    payload[16] = shape[3] == 2 ? 2 : OLD_NOTIFY_NOTE_FIELD;
    payload[17] = shape[0];
    payload[18] = (uint8_t)(shape[1] + (shape[3] == 3 ? 1u : 0u));
    payload[19] = shape[2];
    memcpy(payload + 20, text, shape[2]);
    if (shape[3] == 4) payload[9] = 1;
    if (shape[3] == 5 && shape[2] < PART_BYTES) payload[20 + shape[2]] = 'q';
    put(OLD_NOTIFY_NOTE_SET, 1, corr, payload);
}

static uint8_t part_length(const chunk *part, uint32_t index, uint32_t count, uint32_t left) {
    uint32_t size = left < PART_BYTES ? left : PART_BYTES;
    if (index + 1u == count && count > 1 && size > 1 && part->payload[10] % 8u == 0) return (uint8_t)(size - 1u);
    return (uint8_t)size;
}

static void note_parts(const chunk *part, uint32_t notification, uint32_t length) {
    char text[OLD_NOTIFY_NOTE_MAX];
    bool overshoot = length < PART_BYTES && part->payload[10] % 8u == 1;
    uint32_t count = overshoot ? 2u : (length + PART_BYTES - 1u) / PART_BYTES;
    uint32_t sent = overshoot ? 1u : count - ((part->flags & 8u) != 0 ? 1u : 0u);
    letters(text, OLD_NOTIFY_NOTE_MAX, part->payload);
    for (uint32_t index = 0; index < sent; index++) {
        uint32_t shifted = (part->flags & 16u) != 0 && count > 1 ? (index + 1u) % count : index;
        uint32_t start = shifted * PART_BYTES;
        uint32_t left = overshoot ? PART_BYTES : length - start;
        uint8_t shape[4] = {(uint8_t)shifted, (uint8_t)count, part_length(part, index, count, left), 0};
        shape[3] = index == 0 ? (uint8_t)(part->payload[9] % 24u) : 0;
        put_part(corr_of(part), notification, (const uint8_t *)text + start, shape);
    }
}

static void done(const chunk *part) {
    uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    uint32_t notification = 1u + part->first % 5u;
    uint32_t length = part->payload[0] % 6u * 33u % (OLD_NOTIFY_NOTE_MAX + 1u);
    store(payload, notification, 4);
    store(payload + 4, part->payload[3] % 3u, 4);
    store(payload + 8, (uint64_t)NOW + part->payload[1] * 1000u, 8);
    if (part->payload[7] % 16u == 0) length = OLD_NOTIFY_NOTE_MAX + 1u + part->payload[8] % 3u;
    if (part->payload[7] % 16u == 1) payload[20] = 1;
    store(payload + 16, length, 2);
    put(OLD_NOTIFY_DONE, 1, corr_of(part), payload);
    if (length > 0 && length <= OLD_NOTIFY_NOTE_MAX && (part->flags & 2u) != 0) note_parts(part, notification, length);
}

static void rejected(const chunk *part) {
    uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    store(payload, part->first % 4u, 4);
    store(payload + 4, COMMANDS[part->second % 3u], 2);
    payload[6] = part->payload[0] % 10u;
    if (part->payload[7] % 8u == 0) payload[7] = 1;
    put(OLD_NOTIFY_REJECTED, 1, corr_of(part), payload);
}

static void stray_part(const chunk *part) {
    uint8_t shape[4] = {part->payload[0] % 2u, 2, (uint8_t)(1u + part->payload[1] % PART_BYTES), 0};
    uint8_t text[PART_BYTES];
    letters((char *)text, PART_BYTES, part->payload);
    put_part(corr_of(part), 1u + part->first % 5u, text, shape);
}

static void structured(const chunk *part) {
    uint8_t which = (uint8_t)(part->operation - RAW_OPS);
    if (which == 0 || which == 4) opened(part);
    if (which == 1 || which == 5) done(part);
    if (which == 2) rejected(part);
    if (which == 3) stray_part(part);
    if (which == 6) {
        current_corr = convert_front_kit_log_called(part->first, (int64_t)NOW + part->second);
        model_call(current_corr);
    }
    if (which == 7) done(part);
}

static void build(const uint8_t *data, size_t size) {
    size_t count = size / CHUNK < MAX_RECORDS ? size / CHUNK : MAX_RECORDS;
    current_corr = 0;
    convert_front_model_reset();
    if (size > 1 && data[0] % 4u == 0) {
        convert_front_kit_front.pool_used = ALERTS_NOTE_POOL - data[1] % 200u;
        model_preset_pool(convert_front_kit_front.pool_used);
    }
    for (size_t index = 0; index < count; index++) {
        const uint8_t *bytes = data + index * CHUNK;
        uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES];
        chunk part = {(uint8_t)(bytes[0] % OPS), bytes[1], bytes[2], bytes[3], payload};
        for (size_t offset = 0; offset < sizeof payload; offset++) payload[offset] = bytes[PAYLOAD_AT + offset % CHUNK_PAYLOAD];
        if (part.operation < RAW_OPS && (part.flags & 32u) != 0) {
            raw(&part);
        } else {
            part.operation = (uint8_t)(RAW_OPS + (part.operation + part.flags / 64u) % (OPS - RAW_OPS));
            structured(&part);
        }
    }
    model_finish();
}

static void same_event(const kit_record *record, const model_event *event) {
    require(record->head.kind == event->kind && record->bytes == event->bytes, "kind or size differs");
    require(memcmp(record->copy, event->payload, event->bytes) == 0, "payload differs");
    if (event->timed) require(record->head.time_us == event->when * MICROS, "time differs");
}

static void check_events(void) {
    uint32_t next = 0;
    for (int index = 0; index < KIT_RECORDS; index++) {
        const kit_record *record = &convert_front_kit_records[index];
        if (record->type != RAWFILE_EVENT || record->system != 1u || record->head.kind == NOTIFY_IMPORTED_CALL) continue;
        require(next < convert_front_model_count(), "more events than the model expects");
        same_event(record, model_event_at(next));
        next++;
    }
    require(next == convert_front_model_count(), "fewer events than the model expects");
}

static const char *class_of(convert_rc result, const convert_report *report) {
    if (result == CONVERT_UNMAPPED) return "unmapped";
    if (result == CONVERT_RANGE) return "range";
    if (result == CONVERT_TIME) return "time";
    return report->field == NULL ? "" : report->field;
}

static bool expected(convert_rc result) {
    switch (result) {
    case CONVERT_OK:
    case CONVERT_MAPPING:
    case CONVERT_UNMAPPED:
    case CONVERT_RANGE:
    case CONVERT_TIME:
        return true;
    default:
        return false;
    }
}

static bool full_path(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return (hash >> 13) % FULL_ONE_IN == 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static convert_report report;
    static const kit_choice choice = {&front_fuzz_app, RAWFILE_MIN_GROUP_BYTES, RAWFILE_MIN_WINDOW_BYTES, 0};
    bool full = full_path(data, size);
    convert_rc result;
    convert_front_kit_use(&choice);
    require(convert_front_kit_reset(), "kit");
    build(data, size);
    result = full ? convert_front_kit_convert(&report) : convert_front_kit_direct_convert(&front_fuzz_app, &report);
    require(expected(result), "unexpected result");
    require((result == CONVERT_OK) == !model_faulty(), "result and model disagree");
    if (result != CONVERT_OK) {
        require(strcmp(class_of(result, &report), model_field()) == 0, "stop differs from the model's");
        return 0;
    }
    require((full ? convert_front_kit_read() : convert_front_kit_direct_read()) >= 0 && report.deliveries == 0, "file or deliveries");
    check_events();
    return 0;
}
