#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simrng/simrng.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum {
    OLD_FILES = 8,
    OLD_DATA_BYTES = 524288,
    NEW_FILES = 32,
    NEW_DATA_BYTES = 8388608,
    STORAGE_SLACK = 65536,
    MEMORY_BYTES = 1048576,
    KINDS = 32,
    REFS = 64,
    INSTANCES = 8,
    SCRATCH_BYTES = 64,
    RNG_SEED = 11,
    HEADER_CRC_AT = 28
};

convert kit_frame;
fixture_map_state kit_map;
simfs_t kit_old_fs;
simfs_t kit_new_fs;

static _Alignas(16) unsigned char old_storage[OLD_DATA_BYTES + STORAGE_SLACK];
static _Alignas(16) unsigned char new_storage[NEW_DATA_BYTES + STORAGE_SLACK];
static _Alignas(16) unsigned char memory[MEMORY_BYTES];
static _Alignas(16) unsigned char scratch[SCRATCH_BYTES];
static _Alignas(16) unsigned char moved[KIT_FILE_MAX];
static unsigned char log_image[KIT_LOG_MAX];
static uint64_t log_size;
static uint64_t log_next_seq;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static simrng_t rng;
static convert_mapping mappings[1];

static const char OLD_NAME[] = "old.log";
static const char OUT_NAME[] = "events";

core_str_t kit_name(const char *text) {
    core_str_t name = {text, strlen(text)};
    return name;
}

core_str_t kit_old_name(void) {
    return kit_name(OLD_NAME);
}

core_str_t kit_out_name(void) {
    return kit_name(OUT_NAME);
}

bool convert_frame_kit_reset(void) {
    bool ready = simfs_init(&kit_old_fs, old_storage, sizeof old_storage, OLD_FILES, OLD_DATA_BYTES);
    ready = simfs_init(&kit_new_fs, new_storage, sizeof new_storage, NEW_FILES, NEW_DATA_BYTES) && ready;
    simrng_seed(&rng, RNG_SEED);
    memset(&kit_map, 0, sizeof kit_map);
    memset(fixture_book_state(), 0, sizeof(fixture_book));
    memset(fixture_wall_state(), 0, sizeof(fixture_wall));
    mappings[0] = fixture_mapping(&kit_map);
    kit_log_start(1);
    return ready;
}

static void store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

void kit_log_start(uint64_t first_seq) {
    memset(log_image, 0, sizeof log_image);
    memcpy(log_image, "DLOG1", 5);
    store(log_image + 8, 1, 4);
    store(log_image + 12, CONVERT_OLD_RECORD_BYTES, 4);
    store(log_image + 16, first_seq, 8);
    store(log_image + HEADER_CRC_AT, rawfile_crc32c(log_image, HEADER_CRC_AT), 4);
    log_size = CONVERT_OLD_HEADER_BYTES;
    log_next_seq = first_seq;
}

void convert_frame_kit_log_raw(const unsigned char *payload, uint16_t type, uint8_t version, uint32_t corr) {
    unsigned char *record = log_image + log_size;
    if (log_size + CONVERT_OLD_RECORD_BYTES > sizeof log_image) return;
    memset(record, 0, CONVERT_OLD_RECORD_BYTES);
    store(record, type, 2);
    record[2] = version;
    store(record + 4, corr, 4);
    store(record + 8, log_next_seq, 8);
    store(record + 16, log_next_seq * 7u, 8);
    memcpy(record + 24, payload, CONVERT_OLD_PAYLOAD_BYTES);
    store(record + 96, rawfile_crc32c(record, 96), 4);
    store(record + 100, log_next_seq, 4);
    log_size += CONVERT_OLD_RECORD_BYTES;
    log_next_seq++;
}

uint64_t convert_frame_kit_log_called(uint32_t person, int64_t now) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
    uint64_t seq = log_next_seq;
    memset(payload, 0, sizeof payload);
    store(payload, person, 4);
    store(payload + 4, 3, 2);
    store(payload + 6, 9, 2);
    store(payload + 8, (uint64_t)now, 8);
    convert_frame_kit_log_raw(payload, CONVERT_OLD_CALLED, CONVERT_OLD_CALLED_VERSION, (uint32_t)seq);
    return seq;
}

void kit_log_old(const kit_old *old) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
    memset(payload, 0, sizeof payload);
    memcpy(payload, &old->note, sizeof old->note);
    convert_frame_kit_log_raw(payload, old->type, old->version, old->corr);
}

void kit_log_note(uint16_t type, uint32_t corr, int32_t amount, int64_t when) {
    kit_old old = {type, OLD_FIXTURE_VERSION, corr, {log_next_seq + 100u, amount, 5, when}};
    kit_log_old(&old);
}

unsigned char *kit_log_image(void) {
    return log_image;
}

uint64_t kit_log_size(void) {
    return log_size;
}

void kit_log_resize(uint64_t size) {
    if (size <= sizeof log_image) log_size = size;
}

bool kit_log_store(void) {
    ports_kfs_t files = simfs_port(&kit_old_fs);
    return files.ops->replace(files.ctx, kit_old_name(), log_image, (size_t)log_size, 0600) == PORTS_KFS_OK;
}

ports_kfs_err_t kit_move(void *context, core_str_t source, core_str_t target) {
    ports_kfs_t files = simfs_port(context);
    size_t bytes = 0;
    ports_kfs_err_t err = files.ops->read_all(files.ctx, source, moved, sizeof moved, &bytes);
    if (err == PORTS_KFS_OK) err = files.ops->replace(files.ctx, target, moved, bytes, RAWFILE_FILE_MODE);
    if (err == PORTS_KFS_OK) err = files.ops->remove(files.ctx, source);
    return err;
}

convert_config convert_frame_kit_config(void) {
    convert_config config;
    memset(&config, 0, sizeof config);
    config.application = &fixture_app;
    config.old_files = simfs_port(&kit_old_fs);
    config.old_name = kit_old_name();
    config.files = simfs_port(&kit_new_fs);
    config.name = kit_out_name();
    config.mover = (convert_mover){kit_move, &kit_new_fs};
    config.random = simrng_port(&rng);
    config.mappings = mappings;
    config.mapping_count = 1;
    config.group_bytes = KIT_GROUP_BYTES;
    config.window_bytes = KIT_WINDOW_BYTES;
    config.tables = (evplan_tables){kinds, KINDS, refs, REFS, instances, INSTANCES};
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.memory = memory;
    config.memory_bytes = sizeof memory;
    return config;
}

convert_rc kit_convert_with(const convert_config *config, convert_report *report) {
    return convert_run(&kit_frame, config, report);
}

convert_rc convert_frame_kit_convert(convert_report *report) {
    convert_config config = convert_frame_kit_config();
    if (!kit_log_store()) return CONVERT_OLD_IO;
    return kit_convert_with(&config, report);
}
