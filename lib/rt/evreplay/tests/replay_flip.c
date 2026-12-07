#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_flip.h"

enum { MAX_RECORDS = 512, TIME_AT = 40, PAYLOAD_AT = 48, BODY_AT = 16, OPEN_HEAD_BYTES = 16 };
enum { SYSTEM_HEAD_BYTES = 64, POSITION_AT = 48, CATALOG_BYTES = 40, ROUTE_BYTES = 16, SINCE_AT = 8 };

typedef struct flip_record {
    rawfile_type type;
    uint64_t offset;
    uint32_t size;
    uint64_t cause;
    uint32_t len;
    bool alone;
} flip_record;

static unsigned char original[KIT_FILE_MAX];
static uint64_t original_size;
static flip_record records[MAX_RECORDS];
static uint32_t record_count;
static uint64_t last_group;
static evreplay_report report;

static void note_record(const rawfile_record *record) {
    flip_record *entry = &records[record_count];
    entry->type = record->type;
    entry->offset = record->offset;
    entry->size = record->size;
    entry->cause = record->head.cause;
    entry->len = record->head.len;
    entry->alone = true;
    if (record_count > 0 && record->head.cause != 0 && records[record_count - 1u].type == RAWFILE_EVENT) {
        records[record_count - 1u].alone = false;
    }
    if (record->type == RAWFILE_COMMIT && record->offset + record->size < original_size) {
        last_group = record->offset + record->size;
    }
    record_count++;
}

static bool prepare(void) {
    rawfile_record record;
    uint32_t index = 0;
    record_count = 0;
    last_group = RAWFILE_HEADER_BYTES;
    if (!kit_clean_file() || !kit_file_bytes(original, sizeof original, &original_size)) return false;
    while (record_count < MAX_RECORDS && kit_record_at(UINT64_MAX, index, &record, NULL)) {
        note_record(&record);
        index++;
    }
    return record_count > 0 && records[record_count - 1u].offset + RAWFILE_COMMIT_BYTES == original_size;
}

static const flip_record *record_of(uint64_t offset) {
    uint32_t index;
    for (index = 0; index < record_count; index++) {
        if (offset >= records[index].offset && offset < records[index].offset + records[index].size) {
            return &records[index];
        }
    }
    return NULL;
}

static evreplay_rc replay_now(void) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    return replay_kit_replay(&config, &report);
}

static bool torn_last_group(evreplay_rc result) {
    return result == EVREPLAY_SAME && report.torn_bytes == original_size - last_group;
}

static bool raw_verdict_holds(uint64_t offset, evreplay_rc result) {
    if (offset >= original_size - RAWFILE_COMMIT_BYTES) return torn_last_group(result);
    return result == EVREPLAY_CORRUPT;
}

static uint32_t loop_range(uint32_t part, uint64_t *first, uint64_t *end) {
    uint64_t span = (original_size + FLIP_PARTS - 1u) / FLIP_PARTS;
    *first = (uint64_t)part * span;
    *end = *first + span > original_size ? original_size : *first + span;
    return (uint32_t)(*end - *first);
}


static bool open_field_harmless(const unsigned char *body, uint32_t place) {
    uint32_t systems = (uint32_t)body[0] | ((uint32_t)body[1] << 8);
    uint32_t cursor = OPEN_HEAD_BYTES;
    uint32_t system;
    for (system = 0; system < systems; system++) {
        uint32_t catalogs = (uint32_t)body[cursor + 56] | ((uint32_t)body[cursor + 57] << 8);
        uint32_t outlets = (uint32_t)body[cursor + 58] | ((uint32_t)body[cursor + 59] << 8);
        uint32_t outlet_at = cursor + SYSTEM_HEAD_BYTES + catalogs * CATALOG_BYTES;
        if (place >= cursor + POSITION_AT && place < cursor + POSITION_AT + 8u) return true;
        if (place >= outlet_at && place < outlet_at + 2u * outlets) return true;
        cursor = outlet_at + (2u * outlets + 7u) / 8u * 8u;
    }
    return place >= cursor && (place - cursor) % ROUTE_BYTES >= SINCE_AT;
}

static bool input_field_harmless(const flip_record *record, uint32_t place) {
    if (record->type != RAWFILE_EVENT || record->cause != 0) return false;
    if (place >= PAYLOAD_AT && place < PAYLOAD_AT + record->len) return true;
    return record->alone && place >= TIME_AT && place < PAYLOAD_AT;
}

static bool any_result_allowed(const flip_record *record, uint64_t offset) {
    uint32_t place = (uint32_t)(offset - record->offset);
    if (input_field_harmless(record, place)) return true;
    if (record->type != RAWFILE_OPEN || place < BODY_AT) return false;
    return open_field_harmless(original + record->offset + BODY_AT, place - BODY_AT);
}

static bool sealed_verdict_holds(uint64_t offset, evreplay_rc result) {
    const flip_record *record = record_of(offset);
    uint32_t place;
    if (record == NULL) return raw_verdict_holds(offset, result);
    place = (uint32_t)(offset - record->offset);
    if (place < 4) return result == EVREPLAY_SAME && report.torn_bytes == 0;
    if (record->type == RAWFILE_COMMIT) return result == EVREPLAY_CORRUPT || raw_verdict_holds(offset, result);
    if (any_result_allowed(record, offset)) return true;
    return result != EVREPLAY_SAME;
}

static void count_wrong(flip_tally *tally, uint64_t offset) {
    if (tally->wrong == 0) tally->first_wrong = offset;
    tally->wrong++;
}

flip_tally flip_raw_part(uint32_t part) {
    static const unsigned char masks[] = {0x01, 0x80};
    flip_tally tally = {0, UINT64_MAX, false};
    uint64_t first = 0;
    uint64_t end = 0;
    uint64_t offset;
    uint32_t mask;
    if (!prepare() || loop_range(part, &first, &end) == 0) return tally;
    tally.ready = true;
    for (offset = first; offset < end; offset++) {
        for (mask = 0; mask < sizeof masks; mask++) {
            bool changed = kit_file_replace(original, original_size) && kit_raw_change(offset, masks[mask]);
            if (!changed || !raw_verdict_holds(offset, replay_now())) count_wrong(&tally, offset);
        }
    }
    return tally;
}

flip_tally flip_sealed_part(uint32_t part) {
    flip_tally tally = {0, UINT64_MAX, false};
    uint64_t first = 0;
    uint64_t end = 0;
    uint64_t offset;
    if (!prepare() || loop_range(part, &first, &end) == 0) return tally;
    tally.ready = true;
    for (offset = first; offset < end; offset++) {
        bool changed = kit_file_replace(original, original_size) && kit_seal_change(offset, 0x41);
        if (!changed || !sealed_verdict_holds(offset, replay_now())) count_wrong(&tally, offset);
    }
    return tally;
}
