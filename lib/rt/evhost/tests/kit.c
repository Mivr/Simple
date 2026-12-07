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
    KIT_ASK_BYTES = sizeof(desk_ask) + ASK_TAIL_MAX,
    KIT_KEPT_FILE_BYTES = 65536
};

typedef struct kit_lock_object {
    bool held;
} kit_lock_object;

typedef struct kit_room {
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

typedef struct kit_world {
    evhost host;
    kit_driver outlet;
    kit_tear tearing;
    simclock_t clock;
    simrng_t rng;
    rawfile_guard guard;
    pair_knobs knobs;
    desk_tally front;
    work_sum back;
    audit_seen audit;
    bool held;
    size_t memory_bytes;
    uint64_t file_bytes;
} kit_world;

static kit_world kept_world;
static kit_room kept_room;
static _Alignas(8) unsigned char kept_file[KIT_KEPT_FILE_BYTES];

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

static ports_kfs_ops_t tear_ops;

static ports_kfs_err_t tear_append(void *context, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_t base = simfs_port(context);
    kit_tearing.appends++;
    return base.ops->append_sync(base.ctx, name, bytes, count);
}

static ports_kfs_err_t tear_free(void *context, uint64_t *free_bytes) {
    ports_kfs_t base = simfs_port(context);
    ports_kfs_err_t result = base.ops->free_bytes(base.ctx, free_bytes);
    if (result == PORTS_KFS_OK && kit_tearing.free_claimed != 0) *free_bytes = kit_tearing.free_claimed;
    return result;
}

static void tear_port_init(void) {
    tear_ops = *simfs_port(&kit_fs).ops;
    tear_ops.append_sync = tear_append;
    tear_ops.free_bytes = tear_free;
}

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
    seen->next_seq = evhost_next_seq(&kit_host, delivery->system);
    seen->file_end = kit_file_size();
    seen->selector = evhost_selector(&kit_host, FRONT, "desk.tally");
    seen->open = evhost_is_open(&kit_host);
    seen->starting = kit_host.starting;
}

static void damage_then_push(void) {
    evinbox *inbox = &kit_host.inboxes[FRONT];
    kit_outlet.damage_inbox = false;
    inbox->entries = inbox->max_entries + 1u;
    kit_outlet.pushed = kit_ask(KIT_UNKNOWN_BASE, ACT_QUIET);
}

static void act_inside(const evhost_delivery *delivery, kit_seen *seen) {
    if (kit_outlet.run_and_close) {
        kit_outlet.ran_inside = evhost_run(&kit_host, NULL);
        evhost_close(&kit_host);
    }
    if (kit_outlet.check_states) seen->states_folded = kit_states_match();
    if (kit_outlet.damage_inbox) damage_then_push();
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
    tear_port_init();
    memset(&kit_host, 0, sizeof kit_host);
    memset(&kit_second, 0, sizeof kit_second);
    kit_clear_outlet();
    pair_reset();
}

void kit_process_died(void) {
    first_lock.held = false;
    second_lock.held = false;
    lock_owner = NULL;
    kit_guard.poisoned = false;
    memset(&kit_host, 0, sizeof kit_host);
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

static bool one_file(void) {
    ports_kfs_t files = simfs_port(&kit_fs);
    ports_kfs_dirent_t entries[2];
    uint32_t count = 0;
    bool more = false;
    core_str_t after = {.ptr = FILE_NAME, .len = 0};
    if (files.ops->list(files.ctx, after, entries, 2, &count, &more) != PORTS_KFS_OK) return false;
    return count == 1 && !more;
}

static void copy_room(kit_room *into, const kit_room *from, size_t memory_bytes) {
    memcpy(into->kinds, from->kinds, sizeof into->kinds);
    memcpy(into->refs, from->refs, sizeof into->refs);
    memcpy(into->instances, from->instances, sizeof into->instances);
    memcpy(into->memory, from->memory, memory_bytes);
    memcpy(into->scratch, from->scratch, sizeof into->scratch);
}

static void keep_parts(kit_world *world) {
    world->host = kit_host;
    world->outlet = kit_outlet;
    world->tearing = kit_tearing;
    world->clock = kit_clock;
    world->rng = kit_rng;
    world->guard = kit_guard;
    world->knobs = pair_knob;
    world->front = *pair_front_state();
    world->back = *pair_back_state();
    world->audit = *pair_audit_state();
    world->held = first_lock.held && lock_owner == &first_lock;
}

static void bring_parts(const kit_world *world) {
    kit_host = world->host;
    kit_outlet = world->outlet;
    kit_tearing = world->tearing;
    kit_clock = world->clock;
    kit_rng = world->rng;
    kit_guard = world->guard;
    pair_knob = world->knobs;
    *pair_front_state() = world->front;
    *pair_back_state() = world->back;
    *pair_audit_state() = world->audit;
    first_lock.held = world->held;
    lock_owner = world->held ? &first_lock : NULL;
}

bool kit_keep_world(void) {
    size_t memory_bytes = evhost_memory_bytes(&kit_host.config);
    uint64_t file_bytes = 0;
    if (memory_bytes == 0 || memory_bytes > KIT_MEMORY_BYTES || !one_file()) return false;
    if (!kit_read_file(kept_file, sizeof kept_file, &file_bytes)) return false;
    keep_parts(&kept_world);
    kept_world.memory_bytes = memory_bytes;
    kept_world.file_bytes = file_bytes;
    copy_room(&kept_room, &first_room, memory_bytes);
    return true;
}

bool kit_bring_world(void) {
    kit_reset();
    if (kept_world.memory_bytes == 0 || !kit_write_file(kept_file, kept_world.file_bytes)) return false;
    bring_parts(&kept_world);
    copy_room(&first_room, &kept_room, kept_world.memory_bytes);
    return true;
}
