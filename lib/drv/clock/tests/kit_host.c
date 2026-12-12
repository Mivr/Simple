#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/clock/tests/kit.h"
#include "lib/sim/simrng/simrng.h"

enum {
    KIT_FILES = 4,
    KIT_DATA_BYTES = 8 * 1024 * 1024,
    KIT_STORAGE_BYTES = KIT_DATA_BYTES + 64 * 1024,
    KIT_MEMORY_BYTES = 512 * 1024,
    KIT_KINDS = 48,
    KIT_REFS = 48,
    KIT_INSTANCES = 8,
    KIT_SCRATCH_BYTES = 64,
    KIT_SEED = 7,
    KIT_LOOP_ROWS = DRVCLOCK_BINDINGS + EV_MAX_SYSTEMS
};

typedef struct kit_room {
    evplan_kind kinds[KIT_KINDS];
    evplan_ref refs[KIT_REFS];
    evplan_instance instances[KIT_INSTANCES];
    _Alignas(8) unsigned char memory[KIT_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[KIT_SCRATCH_BYTES];
} kit_room;

kit_settings clock_kit_set;
drvclock clock_kit_clock;
drvloop kit_loop;
evhost clock_kit_host;
simfs_t clock_kit_fs;
evhost_rc kit_opened;

static _Alignas(16) unsigned char fs_storage[KIT_STORAGE_BYTES];
static kit_room room;
static simclock_t wall;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static uint64_t mono_now;
static drv loop_drivers[1];
static drv_binding loop_rows[KIT_LOOP_ROWS];
static clock_wake wake_space;
static ev_step_refused refusal_space;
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
    static const drvclock_binding bindings[] = {
        {.system = BAND, .tick_kind = BEAT_TICK, .wake_kind = BEAT_WAKE},
        {.system = BAND, .tick_kind = DRUM_TICK, .wake_kind = DRUM_WAKE},
        {.system = SOLO, .tick_kind = HORN_TICK, .wake_kind = HORN_WAKE},
    };
    memset(&clock_kit_set, 0, sizeof clock_kit_set);
    memcpy(clock_kit_set.bindings, bindings, sizeof bindings);
    clock_kit_set.binding_count = KIT_BINDINGS;
    clock_kit_set.mode = DRVCLOCK_ASKED;
    clock_kit_set.check_states = true;
}

void clock_kit_reset(void) {
    (void)simfs_init(&clock_kit_fs, fs_storage, sizeof fs_storage, KIT_FILES, KIT_DATA_BYTES);
    simclock_init(&wall, KIT_MONO_START);
    simclock_wall_set(&wall, KIT_WALL_SECONDS, 0);
    mono_now = KIT_MONO_START;
    simrng_seed(&rng, KIT_SEED);
    guard.poisoned = false;
    lock_taken = false;
    memset(&clock_kit_host, 0, sizeof clock_kit_host);
    memset(&kit_loop, 0, sizeof kit_loop);
    memset(&clock_kit_clock, 0, sizeof clock_kit_clock);
    kit_opened = EVHOST_NOT_OPEN;
    kit_reset_states();
    kit_reset_log();
    default_settings();
}

void kit_mode(uint8_t mode) {
    clock_kit_set.mode = mode;
}

static evhost_config host_config(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &clock_kit_application;
    config.files = simfs_port(&clock_kit_fs);
    config.file_name = file_name();
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = simclock_wall_port(&wall);
    config.random = simrng_port(&rng);
    config.outlet = (evhost_outlet){.context = &kit_loop, .deliver = drvloop_deliver};
    config.guard = &guard;
    config.tables = (evplan_tables){room.kinds, KIT_KINDS, room.refs, KIT_REFS, room.instances, KIT_INSTANCES};
    config.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    config.scratch = room.scratch;
    config.scratch_bytes = sizeof room.scratch;
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = 512;
    config.group_steps = KIT_GROUP_STEPS;
    config.refusal_limit = KIT_REFUSAL_LIMIT;
    config.reserve_bytes = (uint64_t)KIT_SYSTEMS * KIT_INBOX_INPUTS * KIT_STEP_BYTES;
    config.check_states = clock_kit_set.check_states;
    return config;
}

static uint16_t loop_bindings(void) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < clock_kit_set.binding_count; index++) {
        if (clock_kit_set.bindings[index].wake_kind == 0) continue;
        loop_rows[count++] = (drv_binding){.system = clock_kit_set.bindings[index].system,
                                           .kind = clock_kit_set.bindings[index].wake_kind, .driver = 0};
    }
    for (uint16_t system = 0; system < KIT_SYSTEMS; system++) {
        loop_rows[count++] = (drv_binding){.system = system, .kind = EV_KIND_STEP_REFUSED, .driver = 0};
    }
    return count;
}

static bool loop_ready(void) {
    drvclock_config clock_config = {.host = &clock_kit_host, .mono = kit_mono_port(), .bindings = clock_kit_set.bindings,
                                    .binding_count = clock_kit_set.binding_count, .mode = clock_kit_set.mode};
    drvloop_config loop_config;
    if (!drvclock_init(&clock_kit_clock, &clock_config)) return false;
    loop_drivers[0] = drvclock_driver(&clock_kit_clock);
    memset(&loop_config, 0, sizeof loop_config);
    loop_config.host = &clock_kit_host;
    loop_config.mono = kit_mono_port();
    loop_config.drivers = loop_drivers;
    loop_config.driver_count = 1;
    loop_config.bindings = loop_rows;
    loop_config.binding_count = loop_bindings();
    return drvloop_init(&kit_loop, &loop_config);
}

bool clock_kit_open(void) {
    evhost_config config = host_config();
    if (!loop_ready()) return false;
    kit_opened = evhost_open(&clock_kit_host, &config, NULL);
    return kit_opened == EVHOST_OK;
}

bool clock_kit_restart(void) {
    (void)simfs_revive(&clock_kit_fs);
    lock_taken = false;
    guard.poisoned = false;
    memset(&clock_kit_host, 0, sizeof clock_kit_host);
    memset(&kit_loop, 0, sizeof kit_loop);
    memset(&clock_kit_clock, 0, sizeof clock_kit_clock);
    kit_reset_states();
    return clock_kit_open();
}

void kit_advance(uint64_t milliseconds) {
    uint64_t sum = mono_now + milliseconds;
    mono_now = sum < mono_now ? UINT64_MAX : sum;
    simclock_advance(&wall, milliseconds);
}

void kit_rewind(uint64_t milliseconds) {
    mono_now = milliseconds >= mono_now ? 1u : mono_now - milliseconds;
}

void kit_mono_set(uint64_t milliseconds) {
    mono_now = milliseconds;
}

uint64_t kit_mono(void) {
    return mono_now;
}

ports_clock_t kit_mono_port(void) {
    return (ports_clock_t){.ops = &mono_ops, .ctx = NULL};
}

evhost_rc kit_push(uint16_t system, uint32_t act, uint32_t after_s) {
    kit_ask ask = {.after_s = after_s, .act = act, .from_s = 0, .reserved = 0};
    uint16_t kind = system == BAND ? BEAT_ASK : system == SOLO ? HORN_ASK : DESK_ASK;
    evhost_input input = {.system = system, .kind = kind, .len = (uint32_t)sizeof ask, .payload = &ask};
    return evhost_push(&clock_kit_host, &input);
}

drvloop_rc clock_kit_turn(void) {
    return drvloop_turn(&kit_loop);
}

drvloop_rc clock_kit_turns(uint32_t count, uint64_t step_ms) {
    drvloop_rc code = DRVLOOP_OK;
    for (uint32_t index = 0; index < count && (code == DRVLOOP_OK || code == DRVLOOP_LOW_SPACE); index++) {
        code = drvloop_turn(&kit_loop);
        kit_advance(step_ms);
    }
    return code;
}

bool kit_take(evhost_delivery delivery) {
    drv port = drvclock_driver(&clock_kit_clock);
    return port.take(port.self, &delivery);
}

evhost_delivery kit_wake(uint16_t system, uint16_t kind, uint32_t after_s, uint32_t from_s) {
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    wake_space = (clock_wake){.after_s = after_s, .from_s = from_s};
    delivery.system = system;
    delivery.head.kind = kind;
    delivery.head.len = CLOCK_WAKE_BYTES;
    delivery.head.seq = 1000;
    delivery.head.cause = 999;
    delivery.payload = (const unsigned char *)&wake_space;
    return delivery;
}

evhost_delivery clock_kit_refusal(uint16_t system, uint64_t cause, uint16_t origin_system) {
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    memset(&refusal_space, 0, sizeof refusal_space);
    refusal_space.at_seq = cause;
    refusal_space.origin_seq = origin_system == system ? 0 : 77;
    refusal_space.origin_system = origin_system;
    refusal_space.reason = EV_REFUSED_INVALID_EMIT;
    delivery.system = system;
    delivery.head.kind = EV_KIND_STEP_REFUSED;
    delivery.head.len = (uint32_t)sizeof refusal_space;
    delivery.head.seq = cause + 1u;
    delivery.head.cause = cause;
    delivery.payload = (const unsigned char *)&refusal_space;
    return delivery;
}

static uint64_t file_size(void) {
    ports_kfs_t files = simfs_port(&clock_kit_fs);
    size_t size = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, file_name(), NULL, 0, &size);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return 0;
    return size;
}

void kit_space_left(uint64_t free_bytes) {
    (void)simfs_fault(&clock_kit_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, file_size() + free_bytes});
}

void kit_space_back(void) {
    (void)simfs_fault(&clock_kit_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0});
}

uint32_t kit_ticks_of(uint8_t binding) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kit_tick_count; index++) count += kit_ticks[index].binding == binding ? 1u : 0u;
    return count;
}

const clock_tick *kit_tick_at(uint8_t binding, uint32_t position) {
    static const clock_tick none = {.missed = UINT32_MAX, .at_s = UINT32_MAX, .asked_s = UINT32_MAX,
                                    .reserved = UINT32_MAX};
    uint32_t seen = 0;
    for (uint32_t index = 0; index < kit_tick_count; index++) {
        if (kit_ticks[index].binding != binding) continue;
        if (seen++ == position) return &kit_ticks[index].tick;
    }
    return &none;
}

uint32_t kit_now_s(void) {
    if (!clock_kit_clock.started || mono_now <= clock_kit_clock.origin_ms) return 0;
    return (uint32_t)((mono_now - clock_kit_clock.origin_ms) / DRVCLOCK_SECOND_MS);
}

static bool first_tick_of(uint8_t binding) {
    const clock_tick *tick = kit_tick_at(binding, 0);
    return kit_ticks_of(binding) == 1u && tick->at_s == 0u && tick->missed == 0u && tick->asked_s == 0u;
}

bool kit_first_ticks_seen(void) {
    if (kit_tick_count != clock_kit_set.binding_count) return false;
    for (uint8_t binding = 0; binding < clock_kit_set.binding_count; binding++) {
        if (!first_tick_of(binding)) return false;
    }
    kit_tick_count = 0;
    for (uint8_t binding = 0; binding < KIT_BINDINGS; binding++) {
        kit_tallies[binding].ticks = 0;
        kit_tallies[binding].seconds = 0;
    }
    return true;
}
