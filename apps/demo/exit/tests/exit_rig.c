#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit.h"
#include "lib/sim/simrng/simrng.h"

enum {
    RIG_FILES = 8,
    RIG_DATA_BYTES = 1024 * 1024,
    RIG_STORAGE_BYTES = RIG_DATA_BYTES + 64 * 1024,
    RIG_MEMORY_BYTES = 384 * 1024,
    RIG_KINDS = 32,
    RIG_REFS = 32,
    RIG_INSTANCES = 8,
    RIG_SCRATCH_BYTES = 64,
    RIG_RUNS = 4096
};

typedef struct rig_lock {
    bool held;
} rig_lock;

typedef struct rig_room {
    evplan_kind kinds[RIG_KINDS];
    evplan_ref refs[RIG_REFS];
    evplan_instance instances[RIG_INSTANCES];
    _Alignas(8) unsigned char memory[RIG_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[RIG_SCRATCH_BYTES];
} rig_room;

evhost exit_host;
evhost exit_second;
exit_tear exit_tearing;
simfs_t exit_fs;
simclock_t exit_clock;
rawfile_guard exit_guard;

typedef struct rig_snapshot {
    simfs_t files;
    simclock_t clock;
    simrng_t random;
    exit_tear tearing;
    exit_driver outlet;
} rig_snapshot;

static _Alignas(16) unsigned char storage[RIG_STORAGE_BYTES];
static _Alignas(16) unsigned char snapshot_storage[RIG_STORAGE_BYTES];
static rig_snapshot snapshot;
static rig_room first_room;
static rig_room second_room;
static simrng_t file_rng;
static rig_lock first_lock;
static rig_lock second_lock;
static const rig_lock *lock_owner;
static ports_kfs_ops_t tear_ops;
static const char FILE_NAME[] = "events";
static const char LOCK_KEY[] = "events.lock";

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    rig_lock *lock = context;
    (void)key;
    if (deadline != EVHOST_LOCK_DEADLINE) return PORTS_LOCK_E_ERROR;
    if (lock->held) return PORTS_LOCK_E_HELD;
    if (lock_owner != NULL) return PORTS_LOCK_E_BUSY;
    lock_owner = lock;
    lock->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    rig_lock *lock = context;
    if (!lock->held) return PORTS_LOCK_E_NOT_HELD;
    lock->held = false;
    lock_owner = NULL;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const rig_lock *lock = context;
    return lock->held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static void tear_fire(void) {
    if (exit_tearing.first.kind == SIMFS_FAULT_NO_SPACE) exit_tearing.first.arg += exit_file_size();
    if (exit_tearing.first.kind != SIMFS_FAULT_NONE) (void)simfs_fault(&exit_fs, &exit_tearing.first);
    if (exit_tearing.second.kind != SIMFS_FAULT_NONE) (void)simfs_fault(&exit_fs, &exit_tearing.second);
}

static ports_kfs_err_t tear_append(void *context, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_t base = simfs_port(context);
    exit_tearing.appends++;
    exit_tearing.fsyncs_at_append[0] = exit_tearing.fsyncs_at_append[1];
    exit_tearing.fsyncs_at_append[1] = simfs_fsyncs(&exit_fs);
    if (exit_tearing.appends == exit_tearing.arm_at) tear_fire();
    return base.ops->append_sync(base.ctx, name, bytes, count);
}

void exit_tear_arm(uint32_t append_number, simfs_fault_t first, simfs_fault_t second) {
    exit_tearing.arm_at = append_number;
    exit_tearing.first = first;
    exit_tearing.second = second;
}

ports_kfs_t exit_files(void) {
    return (ports_kfs_t){.ops = &tear_ops, .ctx = &exit_fs};
}

core_str_t exit_file_name(void) {
    return (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
}

static void release_locks(void) {
    first_lock.held = false;
    second_lock.held = false;
    lock_owner = NULL;
}

void exit_reset(void) {
    (void)simfs_init(&exit_fs, storage, sizeof storage, RIG_FILES, RIG_DATA_BYTES);
    simclock_init(&exit_clock, 1);
    simclock_wall_set(&exit_clock, EXIT_WALL_SECONDS, EXIT_WALL_MS);
    simrng_seed(&file_rng, EXIT_FILE_SEED);
    exit_guard.poisoned = false;
    release_locks();
    memset(&exit_tearing, 0, sizeof exit_tearing);
    tear_ops = *simfs_port(&exit_fs).ops;
    tear_ops.append_sync = tear_append;
    memset(&exit_host, 0, sizeof exit_host);
    memset(&exit_second, 0, sizeof exit_second);
    exit_driver_clear();
    exit_scenario_build();
}

void exit_process_died(void) {
    release_locks();
    exit_guard.poisoned = false;
    memset(&exit_host, 0, sizeof exit_host);
    exit_outlet.dead = false;
    exit_outlet.process++;
}

void exit_snapshot_take(void) {
    memcpy(snapshot_storage, storage, sizeof storage);
    snapshot.files = exit_fs;
    snapshot.clock = exit_clock;
    snapshot.random = file_rng;
    snapshot.tearing = exit_tearing;
    snapshot.outlet = exit_outlet;
}

void exit_snapshot_restore(void) {
    memcpy(storage, snapshot_storage, sizeof storage);
    exit_fs = snapshot.files;
    exit_clock = snapshot.clock;
    file_rng = snapshot.random;
    exit_tearing = snapshot.tearing;
    exit_outlet = snapshot.outlet;
    exit_guard.poisoned = false;
    release_locks();
    memset(&exit_host, 0, sizeof exit_host);
}

bool exit_lock_free(void) {
    return lock_owner == NULL;
}

static evhost_config config_in(const ev_application *application, rig_room *room, rig_lock *lock) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = application;
    config.files = exit_files();
    config.file_name = exit_file_name();
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = lock};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = simclock_wall_port(&exit_clock);
    config.random = simrng_port(&file_rng);
    config.outlet = exit_driver_outlet();
    config.guard = &exit_guard;
    config.tables = (evplan_tables){room->kinds, RIG_KINDS, room->refs, RIG_REFS, room->instances, RIG_INSTANCES};
    config.memory = (evhost_memory){.bytes = room->memory, .size = sizeof room->memory};
    config.scratch = room->scratch;
    config.scratch_bytes = sizeof room->scratch;
    config.group_bytes = EXIT_GROUP_BYTES;
    config.window_bytes = EXIT_WINDOW_BYTES;
    config.block_bytes = EXIT_BLOCK_BYTES;
    config.group_steps = EXIT_GROUP_STEPS;
    config.refusal_limit = EXIT_REFUSAL_LIMIT;
    config.reserve_bytes = EXIT_RESERVE_BYTES;
    config.check_states = true;
    return config;
}

evhost_config exit_config(const ev_application *application) {
    return config_in(application, &first_room, &first_lock);
}

evhost_config exit_second_config(const ev_application *application) {
    return config_in(application, &second_room, &second_lock);
}

evhost_rc exit_open(const evhost_config *config, evhost_report *report) {
    evhost_rc result;
    exit_outlet.opening = true;
    result = evhost_open(&exit_host, config, report);
    exit_outlet.opening = false;
    return result;
}

evhost_rc exit_open_app(const ev_application *application, evhost_report *report) {
    evhost_config config = exit_config(application);
    return exit_open(&config, report);
}

evhost_rc exit_push(const demo_load_ask *ask) {
    return demo_load_push(&exit_host, ask);
}

uint32_t exit_push_all(const demo_load_ask *asks, uint32_t count) {
    uint32_t pushed = 0;
    for (uint32_t index = 0; index < count; index++) pushed += exit_push(&asks[index]) == EVHOST_OK;
    return pushed;
}

evhost_rc exit_run_idle(uint32_t *groups) {
    evhost_rc result = EVHOST_OK;
    uint32_t count = 0;
    while (result == EVHOST_OK && count < RIG_RUNS) {
        result = evhost_run(&exit_host, NULL);
        simclock_advance(&exit_clock, 1);
        if (result == EVHOST_OK) count++;
    }
    if (groups != NULL) *groups = count;
    return result;
}

uint64_t exit_file_size(void) {
    ports_kfs_t files = simfs_port(&exit_fs);
    size_t size = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, exit_file_name(), NULL, 0, &size);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return 0;
    return size;
}

bool exit_file_read(unsigned char *into, uint64_t cap, uint64_t *size) {
    ports_kfs_t files = simfs_port(&exit_fs);
    size_t got = 0;
    if (files.ops->read_all(files.ctx, exit_file_name(), into, (size_t)cap, &got) != PORTS_KFS_OK) return false;
    *size = got;
    return true;
}

bool exit_file_write(const unsigned char *bytes, uint64_t size) {
    ports_kfs_t files = simfs_port(&exit_fs);
    return files.ops->replace(files.ctx, exit_file_name(), bytes, (size_t)size, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}
