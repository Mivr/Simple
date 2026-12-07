#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "tools/convert/money/tests/money_app.h"
#include "tools/convert/money/tests/money_kit.h"

enum {
    OLD_FILES = 4,
    OLD_DATA_BYTES = 1048576,
    NEW_FILES = 8,
    NEW_DATA_BYTES = 8388608,
    STORAGE_SLACK = 65536,
    MEMORY_BYTES = 18874368,
    MOVED_BYTES = 8388608,
    READ_BYTES = 4194304 + RAWFILE_COMMIT_BYTES + 8,
    RNG_SEED = 17
};

typedef struct read_state {
    int count;
    bool overflow;
} read_state;

money_convert convert_money_kit_money;
kit_record convert_money_kit_records[KIT_RECORDS];

static convert kit_frame;
static evreplay kit_replay;
static simfs_t old_fs;
static simfs_t new_fs;
static simrng_t rng;
static convert_mapping mappings[1];
static _Alignas(16) unsigned char old_storage[OLD_DATA_BYTES + STORAGE_SLACK];
static _Alignas(16) unsigned char new_storage[NEW_DATA_BYTES + STORAGE_SLACK];
static _Alignas(16) unsigned char memory[MEMORY_BYTES];
static _Alignas(16) unsigned char moved[MOVED_BYTES];
static _Alignas(16) unsigned char read_buffer[READ_BYTES];
static uint32_t chosen_group;
static const ev_application *chosen_application = &money_test_app;

static const char OLD_NAME[] = "old.log";
static const char OUT_NAME[] = "events";

void convert_money_kit_use(const ev_application *application) {
    chosen_application = application;
}

void convert_money_kit_use_group(uint32_t group_bytes) {
    chosen_group = group_bytes;
}

uint32_t convert_money_kit_group(void) {
    return chosen_group != 0 ? chosen_group : club_host.group_bytes;
}

static core_str_t name_of(const char *text) {
    core_str_t name = {text, strlen(text)};
    return name;
}

bool convert_money_kit_reset(void) {
    bool ready = simfs_init(&old_fs, old_storage, sizeof old_storage, OLD_FILES, OLD_DATA_BYTES);
    ready = simfs_init(&new_fs, new_storage, sizeof new_storage, NEW_FILES, NEW_DATA_BYTES) && ready;
    simrng_seed(&rng, RNG_SEED);
    chosen_group = 0;
    money_convert_reset(&convert_money_kit_money);
    mappings[0] = money_convert_mapping(&convert_money_kit_money);
    memset(convert_money_kit_records, 0, sizeof convert_money_kit_records);
    kit_log_reset();
    return ready;
}

static ports_kfs_err_t kit_move(void *context, core_str_t source, core_str_t target) {
    ports_kfs_t files = simfs_port(context);
    size_t bytes = 0;
    ports_kfs_err_t err = files.ops->read_all(files.ctx, source, moved, sizeof moved, &bytes);
    if (err == PORTS_KFS_OK) err = files.ops->replace(files.ctx, target, moved, bytes, RAWFILE_FILE_MODE);
    if (err == PORTS_KFS_OK) err = files.ops->remove(files.ctx, source);
    return err;
}

static convert_config config_of(void) {
    convert_config config;
    memset(&config, 0, sizeof config);
    config.application = chosen_application;
    config.old_files = simfs_port(&old_fs);
    config.old_name = name_of(OLD_NAME);
    config.files = simfs_port(&new_fs);
    config.name = name_of(OUT_NAME);
    config.mover = (convert_mover){kit_move, &new_fs};
    config.random = simrng_port(&rng);
    config.mappings = mappings;
    config.mapping_count = 1;
    config.group_bytes = convert_money_kit_group();
    config.window_bytes = club_host.window_bytes;
    config.tables = club_host.tables;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.memory = memory;
    config.memory_bytes = convert_memory_bytes(&config);
    return config;
}

convert_rc convert_money_kit_convert(convert_report *report) {
    convert_config config = config_of();
    ports_kfs_t files = simfs_port(&old_fs);
    uint64_t log_size = 0;
    const unsigned char *log_image = kit_log_bytes(&log_size);
    if (files.ops->replace(files.ctx, name_of(OLD_NAME), log_image, (size_t)log_size, 0600) != PORTS_KFS_OK) {
        return CONVERT_OLD_IO;
    }
    if (config.memory_bytes == 0 || config.memory_bytes > sizeof memory) return CONVERT_ARG;
    return convert_run(&kit_frame, &config, report);
}

static void copy_record(kit_record *into, const rawfile_record *record) {
    const unsigned char *bytes = record->payload != NULL ? record->payload : record->body;
    uint32_t count = record->payload != NULL ? record->head.len : record->body_bytes;
    memset(into, 0, sizeof *into);
    into->type = record->type;
    into->system = record->system;
    into->group = record->group;
    into->head = record->head;
    into->bytes = count;
    if (bytes != NULL) memcpy(into->copy, bytes, count < KIT_COPY_BYTES ? count : KIT_COPY_BYTES);
}

static bool visit_copy(void *context, const rawfile_record *record) {
    read_state *state = context;
    if (state->count >= KIT_RECORDS) {
        state->overflow = true;
        return true;
    }
    copy_record(&convert_money_kit_records[state->count], record);
    state->count++;
    return true;
}

int convert_money_kit_read(void) {
    rawfile_open_args args;
    rawfile_opened opened;
    rawfile file;
    read_state state = {0, false};
    rawfile_guard fresh = {false};
    memset(&args, 0, sizeof args);
    args.files = simfs_port(&new_fs);
    args.name = name_of(OUT_NAME);
    args.guard = &fresh;
    args.group_max = convert_money_kit_group();
    args.read_only = true;
    args.buffer = read_buffer;
    args.buffer_bytes = sizeof read_buffer;
    args.visit = visit_copy;
    args.context = &state;
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK || state.overflow) return -1;
    return state.count;
}

int convert_money_kit_find(uint16_t kind, int from) {
    for (int index = from < 0 ? 0 : from; index < KIT_RECORDS; index++) {
        const kit_record *record = &convert_money_kit_records[index];
        if (record->type == RAWFILE_EVENT && record->system == KIT_MONEY + 1u && record->head.kind == kind) return index;
    }
    return -1;
}

int convert_money_kit_count(uint16_t kind) {
    int count = 0;
    for (int index = convert_money_kit_find(kind, 0); index >= 0; index = convert_money_kit_find(kind, index + 1)) count++;
    return count;
}

const unsigned char *convert_money_kit_payload(uint16_t kind, int nth) {
    int index = convert_money_kit_find(kind, 0);
    for (int seen = 0; seen < nth && index >= 0; seen++) index = convert_money_kit_find(kind, index + 1);
    return index < 0 ? NULL : convert_money_kit_records[index].copy;
}

const void *convert_money_kit_state(const char *selector) {
    evreplay_config config;
    evreplay_report report;
    rawfile_guard fresh = {false};
    uint32_t bytes = 0;
    memset(&config, 0, sizeof config);
    config.application = chosen_application;
    config.files = simfs_port(&new_fs);
    config.file_name = name_of(OUT_NAME);
    config.guard = &fresh;
    config.tables = club_host.tables;
    config.memory = memory;
    config.memory_bytes = sizeof memory;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.group_bytes = convert_money_kit_group();
    config.window_bytes = club_host.window_bytes;
    config.fold_only = true;
    if (evreplay_run(&kit_replay, &config, &report) != EVREPLAY_SAME) return NULL;
    return evreplay_state(&kit_replay, KIT_MONEY, evreplay_selector(&kit_replay, KIT_MONEY, selector), &bytes);
}

static bool kit_converted(void) {
    convert_report report;
    return convert_money_kit_convert(&report) == CONVERT_OK;
}

int kit_one(uint16_t type, const void *payload, uint32_t bytes, uint16_t kind) {
    if (!convert_money_kit_reset()) return -1;
    convert_money_kit_log(type, 0, payload, bytes);
    if (!kit_converted() || convert_money_kit_read() <= 0) return -1;
    return convert_money_kit_find(kind, 0);
}
