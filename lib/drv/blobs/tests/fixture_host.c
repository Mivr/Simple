#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"
#include "lib/drv/blobs/tests/fixture.h"
#include "lib/sim/simrng/simrng.h"

enum {
    EVENT_FILES = 4,
    EVENT_DATA_BYTES = 12 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_KINDS = 32,
    TABLE_REFS = 32,
    TABLE_INSTANCES = 4,
    SCRATCH_BYTES = 64,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 64,
    BLOCK_BYTES = 512,
    RANDOM_SEED = 11,
    CLOCK_START_MS = 5000
};

typedef struct host_room {
    evplan_kind kinds[TABLE_KINDS];
    evplan_ref refs[TABLE_REFS];
    evplan_instance instances[TABLE_INSTANCES];
    _Alignas(8) unsigned char memory[MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
} host_room;

blobs fx_store;
blobs_windows fx_windows;
evhost fx_host;
fx_outlet_count fx_outlets;
simfs_t fx_event_fs;
simclock_t blobs_fx_clock;
blobs_kinds fx_kinds[BLOBS_KINDS];
bool fx_check_states = true;
uint16_t fx_kind_count;
uint64_t fx_keep_free;

static _Alignas(16) unsigned char event_storage[EVENT_STORAGE_BYTES];
static host_room room;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static uint64_t delivery_seq;

typedef struct host_saved {
    evhost host;
    fx_outlet_count outlets;
    simfs_t files;
    simclock_t clock;
    simrng_t rng;
    rawfile_guard guard;
    scribe_state scribe[FIXTURE_SYSTEMS];
    ledger_state ledger;
    uint32_t bad_answers;
    unsigned char stored_hashes[FIXTURE_STORED_KEPT][IO_HASH_BYTES];
    uint32_t stored_count;
    uint32_t window_next;
    uint64_t delivery_seq;
    size_t storage_bytes;
    size_t memory_bytes;
    bool lock_taken;
} host_saved;

static host_saved saved;
static host_saved current;
static host_room saved_room;
static unsigned char saved_store[offsetof(blobs, listing)];
static _Alignas(16) unsigned char saved_events[EVENT_STORAGE_BYTES];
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

static void default_kinds(void) {
    memset(fx_kinds, 0, sizeof fx_kinds);
    fx_kinds[0] = (blobs_kinds){.system = INK, .part_kind = KIND_PART, .close_kind = KIND_CLOSE, .stored_kind = KIND_STORED};
    fx_kinds[1] = (blobs_kinds){.system = PAD, .part_kind = KIND_PART, .close_kind = KIND_CLOSE, .stored_kind = KIND_STORED};
    fx_kinds[2] = (blobs_kinds){.system = INK, .part_kind = OTHER_PART, .close_kind = OTHER_CLOSE, .stored_kind = OTHER_STORED};
    fx_kind_count = 3;
    fx_keep_free = 0;
}

void fx_reset(void) {
    memset(&room, 0, sizeof room);
    (void)simfs_init(&fx_event_fs, event_storage, sizeof event_storage, EVENT_FILES, EVENT_DATA_BYTES);
    fx_files_reset();
    simclock_init(&blobs_fx_clock, CLOCK_START_MS);
    simclock_wall_set(&blobs_fx_clock, FIXTURE_WALL_SECONDS, 0);
    simrng_seed(&rng, RANDOM_SEED);
    default_kinds();
    fx_died();
}

void fx_died(void) {
    guard.poisoned = false;
    lock_taken = false;
    delivery_seq = 0;
    memset(&fx_host, 0, sizeof fx_host);
    memset(&fx_outlets, 0, sizeof fx_outlets);
    memset(&fx_store, 0, offsetof(blobs, listing));
    fx_windows.next = 0;
    fixture_reset_states();
}

blobs_config blobs_fx_config(void) {
    blobs_config config;
    memset(&config, 0, sizeof config);
    config.host = &fx_host;
    config.files = fx_blob_port();
    config.kinds = fx_kinds;
    config.kind_count = fx_kind_count;
    config.windows = &fx_windows;
    config.keep_free_bytes = fx_keep_free;
    return config;
}

drv fx_port(void) {
    return blobs_driver(&fx_store);
}

static bool outlet_deliver(void *context, const evhost_delivery *delivery) {
    (void)context;
    fx_outlets.delivered++;
    fx_outlets.again += delivery->again ? 1u : 0u;
    if (delivery->head.kind != KIND_PART && delivery->head.kind != KIND_CLOSE) return true;
    return blobs_take(&fx_store, delivery);
}

static uint64_t drain_bound(void) {
    uint64_t bound = 0;
    for (uint16_t system = 0; system < fixture_application.system_count; system++) {
        const ev_system *declared = fixture_application.systems[system];
        bound += (uint64_t)declared->inbox_inputs * declared->step_bytes;
    }
    return bound;
}

static evhost_config host_config(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &fixture_application;
    config.files = simfs_port(&fx_event_fs);
    config.file_name = (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = simclock_wall_port(&blobs_fx_clock);
    config.random = simrng_port(&rng);
    config.outlet = (evhost_outlet){.context = NULL, .deliver = outlet_deliver};
    config.guard = &guard;
    config.tables = (evplan_tables){room.kinds, TABLE_KINDS, room.refs, TABLE_REFS, room.instances, TABLE_INSTANCES};
    config.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    config.scratch = room.scratch;
    config.scratch_bytes = sizeof room.scratch;
    config.group_bytes = FIXTURE_STEP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = BLOCK_BYTES;
    config.group_steps = GROUP_STEPS;
    config.refusal_limit = REFUSAL_LIMIT;
    config.reserve_bytes = drain_bound();
    config.check_states = fx_check_states;
    return config;
}

bool fx_start(void) {
    blobs_config config = blobs_fx_config();
    evhost_config hosting = host_config();
    if (!blobs_init(&fx_store, &config)) return false;
    evhost_set_blobs(&fx_host, blobs_window, &fx_store);
    return evhost_open(&fx_host, &hosting, NULL) == EVHOST_OK;
}

bool fx_restart(void) {
    (void)simfs_revive(&fx_blob_fs);
    (void)simfs_revive(&fx_event_fs);
    fx_died();
    return fx_start();
}

uint32_t fx_queued(uint16_t system) {
    return evinbox_count(&fx_host.inboxes[system]);
}

bool fx_run(void) {
    for (uint32_t round = 0; round < 64; round++) {
        evhost_rc ran = evhost_run(&fx_host, NULL);
        if (ran == EVHOST_IDLE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

void fx_turn(bool low_space) {
    fx_turn_after(0, low_space);
}

void fx_turn_after(uint32_t away_ms, bool low_space) {
    drv port = fx_port();
    drv_turn turn = {.wait_ms = 0, .away_ms = away_ms, .starts = fx_starts(), .accept = true, .low_space = low_space};
    port.turn(port.self, &turn);
}

bool fx_one_answer(uint16_t system, uint8_t outcome) {
    uint64_t before;
    if (system >= FIXTURE_SYSTEMS || fx_queued(system) != 1) return false;
    before = fx_scribe[system].stored + fx_scribe[system].failed;
    if (!fx_run() || fx_queued(system) != 0 || fx_bad_answers != 0) return false;
    if (fx_scribe[system].stored + fx_scribe[system].failed != before + 1u) return false;
    return fx_scribe[system].last_stored.outcome == outcome;
}

bool fx_answered_once(uint16_t system, uint8_t outcome, uint64_t stream, uint64_t received) {
    if (!fx_one_answer(system, outcome)) return false;
    return fx_scribe[system].last_stored.stream == stream && fx_scribe[system].last_stored.bytes == received;
}

uint64_t fx_starts(void) {
    return evhost_starts(&fx_host);
}

bool fx_deliver(const fx_record *record) {
    drv port = fx_port();
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = record->system;
    delivery.again = record->again;
    delivery.head = (ev_head){.len = record->len, .kind = record->kind, .seq = ++delivery_seq, .time_us = 0};
    delivery.payload = record->bytes;
    return port.take(port.self, &delivery);
}

void fx_part_record(fx_record *record, uint64_t stream, uint32_t index, uint32_t bytes) {
    io_blob_part part = {.starts = fx_starts(), .stream = stream, .index = index, .bytes = bytes};
    uint32_t copied = bytes > IO_BLOB_PART_MAX ? IO_BLOB_PART_MAX : bytes;
    record->kind = KIND_PART;
    record->again = false;
    record->len = IO_BLOB_PART_BYTES + copied;
    memcpy(record->bytes, &part, sizeof part);
    fx_content(stream, (uint64_t)index * bytes, copied, record->bytes + sizeof part);
}

void fx_close_record(fx_record *record, uint64_t stream, uint32_t parts, uint64_t bytes) {
    io_blob_close close = {.starts = fx_starts(), .stream = stream, .parts = parts, .bytes = bytes};
    record->kind = KIND_CLOSE;
    record->again = false;
    record->len = IO_BLOB_CLOSE_BYTES;
    memcpy(record->bytes, &close, sizeof close);
}

bool fx_part(uint16_t system, uint64_t stream, uint32_t index, uint32_t bytes) {
    static fx_record record;
    record.system = system;
    fx_part_record(&record, stream, index, bytes);
    return fx_deliver(&record);
}

bool fx_close(uint16_t system, uint64_t stream, uint32_t parts, uint64_t bytes) {
    static fx_record record;
    record.system = system;
    fx_close_record(&record, stream, parts, bytes);
    return fx_deliver(&record);
}

bool fx_push_write(uint16_t system, uint64_t stream, uint64_t seed, uint32_t parts) {
    fixture_write write = {.starts = fx_starts(), .stream = stream, .seed = seed, .parts = parts,
                           .part_bytes = FIXTURE_PART_BYTES};
    evhost_input input = {.system = system, .kind = KIND_WRITE, .len = sizeof write, .payload = &write};
    return evhost_push(&fx_host, &input) == EVHOST_OK;
}

static void take_state(host_saved *into) {
    into->host = fx_host;
    into->outlets = fx_outlets;
    into->files = fx_event_fs;
    into->clock = blobs_fx_clock;
    into->rng = rng;
    into->guard = guard;
    memcpy(into->scribe, fx_scribe, sizeof fx_scribe);
    into->ledger = fx_ledger;
    into->bad_answers = fx_bad_answers;
    for (uint32_t index = 0; index < FIXTURE_STORED_KEPT; index++) memcpy(into->stored_hashes[index], fx_stored_hashes[index], IO_HASH_BYTES);
    into->stored_count = fx_stored_count;
    into->window_next = fx_windows.next;
    into->delivery_seq = delivery_seq;
    into->storage_bytes = fx_used_storage(&fx_event_fs, EVENT_FILES, EVENT_DATA_BYTES);
    into->lock_taken = lock_taken;
}

static void put_state(const host_saved *from) {
    fx_host = from->host;
    fx_outlets = from->outlets;
    fx_event_fs = from->files;
    blobs_fx_clock = from->clock;
    rng = from->rng;
    guard = from->guard;
    memcpy(fx_scribe, from->scribe, sizeof fx_scribe);
    fx_ledger = from->ledger;
    fx_bad_answers = from->bad_answers;
    for (uint32_t index = 0; index < FIXTURE_STORED_KEPT; index++) memcpy(fx_stored_hashes[index], from->stored_hashes[index], IO_HASH_BYTES);
    fx_stored_count = from->stored_count;
    fx_windows.next = from->window_next;
    delivery_seq = from->delivery_seq;
    lock_taken = from->lock_taken;
}

static void copy_room(host_room *into, const host_room *from, size_t memory_bytes) {
    memcpy(into->kinds, from->kinds, sizeof from->kinds);
    memcpy(into->refs, from->refs, sizeof from->refs);
    memcpy(into->instances, from->instances, sizeof from->instances);
    memcpy(into->scratch, from->scratch, sizeof from->scratch);
    memcpy(into->memory, from->memory, memory_bytes);
}

static bool memory_tail_clear(size_t from) {
    for (size_t index = from; index < sizeof room.memory; index++) {
        if (room.memory[index] != 0) return false;
    }
    return true;
}

void fx_save(void) {
    evhost_config hosting = host_config();
    take_state(&saved);
    saved.memory_bytes = evhost_memory_bytes(&hosting);
    copy_room(&saved_room, &room, saved.memory_bytes);
    memcpy(saved_store, &fx_store, sizeof saved_store);
    memcpy(saved_events, event_storage, saved.storage_bytes);
    fx_files_save();
}

void fx_restore(void) {
    put_state(&saved);
    copy_room(&room, &saved_room, saved.memory_bytes);
    memcpy(&fx_store, saved_store, sizeof saved_store);
    memcpy(event_storage, saved_events, saved.storage_bytes);
    fx_files_restore();
}

bool fx_same(void) {
    take_state(&current);
    current.memory_bytes = saved.memory_bytes;
    if (memcmp(&current, &saved, sizeof saved) != 0) return false;
    if (memcmp(&room, &saved_room, offsetof(host_room, memory) + saved.memory_bytes) != 0) return false;
    if (memcmp(room.scratch, saved_room.scratch, sizeof room.scratch) != 0 || !memory_tail_clear(saved.memory_bytes)) {
        return false;
    }
    if (memcmp(&fx_store, saved_store, sizeof saved_store) != 0) return false;
    if (memcmp(event_storage, saved_events, saved.storage_bytes) != 0) return false;
    return fx_files_same();
}
