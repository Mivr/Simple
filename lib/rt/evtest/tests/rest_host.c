#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/rest.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    HOST_FILES = 4,
    HOST_DATA_BYTES = 1024 * 1024,
    HOST_STORAGE_BYTES = HOST_DATA_BYTES + 64 * 1024,
    HOST_MEMORY_BYTES = 512 * 1024,
    HOST_KINDS = 64,
    HOST_REFS = 64,
    HOST_INSTANCES = 8,
    HOST_BLOCK_BYTES = 512,
    HOST_GROUP_STEPS = 8,
    HOST_REFUSAL_LIMIT = 8,
    HOST_RUNS_MOST = 64,
    HOST_RNG_SEED = 11,
    WALK_BYTES = 2 * RAWFILE_MAX_RECORD_BYTES + 4 * 65536
};

typedef struct host_walk {
    rest_record *records;
    uint32_t cap;
    uint32_t count;
    uint16_t system;
} host_walk;

evhost rest_host;

static simfs_t host_fs;
static _Alignas(16) unsigned char host_storage[HOST_STORAGE_BYTES];
static simclock_t host_clock;
static simrng_t host_rng;
static rawfile_guard host_guard;
static bool lock_held;
static evplan_kind host_kinds[HOST_KINDS];
static evplan_ref host_refs[HOST_REFS];
static evplan_instance host_instances[HOST_INSTANCES];
static _Alignas(8) unsigned char host_memory[HOST_MEMORY_BYTES];
static _Alignas(8) unsigned char host_scratch[REST_SCRATCH_BYTES];
static _Alignas(8) unsigned char walk_buffer[WALK_BYTES];
static const char FILE_NAME[] = "events";
static const char LOCK_KEY[] = "events.lock";

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_held) return PORTS_LOCK_E_HELD;
    lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    if (!lock_held) return PORTS_LOCK_E_NOT_HELD;
    lock_held = false;
    return PORTS_LOCK_OK;
}

static bool lock_is_held(void *context) {
    (void)context;
    return lock_held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_is_held};

static bool take_delivery(void *context, const evhost_delivery *delivery) {
    (void)context;
    (void)delivery;
    return true;
}

static core_str_t file_name(void) {
    return (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
}

void rest_host_reset(bool wall_known) {
    (void)simfs_init(&host_fs, host_storage, sizeof host_storage, HOST_FILES, HOST_DATA_BYTES);
    simclock_init(&host_clock, 1);
    if (wall_known) simclock_wall_set(&host_clock, REST_WALL_SECONDS, REST_WALL_MS);
    simrng_seed(&host_rng, HOST_RNG_SEED);
    host_guard.poisoned = false;
    lock_held = false;
    memset(&rest_host, 0, sizeof rest_host);
}

static void host_ports(evhost_config *config) {
    config->files = simfs_port(&host_fs);
    config->file_name = file_name();
    config->lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config->lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config->wall = simclock_wall_port(&host_clock);
    config->random = simrng_port(&host_rng);
    config->outlet = (evhost_outlet){.context = NULL, .deliver = take_delivery};
    config->guard = &host_guard;
}

static evhost_config host_config(const ev_application *application) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = application;
    host_ports(&config);
    config.tables = (evplan_tables){host_kinds, HOST_KINDS, host_refs, HOST_REFS, host_instances, HOST_INSTANCES};
    config.memory = (evhost_memory){.bytes = host_memory, .size = sizeof host_memory};
    config.scratch = host_scratch;
    config.scratch_bytes = sizeof host_scratch;
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = HOST_BLOCK_BYTES;
    config.group_steps = HOST_GROUP_STEPS;
    config.refusal_limit = HOST_REFUSAL_LIMIT;
    config.reserve_bytes = 2u * REST_STEP_BYTES * 8u;
    config.check_states = true;
    return config;
}

evhost_rc rest_host_open_application(const ev_application *application) {
    evhost_config config = host_config(application);
    return evhost_open(&rest_host, &config, NULL);
}

evhost_rc rest_host_open(uint32_t parts) {
    return rest_host_open_application(rest_application(parts));
}

void rest_host_close(void) {
    evhost_close(&rest_host);
}

evhost_rc rest_host_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&rest_host, &input);
}

evhost_rc rest_host_drain(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t runs = 0; runs < HOST_RUNS_MOST && result == EVHOST_OK; runs++) {
        result = evhost_run(&rest_host, NULL);
        simclock_advance(&host_clock, REST_TICK_MS);
    }
    return result;
}

static bool keep_record(void *context, const rawfile_record *record) {
    host_walk *walk = context;
    rest_record *kept;
    bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    if (!stepped || record->system != (uint32_t)walk->system + 1u) return true;
    if (walk->count >= walk->cap || record->head.len > REST_PAYLOAD_CAP) return false;
    kept = &walk->records[walk->count++];
    memset(kept, 0, sizeof *kept);
    kept->type = record->type;
    kept->head = record->head;
    if (record->head.len > 0) memcpy(kept->payload, record->payload, record->head.len);
    return true;
}

uint32_t rest_host_walk(uint16_t system, rest_record *records, uint32_t cap) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    host_walk walk = {.records = records, .cap = cap, .count = 0, .system = system};
    rawfile_open_args args = {.files = simfs_port(&host_fs), .name = file_name(), .guard = &guard,
                              .read_only = true, .buffer = walk_buffer, .buffer_bytes = sizeof walk_buffer,
                              .visit = keep_record, .context = &walk};
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return UINT32_MAX;
    rawfile_close(&file);
    return walk.count;
}

int64_t rest_wall_us(int64_t seconds, int64_t milliseconds) {
    return seconds * 1000000 + milliseconds * 1000;
}
