#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"
#include "lib/sim/simrng/simrng.h"

enum {
    EVENT_FILES = 4,
    EVENT_DATA_BYTES = 8 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    BLOB_FILES = 16,
    BLOB_DATA_BYTES = 4 * 1024 * 1024,
    BLOB_STORAGE_BYTES = BLOB_DATA_BYTES + 64 * 1024,
    SECRET_FILES = 2,
    SECRET_DATA_BYTES = 2 * CREDFILE_BYTES,
    SECRET_STORAGE_BYTES = SECRET_DATA_BYTES + 8 * 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_KINDS = 32,
    TABLE_REFS = 32,
    TABLE_INSTANCES = 4,
    SCRATCH_BYTES = 64,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 64,
    BLOCK_BYTES = 512,
    RANDOM_SEED = 17,
    WHY_BYTES = 4096,
    PART_KIND_OFFSET = 10,
    RUN_TABLE_BITS = 14,
    RUN_TABLE = 1 << RUN_TABLE_BITS
};

typedef struct host_room {
    evplan_kind kinds[TABLE_KINDS];
    evplan_ref refs[TABLE_REFS];
    evplan_instance instances[TABLE_INSTANCES];
    _Alignas(8) unsigned char memory[MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
} host_room;

https fx_driver;
blobs https_fx_store;
secrets fx_secrets;
evhost https_fx_host;
simclock_t https_fx_clock;
simfs_t https_fx_event_fs;
simfs_t https_fx_blob_fs;
https_kinds https_fx_kinds[HTTPS_SYSTEMS];
uint16_t https_fx_kind_count;

static blobs_windows windows;
static blobs_kinds blob_kinds[2];
static simfs_t secret_fs;
static _Alignas(16) unsigned char event_storage[EVENT_STORAGE_BYTES];
static _Alignas(16) unsigned char blob_storage[BLOB_STORAGE_BYTES];
static _Alignas(16) unsigned char secret_storage[SECRET_STORAGE_BYTES];
static host_room room;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static uint64_t delivery_seq;
static char why_storage[WHY_BYTES];
static uint64_t run_keys[RUN_TABLE];
static bool run_used[RUN_TABLE];
static const char FILE_NAME[] = "events";
static const char LOCK_KEY[] = "events.lock";
static const char CREDENTIALS[] = "credentials";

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
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static void default_kinds(void) {
    memset(https_fx_kinds, 0, sizeof https_fx_kinds);
    https_fx_kinds[0] = (https_kinds){.system = DESK, .answered_kind = FIRST_ANSWERED, .stored_kind = FIRST_STORED};
    https_fx_kinds[1] = (https_kinds){.system = DESK, .answered_kind = SECOND_ANSWERED, .stored_kind = SECOND_STORED};
    https_fx_kind_count = 2;
    blob_kinds[0] = (blobs_kinds){.system = DESK, .part_kind = FIRST_STORED + PART_KIND_OFFSET,
                                  .close_kind = FIRST_STORED + PART_KIND_OFFSET + 1, .stored_kind = FIRST_STORED};
    blob_kinds[1] = (blobs_kinds){.system = DESK, .part_kind = SECOND_STORED + PART_KIND_OFFSET,
                                  .close_kind = SECOND_STORED + PART_KIND_OFFSET + 1, .stored_kind = SECOND_STORED};
}

static void reset_all(void) {
    memset(&room, 0, sizeof room);
    (void)simfs_init(&https_fx_event_fs, event_storage, sizeof event_storage, EVENT_FILES, EVENT_DATA_BYTES);
    (void)simfs_init(&https_fx_blob_fs, blob_storage, sizeof blob_storage, BLOB_FILES, BLOB_DATA_BYTES);
    (void)simfs_init(&secret_fs, secret_storage, sizeof secret_storage, SECRET_FILES, SECRET_DATA_BYTES);
    simclock_init(&https_fx_clock, FX_CLOCK_START_MS);
    simclock_wall_set(&https_fx_clock, FX_WALL_SECONDS, 0);
    simrng_seed(&rng, RANDOM_SEED);
    guard.poisoned = false;
    lock_taken = false;
    delivery_seq = 0;
    memset(&https_fx_host, 0, sizeof https_fx_host);
    memset(&fx_next, 0, sizeof fx_next);
    memset(&fx_wire, 0, sizeof fx_wire);
    fx_books_reset();
    default_kinds();
}

bool fx_load(const char *credentials) {
    ports_kfs_t dir = simfs_port(&secret_fs);
    core_str_t name = {.ptr = CREDENTIALS, .len = sizeof CREDENTIALS - 1u};
    core_buf_t why;
    if (!core_buf_init(&why, why_storage, sizeof why_storage)) return false;
    if (dir.ops->replace(dir.ctx, name, credentials, strlen(credentials), 0600) != PORTS_KFS_OK) return false;
    return secrets_load(&fx_secrets, dir, name, &why) == SECRETS_OK;
}

https_config https_fx_config(void) {
    https_config config;
    memset(&config, 0, sizeof config);
    config.host = &https_fx_host;
    config.transport = https_fx_transport();
    config.sink.say = https_fx_say;
    config.secrets = &fx_secrets;
    config.blobs = &https_fx_store;
    config.mono = simclock_port(&https_fx_clock);
    config.wall = simclock_wall_port(&https_fx_clock);
    config.kinds = https_fx_kinds;
    config.kind_count = https_fx_kind_count;
    return config;
}

drv https_fx_port(void) {
    return https_driver(&fx_driver);
}

static bool outlet_deliver(void *context, const evhost_delivery *delivery) {
    (void)context;
    (void)delivery;
    return true;
}

static evhost_config host_config(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &https_fx_application;
    config.files = simfs_port(&https_fx_event_fs);
    config.file_name = (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = simclock_wall_port(&https_fx_clock);
    config.random = simrng_port(&rng);
    config.outlet = (evhost_outlet){.context = NULL, .deliver = outlet_deliver};
    config.guard = &guard;
    config.tables = (evplan_tables){room.kinds, TABLE_KINDS, room.refs, TABLE_REFS, room.instances, TABLE_INSTANCES};
    config.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    config.scratch = room.scratch;
    config.scratch_bytes = sizeof room.scratch;
    config.group_bytes = FX_STEP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = BLOCK_BYTES;
    config.group_steps = GROUP_STEPS;
    config.refusal_limit = REFUSAL_LIMIT;
    config.reserve_bytes = (uint64_t)FX_INBOX_INPUTS * FX_STEP_BYTES;
    config.check_states = true;
    return config;
}

static bool open_all(void) {
    blobs_config store = {.host = &https_fx_host, .files = simfs_port(&https_fx_blob_fs), .kinds = blob_kinds,
                          .windows = &windows, .kind_count = 2};
    https_config config = https_fx_config();
    evhost_config hosting = host_config();
    if (!blobs_init(&https_fx_store, &store) || !https_init(&fx_driver, &config)) return false;
    evhost_set_blobs(&https_fx_host, blobs_window, &https_fx_store);
    return evhost_open(&https_fx_host, &hosting, NULL) == EVHOST_OK && https_fx_run();
}

bool fx_start_with(const char *credentials) {
    reset_all();
    return fx_load(credentials) && open_all();
}

bool https_fx_start(void) {
    return fx_start_with("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n");
}

bool https_fx_run(void) {
    for (uint32_t round = 0; round < 64; round++) {
        evhost_rc ran = evhost_run(&https_fx_host, NULL);
        if (ran == EVHOST_IDLE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

uint64_t https_fx_starts(void) {
    return evhost_starts(&https_fx_host);
}

void https_fx_turn(void) {
    drv port = https_fx_port();
    drv_turn turn = {.wait_ms = 0, .away_ms = 0, .starts = https_fx_starts(), .accept = true, .low_space = false};
    port.turn(port.self, &turn);
}

uint32_t https_fx_queued(void) {
    return evinbox_count(&https_fx_host.inboxes[DESK]);
}

bool fx_take_bytes(uint16_t kind, const unsigned char *bytes, uint32_t len, bool again) {
    drv port = https_fx_port();
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = DESK;
    delivery.again = again;
    delivery.head = (ev_head){.len = len, .kind = kind, .seq = ++delivery_seq, .time_us = 0};
    delivery.payload = bytes;
    return port.take(port.self, &delivery);
}

uint32_t fx_blob_files(void) {
    ports_kfs_t files = simfs_port(&https_fx_blob_fs);
    static ports_kfs_dirent_t listing[BLOB_FILES];
    uint32_t count = 0;
    bool more = false;
    core_str_t from = {.ptr = "", .len = 0};
    if (files.ops->list(files.ctx, from, listing, BLOB_FILES, &count, &more) != PORTS_KFS_OK) return UINT32_MAX;
    return count;
}

static bool naive_holds(const unsigned char *area, size_t len, core_str_t secret) {
    for (size_t offset = 0; secret.len > 0 && offset + secret.len <= len; offset++) {
        if (memcmp(area + offset, secret.ptr, secret.len) == 0) return true;
    }
    return false;
}

static uint64_t word_at(const unsigned char *bytes) {
    uint64_t word;
    memcpy(&word, bytes, sizeof word);
    return word;
}

static uint32_t slot_of(uint64_t word) {
    return (uint32_t)((word * 0x9E3779B97F4A7C15u) >> (64 - RUN_TABLE_BITS));
}

static void runs_build(core_str_t secret) {
    memset(run_used, 0, sizeof run_used);
    for (size_t start = 0; start + CRED_ECHO_MIN <= secret.len; start++) {
        uint64_t word = word_at((const unsigned char *)secret.ptr + start);
        uint32_t slot = slot_of(word);
        while (run_used[slot] && run_keys[slot] != word) slot = (slot + 1u) & (RUN_TABLE - 1u);
        run_keys[slot] = word;
        run_used[slot] = true;
    }
}

static bool runs_find(uint64_t word) {
    uint32_t slot = slot_of(word);
    while (run_used[slot]) {
        if (run_keys[slot] == word) return true;
        slot = (slot + 1u) & (RUN_TABLE - 1u);
    }
    return false;
}

bool fx_holds_run(const unsigned char *area, size_t len, core_str_t secret) {
    if (secret.len < CRED_ECHO_MIN) return naive_holds(area, len, secret);
    runs_build(secret);
    for (size_t offset = 0; offset + CRED_ECHO_MIN <= len; offset++) {
        if (runs_find(word_at(area + offset))) return true;
    }
    return false;
}

bool fx_logged(core_str_t secret) {
    return fx_holds_run(event_storage, sizeof event_storage, secret) || fx_holds_run(blob_storage, sizeof blob_storage, secret);
}

typedef struct host_saved {
    evhost host;
    simfs_t event_files;
    simfs_t blob_files;
    simclock_t clock;
    simrng_t rng;
    rawfile_guard guard;
    bool lock_taken;
    uint64_t delivery_seq;
    size_t event_bytes;
    size_t blob_bytes;
    size_t memory_bytes;
    uint32_t window_next;
} host_saved;

static host_saved saved;
static host_room saved_room;
static fx_book saved_books[FX_SUBSYSTEMS];
static secrets saved_secrets;
static unsigned char saved_store[offsetof(blobs, listing)];
static _Alignas(16) unsigned char saved_events[EVENT_STORAGE_BYTES];
static _Alignas(16) unsigned char saved_blobs[BLOB_STORAGE_BYTES];

static size_t used_storage(simfs_t *files, uint32_t count, uint64_t cap) {
    ports_kfs_t port = simfs_port(files);
    uint64_t free_bytes = cap;
    (void)port.ops->free_bytes(port.ctx, &free_bytes);
    return simfs_storage_bytes(count, 0) + (size_t)(cap - free_bytes);
}

static void save_memory_copies(void) {
    memcpy(&saved_room, &room, offsetof(host_room, memory));
    memcpy(saved_room.memory, room.memory, saved.memory_bytes);
    memcpy(saved_room.scratch, room.scratch, sizeof room.scratch);
    memcpy(saved_books, fx_books, sizeof fx_books);
    memcpy(&saved_secrets, &fx_secrets, sizeof fx_secrets);
    memcpy(saved_store, &https_fx_store, sizeof saved_store);
    memcpy(saved_events, event_storage, saved.event_bytes);
    memcpy(saved_blobs, blob_storage, saved.blob_bytes);
}

void https_fx_save(void) {
    evhost_config hosting = host_config();
    saved.host = https_fx_host;
    saved.event_files = https_fx_event_fs;
    saved.blob_files = https_fx_blob_fs;
    saved.clock = https_fx_clock;
    saved.rng = rng;
    saved.guard = guard;
    saved.lock_taken = lock_taken;
    saved.delivery_seq = delivery_seq;
    saved.window_next = windows.next;
    saved.event_bytes = used_storage(&https_fx_event_fs, EVENT_FILES, EVENT_DATA_BYTES);
    saved.blob_bytes = used_storage(&https_fx_blob_fs, BLOB_FILES, BLOB_DATA_BYTES);
    saved.memory_bytes = evhost_memory_bytes(&hosting);
    save_memory_copies();
}

static void restore_driver(void) {
    for (uint16_t index = 0; index < fx_driver.count && index < HTTPS_QUEUE; index++) {
        memset(&fx_driver.queue[(fx_driver.first + index) % HTTPS_QUEUE], 0, sizeof fx_driver.queue[0]);
    }
    memset(fx_driver.held, 0, fx_driver.inlet.held_len <= sizeof fx_driver.held ? fx_driver.inlet.held_len : 0u);
    fx_driver.inlet.holding = false;
    fx_driver.inlet.held_len = 0;
    fx_driver.first = 0;
    fx_driver.count = 0;
}

void https_fx_restore(void) {
    https_fx_host = saved.host;
    https_fx_event_fs = saved.event_files;
    https_fx_blob_fs = saved.blob_files;
    https_fx_clock = saved.clock;
    rng = saved.rng;
    guard = saved.guard;
    lock_taken = saved.lock_taken;
    delivery_seq = saved.delivery_seq;
    windows.next = saved.window_next;
    memcpy(&room, &saved_room, offsetof(host_room, memory));
    memcpy(room.memory, saved_room.memory, saved.memory_bytes);
    memcpy(room.scratch, saved_room.scratch, sizeof room.scratch);
    memcpy(fx_books, saved_books, sizeof fx_books);
    memcpy(&fx_secrets, &saved_secrets, sizeof fx_secrets);
    memcpy(&https_fx_store, saved_store, sizeof saved_store);
    memcpy(event_storage, saved_events, saved.event_bytes);
    memcpy(blob_storage, saved_blobs, saved.blob_bytes);
    restore_driver();
}

bool fx_stored_holds(core_str_t secret) {
    size_t events = used_storage(&https_fx_event_fs, EVENT_FILES, EVENT_DATA_BYTES);
    size_t blob_bytes = used_storage(&https_fx_blob_fs, BLOB_FILES, BLOB_DATA_BYTES);
    return fx_holds_run(event_storage, events, secret) || fx_holds_run(blob_storage, blob_bytes, secret);
}
