#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"
#include "tools/convert/venue/tests/venue_resv_kit.h"

enum {
    CHUNK = 76,
    PAYLOAD_AT = 4,
    MAX_RECORDS = 48,
    OPS = 32,
    RAW_OPS = 25,
    SEEDS = 4,
    LETTERS = 26,
    FUZZ_WINDOW_BYTES = 262144,
    NOW_STEP = 1000
};

typedef struct {
    uint8_t operation;
    uint8_t flags;
    uint8_t first;
    uint8_t second;
    const uint8_t *payload;
} chunk;

static const uint16_t STORED[RAW_OPS] = {
    OLD_CAL_EVENT_SET,      OLD_CAL_EVENT_NAMED,   OLD_CAL_EVENT_SLUGGED,    OLD_CAL_BRAND_SET,
    OLD_CAL_EVENT_REMOVED,  OLD_CAL_REJECTED,      OLD_CAL_EVENT_SERIES_SET, OLD_CAL_SERIES_SET,
    OLD_CAL_SERIES_REMOVED, OLD_PEOPLE_ADDED,      OLD_PEOPLE_NAMED,         OLD_PEOPLE_EMAIL_SET,
    OLD_PEOPLE_REMOVED,     OLD_PEOPLE_REJECTED,   OLD_RESV_SET,             OLD_RESV_CANCELLED_AT,
    OLD_RESV_TEXT_SET,      OLD_RESV_REMOVED,      OLD_RESV_CHANGED_OUTSIDE, OLD_RESV_REQUESTED,
    OLD_RESV_REQUEST_TEXT_SET, OLD_RESV_APPLIED,   OLD_RESV_FAILED,          OLD_RESV_CHANGE_FORGOTTEN,
    OLD_RESV_REJECTED,
};

static uint32_t current_corr;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t corr_of(const chunk *part) {
    return (part->flags & 1u) != 0 ? current_corr : 0;
}

static void raw(const chunk *part) {
    kit_old old = {STORED[part->operation], 1, corr_of(part), part->payload, CONVERT_OLD_PAYLOAD_BYTES};
    if ((part->flags & 2u) != 0) old.version = 2;
    kit_log_raw(&old);
}

static void text_part(const chunk *part, uint16_t type, const uint8_t *owner) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    memcpy(made.owner, owner, sizeof made.owner);
    made.field = (uint8_t)(1u + part->second % 5u);
    made.n_parts = (uint8_t)(1u + part->payload[1] % 4u);
    made.part = (uint8_t)(part->payload[0] % made.n_parts);
    made.len = (uint8_t)(1u + part->payload[2] % TEXTPARTS_PART_BYTES);
    for (uint8_t index = 0; index < made.len; index++) {
        made.text[index] = (char)('a' + part->payload[3u + index % 60u] % LETTERS);
    }
    kit_log(type, corr_of(part), &made, sizeof made);
}

static void person(const chunk *part) {
    static const uint16_t types[3] = {OLD_PEOPLE_ADDED, OLD_PEOPLE_EMAIL_SET, OLD_PEOPLE_NAMED};
    old_people_text_t old;
    memset(&old, 0, sizeof old);
    old.person = 1u + part->first % SEEDS;
    for (uint8_t index = 0; index < part->payload[0] % (OLD_PEOPLE_TEXT_BYTES + 1); index++) {
        old.text[index] = (char)('a' + part->payload[1u + index] % LETTERS);
    }
    kit_log(types[part->second % 3u], corr_of(part), &old, sizeof old);
}

static void structured(const chunk *part) {
    uint8_t owner[16];
    uint8_t seed = (uint8_t)(part->first % SEEDS);
    if (part->operation == RAW_OPS) current_corr = kit_log_called(part->first, (int64_t)(int8_t)part->second * NOW_STEP);
    if (part->operation == RAW_OPS + 1) resv_kit_set(seed, (uint8_t)(part->second & 31u));
    if (part->operation == RAW_OPS + 3) resv_kit_requested(corr_of(part), seed, (uint8_t)(part->second & 31u));
    if (part->operation == RAW_OPS + 5) person(part);
    resv_kit_owner(owner, seed);
    if (part->operation == RAW_OPS + 2) text_part(part, OLD_RESV_TEXT_SET, owner);
    resv_kit_change_owner(owner, RESV_KIT_CHANGE);
    if (part->operation == RAW_OPS + 4) text_part(part, OLD_RESV_REQUEST_TEXT_SET, owner);
}

static void build(const uint8_t *data, size_t size) {
    size_t count = size / CHUNK < MAX_RECORDS ? size / CHUNK : MAX_RECORDS;
    current_corr = 0;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *bytes = data + index * CHUNK;
        chunk part = {(uint8_t)(bytes[0] % OPS), bytes[1], bytes[2], bytes[3], bytes + PAYLOAD_AT};
        if (part.operation < RAW_OPS) {
            raw(&part);
        } else {
            structured(&part);
        }
    }
}

static bool expected(convert_rc result) {
    switch (result) {
    case CONVERT_OK:
    case CONVERT_MAPPING:
    case CONVERT_UNMAPPED:
    case CONVERT_RANGE:
    case CONVERT_LAYOUT:
    case CONVERT_TIME:
        return true;
    default:
        return false;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    convert_report report;
    convert_rc result;
    kit_use(&venue_fuzz_app, RAWFILE_MIN_GROUP_BYTES, FUZZ_WINDOW_BYTES);
    require(kit_reset());
    build(data, size);
    result = kit_convert(&report);
    require(expected(result));
    if (result == CONVERT_OK) require(kit_read() > 0 && report.deliveries == 0);
    return 0;
}
