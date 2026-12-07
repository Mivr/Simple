#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum {
    READ_BUFFER_BYTES = KIT_GROUP_BYTES + RAWFILE_COMMIT_BYTES + 8,
    ROOM_BYTES = 524288,
    KINDS = 32,
    REFS = 64,
    INSTANCES = 8,
    SCRATCH_BYTES = 64,
    BLOCK_BYTES = 4096,
    GROUP_STEPS = 16,
    REFUSAL_LIMIT = 4,
    WALL_SECONDS = 1700000000
};

typedef struct read_state {
    int count;
    bool overflow;
} read_state;

kit_record convert_frame_kit_records[KIT_RECORDS];

static _Alignas(16) unsigned char read_buffer[READ_BUFFER_BYTES];
static _Alignas(16) unsigned char room[ROOM_BYTES];
static _Alignas(16) unsigned char scratch[SCRATCH_BYTES];
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static evhost host;
static evreplay replay;
static rawfile_guard guard;
static simclock_t clock;
static simrng_t host_rng;
static bool lock_taken;

static const char LOCK_KEY[] = "events.lock";

static void copy_record(kit_record *into, const rawfile_record *record) {
    const unsigned char *bytes = record->payload != NULL ? record->payload : record->body;
    uint32_t count = record->payload != NULL ? record->head.len : record->body_bytes;
    memset(into, 0, sizeof *into);
    into->type = record->type;
    into->system = record->system;
    into->offset = record->offset;
    into->group = record->group;
    into->origin = record->origin;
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
    copy_record(&convert_frame_kit_records[state->count], record);
    state->count++;
    return true;
}

int convert_frame_kit_read(core_str_t name) {
    rawfile_open_args args;
    rawfile_opened opened;
    rawfile file;
    read_state state = {0, false};
    rawfile_guard fresh = {false};
    memset(&args, 0, sizeof args);
    args.files = simfs_port(&kit_new_fs);
    args.name = name;
    args.guard = &fresh;
    args.group_max = KIT_GROUP_BYTES;
    args.read_only = true;
    args.buffer = read_buffer;
    args.buffer_bytes = sizeof read_buffer;
    args.visit = visit_copy;
    args.context = &state;
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK || state.overflow) return -1;
    return state.count;
}

int convert_frame_kit_find(rawfile_type type, uint16_t system, uint16_t kind, int from) {
    for (int index = from; index < KIT_RECORDS; index++) {
        const kit_record *record = &convert_frame_kit_records[index];
        if (record->type == type && record->system == system + 1u && record->head.kind == kind) return index;
    }
    return -1;
}

bool kit_file(simfs_t *store, core_str_t name, unsigned char *into, uint64_t *size) {
    ports_kfs_t files = simfs_port(store);
    size_t bytes = 0;
    if (files.ops->read_all(files.ctx, name, into, KIT_FILE_MAX, &bytes) != PORTS_KFS_OK) return false;
    *size = bytes;
    return true;
}

bool kit_exists(simfs_t *store, core_str_t name) {
    ports_kfs_t files = simfs_port(store);
    size_t bytes = 0;
    return files.ops->read_at(files.ctx, name, 0, NULL, 0, &bytes) != PORTS_KFS_E_NOT_FOUND;
}

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    if (!lock_taken) return PORTS_LOCK_E_NOT_HELD;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {lock_acquire, lock_release, lock_held};

static bool deliver_all(void *context, const evhost_delivery *delivery) {
    (void)context;
    return delivery != NULL;
}

static evhost_config host_config(core_str_t name) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &fixture_app;
    config.files = simfs_port(&kit_new_fs);
    config.file_name = name;
    config.lock = (ports_lock_t){&lock_ops, NULL};
    config.lock_key = kit_name(LOCK_KEY);
    config.wall = simclock_wall_port(&clock);
    config.random = simrng_port(&host_rng);
    config.outlet = (evhost_outlet){NULL, deliver_all};
    config.guard = &guard;
    config.tables = (evplan_tables){kinds, KINDS, refs, REFS, instances, INSTANCES};
    config.memory = (evhost_memory){room, sizeof room};
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.group_bytes = KIT_GROUP_BYTES;
    config.window_bytes = KIT_WINDOW_BYTES;
    config.block_bytes = BLOCK_BYTES;
    config.group_steps = GROUP_STEPS;
    config.refusal_limit = REFUSAL_LIMIT;
    config.reserve_bytes = (uint64_t)FIXTURE_STEP_BYTES * 4u;
    config.check_states = true;
    return config;
}

evhost_rc kit_host_open(core_str_t name) {
    evhost_config config;
    evhost_rc result;
    simclock_init(&clock, 1);
    simclock_wall_set(&clock, WALL_SECONDS, 0);
    simrng_seed(&host_rng, 3);
    guard.poisoned = false;
    lock_taken = false;
    config = host_config(name);
    result = evhost_open(&host, &config, NULL);
    evhost_close(&host);
    return result;
}

evreplay_rc kit_replay(core_str_t name, bool fold_only, evreplay_report *report) {
    evreplay_config config;
    rawfile_guard fresh = {false};
    memset(&config, 0, sizeof config);
    config.application = &fixture_app;
    config.files = simfs_port(&kit_new_fs);
    config.file_name = name;
    config.guard = &fresh;
    config.tables = (evplan_tables){kinds, KINDS, refs, REFS, instances, INSTANCES};
    config.memory = room;
    config.memory_bytes = sizeof room;
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.group_bytes = KIT_GROUP_BYTES;
    config.window_bytes = KIT_WINDOW_BYTES;
    config.fold_only = fold_only;
    return evreplay_run(&replay, &config, report);
}
