#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/ds/textparts/textparts.h"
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
    LOG_MAX = 1048576,
    RECORD_BYTES = 104,
    HEADER_BYTES = 32,
    HEADER_CRC_AT = 28,
    RNG_SEED = 17
};

typedef struct {
    int count;
    bool overflow;
} read_state;

money_convert kit_money;
kit_record kit_records[KIT_RECORDS];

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
static unsigned char log_image[LOG_MAX];
static uint64_t log_size;
static uint64_t log_next_seq;
static const ev_application *chosen_application = &money_test_app;

static const char OLD_NAME[] = "old.log";
static const char OUT_NAME[] = "events";

void kit_use(const ev_application *application) {
    chosen_application = application;
}

static core_str_t name_of(const char *text) {
    core_str_t name = {text, strlen(text)};
    return name;
}

static void store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static void log_start(void) {
    memset(log_image, 0, HEADER_BYTES);
    memcpy(log_image, "DLOG1", 5);
    store(log_image + 8, 1, 4);
    store(log_image + 12, RECORD_BYTES, 4);
    store(log_image + 16, 1, 8);
    store(log_image + HEADER_CRC_AT, rawfile_crc32c(log_image, HEADER_CRC_AT), 4);
    log_size = HEADER_BYTES;
    log_next_seq = 1;
}

const unsigned char *kit_log_bytes(uint64_t *size) {
    *size = log_size;
    return log_image;
}

bool kit_reset(void) {
    bool ready = simfs_init(&old_fs, old_storage, sizeof old_storage, OLD_FILES, OLD_DATA_BYTES);
    ready = simfs_init(&new_fs, new_storage, sizeof new_storage, NEW_FILES, NEW_DATA_BYTES) && ready;
    simrng_seed(&rng, RNG_SEED);
    money_convert_reset(&kit_money);
    mappings[0] = money_convert_mapping(&kit_money);
    memset(kit_records, 0, sizeof kit_records);
    log_start();
    return ready;
}

void kit_log_raw(const kit_old *old) {
    unsigned char *record = log_image + log_size;
    if (log_size + RECORD_BYTES > sizeof log_image || old->bytes > CONVERT_OLD_PAYLOAD_BYTES) return;
    memset(record, 0, RECORD_BYTES);
    store(record, old->type, 2);
    record[2] = old->version;
    store(record + 4, old->corr, 4);
    store(record + 8, log_next_seq, 8);
    store(record + 16, log_next_seq * 3u, 8);
    if (old->bytes > 0) memcpy(record + 24, old->payload, old->bytes);
    store(record + 96, rawfile_crc32c(record, 96), 4);
    store(record + 100, log_next_seq, 4);
    log_size += RECORD_BYTES;
    log_next_seq++;
}

void kit_log(uint16_t type, uint32_t corr, const void *payload, uint32_t bytes) {
    kit_old old = {type, KIT_VERSION, corr, payload, bytes};
    kit_log_raw(&old);
}

uint32_t kit_log_called(uint32_t person, int64_t now) {
    unsigned char payload[16];
    uint32_t corr = (uint32_t)log_next_seq;
    memset(payload, 0, sizeof payload);
    store(payload, person, 4);
    store(payload + 4, 2, 2);
    store(payload + 6, 1, 2);
    store(payload + 8, (uint64_t)now, 8);
    kit_log(CONVERT_OLD_CALLED, corr, payload, sizeof payload);
    return corr;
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
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.tables = club_host.tables;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.memory = memory;
    config.memory_bytes = convert_memory_bytes(&config);
    return config;
}

convert_rc kit_convert(convert_report *report) {
    convert_config config = config_of();
    ports_kfs_t files = simfs_port(&old_fs);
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
    copy_record(&kit_records[state->count], record);
    state->count++;
    return true;
}

int kit_read(void) {
    rawfile_open_args args;
    rawfile_opened opened;
    rawfile file;
    read_state state = {0, false};
    rawfile_guard fresh = {false};
    memset(&args, 0, sizeof args);
    args.files = simfs_port(&new_fs);
    args.name = name_of(OUT_NAME);
    args.guard = &fresh;
    args.group_max = club_host.group_bytes;
    args.read_only = true;
    args.buffer = read_buffer;
    args.buffer_bytes = sizeof read_buffer;
    args.visit = visit_copy;
    args.context = &state;
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK || state.overflow) return -1;
    return state.count;
}

int kit_find(uint16_t kind, int from) {
    for (int index = from < 0 ? 0 : from; index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type == RAWFILE_EVENT && record->system == KIT_MONEY + 1u && record->head.kind == kind) return index;
    }
    return -1;
}

int kit_count(uint16_t kind) {
    int count = 0;
    for (int index = kit_find(kind, 0); index >= 0; index = kit_find(kind, index + 1)) count++;
    return count;
}

const unsigned char *kit_payload(uint16_t kind, int nth) {
    int index = kit_find(kind, 0);
    for (int seen = 0; seen < nth && index >= 0; seen++) index = kit_find(kind, index + 1);
    return index < 0 ? NULL : kit_records[index].copy;
}

const void *kit_state(const char *selector) {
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
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.fold_only = true;
    if (evreplay_run(&kit_replay, &config, &report) != EVREPLAY_SAME) return NULL;
    return evreplay_state(&kit_replay, KIT_MONEY, evreplay_selector(&kit_replay, KIT_MONEY, selector), &bytes);
}

int kit_one(uint16_t type, const void *payload, uint32_t bytes, uint16_t kind) {
    convert_report report;
    if (!kit_reset()) return -1;
    kit_log(type, 0, payload, bytes);
    if (kit_convert(&report) != CONVERT_OK || kit_read() <= 0) return -1;
    return kit_find(kind, 0);
}

uint32_t kit_log_text(const kit_text *text) {
    core_str_t whole = {text->text, strlen(text->text)};
    uint32_t count = (uint32_t)textparts_count(whole);
    uint32_t logged = 0;
    for (uint32_t index = 0; index < count && index < text->parts; index++) {
        textparts_part_t part;
        if (!textparts_make(whole, index, &part)) return logged;
        store(part.owner, text->owner, 4);
        part.field = text->field;
        kit_log(text->type, text->corr, &part, sizeof part);
        logged++;
    }
    return logged;
}
