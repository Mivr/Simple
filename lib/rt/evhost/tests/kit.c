#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/kit.h"
#include "lib/sim/simrng/simrng.h"

enum {
    KIT_FILES = 8,
    KIT_DATA_BYTES = 4 * 1024 * 1024,
    KIT_STORAGE_BYTES = KIT_DATA_BYTES + 64 * 1024,
    KIT_MEMORY_BYTES = 1024 * 1024,
    KIT_KINDS = 64,
    KIT_REFS = 64,
    KIT_INSTANCES = 8,
    KIT_SCRATCH_BYTES = 64,
    KIT_RNG_SEED = 5,
    KIT_ASK_BYTES = 64
};

typedef struct {
    bool held;
} kit_lock_object;

typedef struct {
    evplan_kind kinds[KIT_KINDS];
    evplan_ref refs[KIT_REFS];
    evplan_instance instances[KIT_INSTANCES];
    _Alignas(8) unsigned char memory[KIT_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[KIT_SCRATCH_BYTES];
} kit_room;

evhost kit_host;
evhost kit_second;
kit_driver kit_outlet;
simfs_t kit_fs;
simclock_t kit_clock;
rawfile_guard kit_guard;
kit_record kit_records[KIT_RECORDS];

static _Alignas(16) unsigned char fs_storage[KIT_STORAGE_BYTES];
static kit_room first_room;
static kit_room second_room;
static simrng_t kit_rng;
static kit_lock_object first_lock;
static kit_lock_object second_lock;
static const kit_lock_object *lock_owner;
static const char FILE_NAME[] = "events";
static const char LOCK_KEY[] = "events.lock";

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    kit_lock_object *object = context;
    (void)key;
    if (deadline != EVHOST_LOCK_DEADLINE) return PORTS_LOCK_E_ERROR;
    if (object->held) return PORTS_LOCK_E_HELD;
    if (lock_owner != NULL) return PORTS_LOCK_E_BUSY;
    lock_owner = object;
    object->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    kit_lock_object *object = context;
    if (!object->held) return PORTS_LOCK_E_NOT_HELD;
    object->held = false;
    lock_owner = NULL;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const kit_lock_object *object = context;
    return object->held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

kit_tear kit_tearing;

static ports_kfs_t base_port(void *context) {
    return simfs_port(context);
}

static ports_kfs_err_t tear_read_all(void *context, core_str_t name, void *into, size_t cap, size_t *got) {
    ports_kfs_t base = base_port(context);
    return base.ops->read_all(base.ctx, name, into, cap, got);
}

static ports_kfs_err_t tear_read_at(void *context, core_str_t name, uint64_t at, void *into, size_t cap,
                                    size_t *got) {
    ports_kfs_t base = base_port(context);
    return base.ops->read_at(base.ctx, name, at, into, cap, got);
}

static ports_kfs_err_t tear_truncate(void *context, core_str_t name, uint64_t size) {
    ports_kfs_t base = base_port(context);
    return base.ops->truncate(base.ctx, name, size);
}

static ports_kfs_err_t tear_replace(void *context, core_str_t name, const void *bytes, size_t count, uint16_t mode) {
    ports_kfs_t base = base_port(context);
    return base.ops->replace(base.ctx, name, bytes, count, mode);
}

static ports_kfs_err_t tear_append(void *context, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_t base = base_port(context);
    kit_tearing.appends++;
    if (kit_tearing.arm_at != 0 && kit_tearing.appends == kit_tearing.arm_at) {
        (void)simfs_fault(context, &kit_tearing.fault);
        if (kit_tearing.then.kind != SIMFS_FAULT_NONE) (void)simfs_fault(context, &kit_tearing.then);
    }
    return base.ops->append_sync(base.ctx, name, bytes, count);
}

static ports_kfs_err_t tear_list(void *context, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap,
                                 uint32_t *count, bool *more) {
    ports_kfs_t base = base_port(context);
    return base.ops->list(base.ctx, after, out, cap, count, more);
}

static ports_kfs_err_t tear_remove(void *context, core_str_t name) {
    ports_kfs_t base = base_port(context);
    return base.ops->remove(base.ctx, name);
}

static ports_kfs_err_t tear_free(void *context, uint64_t *free_bytes) {
    ports_kfs_t base = base_port(context);
    ports_kfs_err_t result = base.ops->free_bytes(base.ctx, free_bytes);
    if (result == PORTS_KFS_OK && kit_tearing.free_claimed != 0) *free_bytes = kit_tearing.free_claimed;
    return result;
}

static const ports_kfs_ops_t tear_ops = {.read_all = tear_read_all, .read_at = tear_read_at,
                                         .truncate = tear_truncate, .replace = tear_replace,
                                         .append_sync = tear_append, .list = tear_list, .remove = tear_remove,
                                         .free_bytes = tear_free};

static void remember_delivery(kit_seen *seen, const evhost_delivery *delivery) {
    pair_note note = {.value = 0};
    if (delivery->head.kind != EV_KIND_STEP_REFUSED) memcpy(&note, delivery->payload, sizeof note);
    seen->system = delivery->system;
    seen->again = delivery->again;
    seen->kind = delivery->head.kind;
    seen->seq = delivery->head.seq;
    seen->time_us = delivery->head.time_us;
    seen->value = note.value;
    seen->synced_end = evhost_synced_end(&kit_host);
    seen->fsyncs = simfs_fsyncs(&kit_fs);
    seen->starts = evhost_starts(&kit_host);
    seen->open = evhost_is_open(&kit_host);
}

static void act_inside(const evhost_delivery *delivery, kit_seen *seen) {
    if (kit_outlet.run_and_close) {
        kit_outlet.ran_inside = evhost_run(&kit_host, NULL);
        evhost_close(&kit_host);
    }
    if (kit_outlet.check_states) seen->states_folded = kit_states_match();
    if (delivery->head.kind != DESK_EFFECT || delivery->system != FRONT) return;
    if (!delivery->again) {
        kit_outlet.effects++;
        return;
    }
    kit_outlet.unknowns++;
    if (kit_outlet.push_unknown) kit_outlet.pushed = kit_ask(KIT_UNKNOWN_BASE + delivery->head.seq, ACT_QUIET);
}

static bool kit_deliver(void *context, const evhost_delivery *delivery) {
    kit_seen *seen = &kit_outlet.seen[kit_outlet.count % KIT_SEEN];
    (void)context;
    remember_delivery(seen, delivery);
    kit_outlet.count++;
    act_inside(delivery, seen);
    return kit_outlet.refuse_at == 0 || kit_outlet.count != kit_outlet.refuse_at;
}

void kit_clear_outlet(void) {
    memset(&kit_outlet, 0, sizeof kit_outlet);
}

void kit_reset(void) {
    (void)simfs_init(&kit_fs, fs_storage, sizeof fs_storage, KIT_FILES, KIT_DATA_BYTES);
    simclock_init(&kit_clock, 1);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS, KIT_WALL_MS);
    simrng_seed(&kit_rng, KIT_RNG_SEED);
    kit_guard.poisoned = false;
    first_lock.held = false;
    second_lock.held = false;
    lock_owner = NULL;
    memset(&kit_tearing, 0, sizeof kit_tearing);
    memset(&kit_host, 0, sizeof kit_host);
    memset(&kit_second, 0, sizeof kit_second);
    kit_clear_outlet();
    pair_reset();
}

static uint64_t drain_bound(const ev_application *application) {
    uint64_t bound = 0;
    for (uint16_t system = 0; application != NULL && system < application->system_count; system++) {
        const ev_system *declared = application->systems[system];
        if (declared->input_count > 0) bound += (uint64_t)declared->inbox_inputs * declared->step_bytes;
    }
    return bound;
}

static evhost_config config_in(const ev_application *application, kit_room *room, kit_lock_object *lock) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = application;
    config.files = (ports_kfs_t){.ops = &tear_ops, .ctx = &kit_fs};
    config.file_name = (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = lock};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = simclock_wall_port(&kit_clock);
    config.random = simrng_port(&kit_rng);
    config.outlet = (evhost_outlet){.context = NULL, .deliver = kit_deliver};
    config.guard = &kit_guard;
    config.tables = (evplan_tables){room->kinds, KIT_KINDS, room->refs, KIT_REFS, room->instances, KIT_INSTANCES};
    config.memory = (evhost_memory){.bytes = room->memory, .size = sizeof room->memory};
    config.scratch = room->scratch;
    config.scratch_bytes = sizeof room->scratch;
    config.group_bytes = KIT_GROUP_BYTES;
    config.window_bytes = KIT_WINDOW_BYTES;
    config.block_bytes = KIT_BLOCK_BYTES;
    config.group_steps = KIT_GROUP_STEPS;
    config.refusal_limit = KIT_REFUSAL_LIMIT;
    config.reserve_bytes = drain_bound(application);
    config.check_states = true;
    return config;
}

evhost_config kit_config(const ev_application *application) {
    return config_in(application, &first_room, &first_lock);
}

evhost_config kit_second_config(const ev_application *application) {
    return config_in(application, &second_room, &second_lock);
}

evhost_rc kit_open(const evhost_config *config, evhost_report *report) {
    return evhost_open(&kit_host, config, report);
}

evhost_rc kit_open_app(const ev_application *application) {
    evhost_config config = kit_config(application);
    return kit_open(&config, NULL);
}

bool kit_lock_held(void) {
    return first_lock.held;
}

evhost_input kit_input(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    return input;
}

evhost_rc kit_ask_tail(uint64_t value, uint16_t act, const unsigned char *tail, uint16_t bytes) {
    _Alignas(8) unsigned char payload[KIT_ASK_BYTES];
    desk_ask ask = {.value = value, .act = act, .tail_bytes = bytes, .reserved = 0};
    evhost_input input;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &ask, sizeof ask);
    if (bytes > 0) memcpy(payload + sizeof ask, tail, bytes);
    input = kit_input(FRONT, DESK_ASK, payload, (uint32_t)sizeof ask + bytes);
    return evhost_push(&kit_host, &input);
}

evhost_rc kit_ask(uint64_t value, uint16_t act) {
    return kit_ask_tail(value, act, NULL, 0);
}

evhost_rc kit_job(uint64_t value) {
    pair_note note = {.value = value};
    evhost_input input = kit_input(BACK, WORK_JOB, &note, sizeof note);
    return evhost_push(&kit_host, &input);
}

evhost_rc kit_drain(uint32_t *groups) {
    evhost_rc result = EVHOST_OK;
    uint32_t count = 0;
    while (result == EVHOST_OK && count < KIT_RECORDS) {
        result = evhost_run(&kit_host, NULL);
        if (result == EVHOST_OK) count++;
        simclock_advance(&kit_clock, 1);
    }
    if (groups != NULL) *groups = count;
    return result;
}
