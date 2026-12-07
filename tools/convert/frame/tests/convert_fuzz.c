#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/convert/frame/tests/fixture_kit.h"

enum { MODES = 3, CHUNK = 6, KINDS_OF_RECORD = 8, BAD_VERSION = 6, AMOUNT_DIVISOR = 16, WHEN_STEP = 100000, HUGE_WHEN = 0x80 };

typedef struct build_state {
    uint32_t corr;
    bool out_of_range;
    bool resealed;
    bool damaged;
} build_state;

enum { DAMAGE_KINDS = 4, DAMAGE_FLIP = 0, DAMAGE_RESEAL = 2 };

static build_state built;
static unsigned char stored[KIT_LOG_MAX];
static unsigned char after[KIT_FILE_MAX];
static uint64_t stored_size;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void raw_log(const uint8_t *data, size_t size, bool headed) {
    uint64_t start = headed ? CONVERT_OLD_HEADER_BYTES : 0;
    size_t count = size < KIT_LOG_MAX - start ? size : (size_t)(KIT_LOG_MAX - start);
    if (count > 0) memcpy(kit_log_image() + start, data, count);
    kit_log_resize(start + count);
}

static uint16_t old_type_of(const uint8_t *chunk) {
    static const uint16_t types[KINDS_OF_RECORD] = {OLD_NOTE, OLD_STAMPED, OLD_HELD, OLD_POST, CONVERT_OLD_CALLED,
                                                    OLD_STRANGE, OLD_NOTE, 0};
    uint16_t type = types[chunk[0] % KINDS_OF_RECORD];
    return type != 0 ? type : (uint16_t)(chunk[1] | (chunk[2] << 8));
}

static void add_record(build_state *state, const uint8_t *chunk) {
    uint16_t type = old_type_of(chunk);
    int16_t raw = (int16_t)(uint16_t)(chunk[2] | (chunk[3] << 8));
    kit_old old = {type, OLD_FIXTURE_VERSION, (chunk[1] & 1u) != 0 ? state->corr : 0, {chunk[5], raw / AMOUNT_DIVISOR, 0, 0}};
    old.note.when = chunk[4] == HUGE_WHEN ? INT64_MAX : (int64_t)(int8_t)chunk[4] * WHEN_STEP;
    if (chunk[0] % KINDS_OF_RECORD == BAD_VERSION) old.version = OLD_FIXTURE_VERSION + 1u;
    if (chunk[0] % KINDS_OF_RECORD < 4u && (old.note.amount < AMOUNT_LOW || old.note.amount > AMOUNT_HIGH)) {
        state->out_of_range = true;
    }
    if (type == CONVERT_OLD_CALLED) {
        state->corr = (uint32_t)convert_frame_kit_log_called(chunk[5], old.note.when / WHEN_STEP);
        return;
    }
    kit_log_old(&old);
}

static void store_bytes(unsigned char *into, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) into[index] = (unsigned char)(value >> (8u * index));
}

static void reseal_last(build_state *state) {
    unsigned char *record = kit_log_image() + kit_log_size() - CONVERT_OLD_RECORD_BYTES;
    uint64_t seq = 0;
    if (kit_log_size() < CONVERT_OLD_HEADER_BYTES + CONVERT_OLD_RECORD_BYTES) return;
    for (uint32_t index = 0; index < 8u; index++) seq |= (uint64_t)record[8u + index] << (8u * index);
    store_bytes(record + 8, seq + 1u, 8);
    store_bytes(record + 96, rawfile_crc32c(record, 96), 4);
    store_bytes(record + 100, seq + 1u, 4);
    state->resealed = true;
}

static void damage(build_state *state, uint8_t value) {
    uint64_t size = kit_log_size();
    state->damaged = true;
    if (value % DAMAGE_KINDS == DAMAGE_RESEAL) {
        reseal_last(state);
        return;
    }
    if (value % DAMAGE_KINDS == DAMAGE_FLIP) {
        kit_log_image()[(value * 13u) % size] ^= (unsigned char)(value | 1u);
        return;
    }
    kit_log_resize(size - (value % CONVERT_OLD_RECORD_BYTES < size ? value % CONVERT_OLD_RECORD_BYTES : 0));
}

static void built_log(const uint8_t *data, size_t size) {
    size_t whole = size / CHUNK;
    for (size_t index = 0; index < whole; index++) add_record(&built, data + index * CHUNK);
    if (size % CHUNK != 0) damage(&built, data[size - 1u]);
}

static bool expected_failure(convert_rc result) {
    return result == CONVERT_OLD_CORRUPT || result == CONVERT_UNMAPPED || result == CONVERT_CALL ||
           result == CONVERT_RANGE || result == CONVERT_TIME || result == CONVERT_FULL;
}

static void check_old_unchanged(uint64_t steps) {
    uint64_t size = 0;
    require(simfs_steps(&kit_old_fs) == steps);
    require(kit_file(&kit_old_fs, kit_old_name(), after, &size));
    require(size == stored_size && memcmp(after, stored, (size_t)size) == 0);
}

static void check_outcome(convert_rc result, const convert_report *report) {
    static evreplay_report replayed;
    uint64_t read = CONVERT_OLD_HEADER_BYTES + report->old_records * CONVERT_OLD_RECORD_BYTES + report->old_torn_bytes;
    if (result != CONVERT_OLD_CORRUPT) require(read == stored_size && report->old_torn_bytes <= CONVERT_OLD_RECORD_BYTES);
    require(result == CONVERT_OK || expected_failure(result));
    require(kit_exists(&kit_new_fs, kit_out_name()) == (result == CONVERT_OK));
    if (built.resealed) require(result != CONVERT_OK);
    if (result != CONVERT_OK) return;
    require(built.damaged || !built.out_of_range);
    require(!kit_exists(&kit_new_fs, kit_name(report->temporary)));
    require(kit_replay(kit_out_name(), false, &replayed) == EVREPLAY_SAME);
    require(replayed.imported == report->events + report->deliveries);
    require(fixture_wall_state()->noted == fixture_book_state()->noted);
    require(report->deliveries == fixture_wall_state()->noted + fixture_wall_state()->figures);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static convert_report report;
    static convert_config config;
    uint64_t steps;
    convert_rc result;
    if (size == 0 || !convert_frame_kit_reset()) return 0;
    memset(&built, 0, sizeof built);
    kit_map.figures = (data[0] & 4u) != 0;
    if (data[0] % MODES == 0) raw_log(data + 1, size - 1u, false);
    if (data[0] % MODES == 1) raw_log(data + 1, size - 1u, true);
    if (data[0] % MODES == 2) built_log(data + 1, size - 1u);
    require(kit_log_store());
    stored_size = kit_log_size();
    memcpy(stored, kit_log_image(), (size_t)stored_size);
    steps = simfs_steps(&kit_old_fs);
    config = convert_frame_kit_config();
    result = kit_convert_with(&config, &report);
    check_old_unchanged(steps);
    check_outcome(result, &report);
    return 0;
}
