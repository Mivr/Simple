#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/tests/fixture.h"
#include "lib/sim/simrng/simrng.h"

enum {
    FX_FILES = 4,
    FX_DATA_BYTES = 16 * 1024 * 1024,
    FX_STORAGE_BYTES = FX_DATA_BYTES + 64 * 1024,
    FX_MEMORY_BYTES = 512 * 1024,
    FX_KINDS = 32,
    FX_REFS = 32,
    FX_INSTANCES = 4,
    FX_SCRATCH_BYTES = 64,
    FX_SEED = 7
};

typedef struct fx_room {
    evplan_kind kinds[FX_KINDS];
    evplan_ref refs[FX_REFS];
    evplan_instance instances[FX_INSTANCES];
    _Alignas(8) unsigned char memory[FX_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[FX_SCRATCH_BYTES];
} fx_room;

fixture_settings fx_settings;
drvloop fx_loop;
evhost loop_fx_host;
simfs_t fx_fs;
simclock_t fx_wall;
evhost_rc fx_opened;

static _Alignas(16) unsigned char fs_storage[FX_STORAGE_BYTES];
static fx_room room;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static uint64_t mono_now;
static const char FILE_NAME[] = "events";
static const char LOCK_KEY[] = "events.lock";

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

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static uint64_t mono_read(void *context) {
    (void)context;
    return mono_now;
}

static const ports_clock_ops_t mono_ops = {.now_ms = mono_read};

static core_str_t file_name(void) {
    return (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
}

static void default_settings(void) {
    static const drv_binding bindings[] = {
        {.system = TOCK, .kind = TOCK_LEFT, .driver = 0}, {.system = TOCK, .kind = TOCK_RIGHT, .driver = 1},
        {.system = CALM, .kind = CALM_DONE, .driver = 0}, {.system = CALM, .kind = CALM_NOTE, .driver = 1},
        {.system = TOCK, .kind = EV_KIND_STEP_REFUSED, .driver = 1},
    };
    memset(&fx_settings, 0, sizeof fx_settings);
    memcpy(fx_settings.bindings, bindings, sizeof bindings);
    fx_settings.binding_count = sizeof bindings / sizeof bindings[0];
    fx_settings.ticks[0] = (drv_tick){.system = TOCK, .kind = TOCK_TICK};
    fx_settings.tick_count = 1;
    fx_settings.driver_count = FIXTURE_DRIVERS;
    fx_settings.group_steps = FIXTURE_GROUP_STEPS;
    fx_settings.refusal_limit = FIXTURE_REFUSAL_LIMIT;
    fx_settings.check_states = true;
}

void fx_reset_unsynced(void) {
    (void)simfs_init(&fx_fs, fs_storage, sizeof fs_storage, FX_FILES, FX_DATA_BYTES);
    simclock_init(&fx_wall, FIXTURE_MONO_START);
    mono_now = FIXTURE_MONO_START;
    simrng_seed(&rng, FX_SEED);
    guard.poisoned = false;
    lock_taken = false;
    memset(&loop_fx_host, 0, sizeof loop_fx_host);
    memset(&fx_loop, 0, sizeof fx_loop);
    fx_opened = EVHOST_NOT_OPEN;
    loop_fixture_reset_states();
    fake_reset();
    default_settings();
}

void loop_fx_reset(void) {
    fx_reset_unsynced();
    simclock_wall_set(&fx_wall, FIXTURE_WALL_SECONDS, 0);
}

static uint64_t drain_bound(void) {
    uint64_t bound = 0;
    for (uint16_t system = 0; system < loop_fixture_application.system_count; system++) {
        const ev_system *declared = loop_fixture_application.systems[system];
        bound += (uint64_t)declared->inbox_inputs * declared->step_bytes;
    }
    return bound;
}

static evhost_config host_config(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &loop_fixture_application;
    config.files = simfs_port(&fx_fs);
    config.file_name = file_name();
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = simclock_wall_port(&fx_wall);
    config.random = simrng_port(&rng);
    config.outlet = (evhost_outlet){.context = &fx_loop, .deliver = drvloop_deliver};
    config.guard = &guard;
    config.tables = (evplan_tables){room.kinds, FX_KINDS, room.refs, FX_REFS, room.instances, FX_INSTANCES};
    config.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    config.scratch = room.scratch;
    config.scratch_bytes = sizeof room.scratch;
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = 512;
    config.group_steps = fx_settings.group_steps;
    config.refusal_limit = fx_settings.refusal_limit;
    config.reserve_bytes = drain_bound();
    config.check_states = fx_settings.check_states;
    return config;
}

drvloop_config fx_loop_config(void) {
    static drv drivers[FIXTURE_DRIVERS];
    drvloop_config config;
    memset(&config, 0, sizeof config);
    for (uint8_t index = 0; index < FIXTURE_DRIVERS; index++) drivers[index] = fake_port(&fake_drivers[index]);
    config.host = &loop_fx_host;
    config.mono = (ports_clock_t){.ops = &mono_ops, .ctx = NULL};
    config.drivers = drivers;
    config.bindings = fx_settings.bindings;
    config.ticks = fx_settings.ticks;
    config.driver_count = fx_settings.driver_count;
    config.binding_count = fx_settings.binding_count;
    config.tick_count = fx_settings.tick_count;
    return config;
}

bool fx_reopen(void) {
    evhost_config config = host_config();
    for (uint8_t index = 0; index < FIXTURE_DRIVERS; index++) fake_drivers[index].inlet.host = &loop_fx_host;
    fx_opened = evhost_open(&loop_fx_host, &config, NULL);
    return fx_opened == EVHOST_OK;
}

bool fx_open(void) {
    drvloop_config loop_config = fx_loop_config();
    if (!drvloop_init(&fx_loop, &loop_config)) return false;
    return fx_reopen();
}

void fx_process_died(void) {
    lock_taken = false;
    guard.poisoned = false;
    memset(&loop_fx_host, 0, sizeof loop_fx_host);
    memset(&fx_loop, 0, sizeof fx_loop);
    loop_fixture_reset_states();
}

void fx_advance(uint64_t milliseconds) {
    uint64_t sum = mono_now + milliseconds;
    mono_now = sum < mono_now ? UINT64_MAX : sum;
    simclock_advance(&fx_wall, milliseconds);
}

void fx_rewind(uint64_t milliseconds) {
    mono_now = milliseconds >= mono_now ? 1u : mono_now - milliseconds;
}

uint64_t fx_mono(void) {
    return mono_now;
}

evhost_input fx_input(uint16_t system, uint32_t act, uint64_t value, fixture_ask *ask) {
    evhost_input input = {.system = system, .kind = system == TOCK || system == LONE ? TOCK_ASK : CALM_ASK,
                          .len = (uint32_t)sizeof *ask, .payload = ask};
    *ask = (fixture_ask){.value = value, .act = act, .reserved = 0};
    return input;
}

evhost_rc fx_push(uint16_t system, uint32_t act, uint64_t value) {
    fixture_ask ask;
    evhost_input input = fx_input(system, act, value, &ask);
    return evhost_push(&loop_fx_host, &input);
}

uint64_t fx_file(unsigned char *into, uint64_t cap) {
    ports_kfs_t files = simfs_port(&fx_fs);
    size_t got = 0;
    if (files.ops->read_all(files.ctx, file_name(), into, (size_t)cap, &got) != PORTS_KFS_OK) return 0;
    return got;
}

uint64_t fx_file_size(void) {
    ports_kfs_t files = simfs_port(&fx_fs);
    size_t size = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, file_name(), NULL, 0, &size);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return 0;
    return size;
}

void fx_space_left(uint64_t free_bytes) {
    (void)simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, fx_file_size() + free_bytes});
}

void fx_space_back(void) {
    (void)simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0});
}

drvloop_rc loop_fx_turns(uint32_t count, uint64_t step_ms) {
    drvloop_rc code = DRVLOOP_OK;
    for (uint32_t index = 0; index < count && (code == DRVLOOP_OK || code == DRVLOOP_LOW_SPACE); index++) {
        code = drvloop_turn(&fx_loop);
        fx_advance(step_ms);
    }
    return code;
}
