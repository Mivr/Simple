#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/tests/fixture.h"
#include "lib/sim/simrng/simrng.h"

enum {
    EVENT_FILES = 4,
    EVENT_DATA_BYTES = 24 * 1024 * 1024,
    EVENT_STORAGE_BYTES = EVENT_DATA_BYTES + 64 * 1024,
    MEMORY_BYTES = 1024 * 1024,
    TABLE_KINDS = 16,
    TABLE_REFS = 16,
    TABLE_INSTANCES = 2,
    SCRATCH_BYTES = 64,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 64,
    BLOCK_BYTES = 512,
    RANDOM_SEED = 17,
    FIRST_DELIVERY = 1000000
};

typedef struct host_room {
    evplan_kind kinds[TABLE_KINDS];
    evplan_ref refs[TABLE_REFS];
    evplan_instance instances[TABLE_INSTANCES];
    _Alignas(8) unsigned char memory[MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
} host_room;

sock kit_sock;
drvloop socket_kit_loop;
evhost socket_kit_host;
simclock_t socket_kit_clock;
simfs_t kit_event_fs;
plis_t kit_listener;
bool kit_wall_synced = true;
const signin_store *kit_keys;
const signin_pace *kit_pace;
bool kit_busy;
bool kit_check_states = true;
bool kit_closes_wait;
uint32_t kit_outlets;
uint32_t kit_outlets_again;

static _Alignas(16) unsigned char event_storage[EVENT_STORAGE_BYTES];
static host_room room;
static simrng_t rng;
static rawfile_guard guard;
static bool lock_taken;
static uint64_t delivery_seq;
static endpoints_rows rows;
static const evhost_wait_kind close_waits[] = {{.system = FRONT, .kind = KIND_CLOSED}};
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

static ports_wall_err_t wall_now(void *context, ports_wall_time_t *out) {
    (void)context;
    if (!kit_wall_synced) return PORTS_WALL_E_UNSYNCED;
    return simclock_wall_now(&socket_kit_clock, out);
}

static const ports_wall_ops_t wall_ops = {.now_utc = wall_now};

static bool busy_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t busy_idle(const void *self) {
    (void)self;
    return DRVLOOP_WAIT_MAX_MS;
}

static void busy_turn(void *self, const drv_turn *turn) {
    (void)self;
    (void)turn;
}

static bool busy_now(const void *self) {
    (void)self;
    return kit_busy;
}

static const endpoints_rows *rows_reader(void *context) {
    return context;
}

static const signin_store *keys_reader(void *context) {
    (void)context;
    return kit_keys;
}

static const signin_pace *pace_reader(void *context) {
    (void)context;
    return kit_pace;
}

static void fill_rows(void) {
    static const char path[] = "/mcp";
    memset(&rows, 0, sizeof rows);
    rows.endpoint_count = 1;
    memcpy(rows.endpoints[0].path, path, sizeof path - 1u);
    rows.endpoints[0].path_bytes = (uint8_t)(sizeof path - 1u);
    rows.endpoints[0].verbs = 1u;
    rows.endpoints[0].serve = ENDPOINTS_SERVE_MCP;
    rows.endpoints[0].accepted = 1u;
}

static edge_access_config edge_config(void) {
    edge_access_config config;
    memset(&config, 0, sizeof config);
    config.keys = keys_reader;
    config.endpoints = rows_reader;
    config.endpoints_context = &rows;
    config.issuer = core_str_from_cstr("https://access.club.example.test");
    config.audience = core_str_from_cstr("aud-0f1e2d3c4b5a6978");
    config.reader_client_id = core_str_from_cstr("reader-invented-01");
    config.origins[0] = core_str_from_cstr("https://app.club.example.test");
    config.origin_count = 1;
    config.mode = 1;
    return config;
}

sock_config socket_kit_config(void) {
    sock_config config;
    memset(&config, 0, sizeof config);
    config.host = &socket_kit_host;
    config.listener = &kit_listener;
    config.mono = simclock_port(&socket_kit_clock);
    config.wall = (ports_wall_t){.ops = &wall_ops, .ctx = NULL};
    config.edge = edge_config();
    config.pace = pace_reader;
    config.kinds = (sock_kinds){.system = FRONT, .received_kind = KIND_RECEIVED, .refused_kind = KIND_REFUSED,
                                .closed_kind = KIND_CLOSED};
    return config;
}

drv socket_kit_port(void) {
    return sock_driver(&kit_sock);
}

static bool outlet_deliver(void *context, const evhost_delivery *delivery) {
    (void)context;
    kit_outlets++;
    kit_outlets_again += delivery->again ? 1u : 0u;
    return drvloop_deliver(&socket_kit_loop, delivery);
}

static evhost_config host_config(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &kit_application;
    config.files = simfs_port(&kit_event_fs);
    config.file_name = (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = (ports_wall_t){.ops = &wall_ops, .ctx = NULL};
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
    config.check_states = kit_check_states;
    config.wait_kinds = kit_closes_wait ? close_waits : NULL;
    config.wait_kind_count = kit_closes_wait ? 1u : 0u;
    config.reserve_bytes = evhost_drain_bytes(&config);
    return config;
}

static bool loop_ready(void) {
    static drv drivers[2];
    static const drv_binding bindings[] = {{.system = FRONT, .kind = KIND_SEND, .driver = 1},
                                           {.system = FRONT, .kind = KIND_RECEIVED, .driver = 1},
                                           {.system = FRONT, .kind = KIND_REFUSED, .driver = 1},
                                           {.system = FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = 1}};
    drvloop_config config = {.host = &socket_kit_host, .mono = simclock_port(&socket_kit_clock), .drivers = drivers,
                             .bindings = bindings, .driver_count = 2, .binding_count = 4};
    drivers[0] = (drv){.self = NULL, .take = busy_take, .idle_ms = busy_idle, .turn = busy_turn, .busy = busy_now};
    drivers[1] = socket_kit_port();
    return drvloop_init(&socket_kit_loop, &config);
}

void socket_kit_reset(void) {
    memset(&room, 0, sizeof room);
    (void)simfs_init(&kit_event_fs, event_storage, sizeof event_storage, EVENT_FILES, EVENT_DATA_BYTES);
    simclock_init(&socket_kit_clock, FIXTURE_CLOCK_START_MS);
    simclock_wall_set(&socket_kit_clock, FIXTURE_WALL_SECONDS, 0);
    simrng_seed(&rng, RANDOM_SEED);
    fill_rows();
    kit_wall_synced = true;
    kit_keys = NULL;
    kit_pace = NULL;
    kit_closes_wait = false;
    kit_busy = false;
    kit_override = NULL;
    kit_override_len = 0;
    net_reset();
    kit_died();
}

void kit_died(void) {
    guard.poisoned = false;
    lock_taken = false;
    delivery_seq = FIRST_DELIVERY;
    memset(&socket_kit_host, 0, sizeof socket_kit_host);
    memset(&socket_kit_loop, 0, sizeof socket_kit_loop);
    memset(&kit_sock, 0, sizeof kit_sock);
    kit_outlets = 0;
    kit_outlets_again = 0;
    kit_reset_front();
    net_died();
}

bool kit_start(void) {
    static sock_config config;
    static evhost_config hosting;
    uint16_t port = 0;
    config = socket_kit_config();
    hosting = host_config();
    if (!plis_init(&kit_listener, net_sys(), NULL) || !sock_init(&kit_sock, &config) || !loop_ready()) return false;
    if (evhost_open(&socket_kit_host, &hosting, NULL) != EVHOST_OK) return false;
    return sock_listen(&kit_sock, &port);
}

bool kit_restart(void) {
    (void)simfs_revive(&kit_event_fs);
    kit_died();
    return kit_start();
}

drvloop_rc kit_turn(void) {
    return drvloop_turn(&socket_kit_loop);
}

uint32_t kit_turns(uint32_t count) {
    uint32_t good = 0;
    for (uint32_t index = 0; index < count; index++) {
        drvloop_rc result = drvloop_turn(&socket_kit_loop);
        good += result == DRVLOOP_OK || result == DRVLOOP_LOW_SPACE ? 1u : 0u;
    }
    return good;
}

uint64_t kit_starts(void) {
    return evhost_starts(&socket_kit_host);
}

uint64_t socket_kit_now(void) {
    ports_clock_t mono = simclock_port(&socket_kit_clock);
    return mono.ops->now_ms(mono.ctx);
}

void socket_kit_advance(uint64_t millis) {
    simclock_advance(&socket_kit_clock, millis);
}

uint32_t kit_queued(void) {
    return evinbox_count(&socket_kit_host.inboxes[FRONT]);
}

bool socket_kit_run(void) {
    for (uint32_t round = 0; round < 64; round++) {
        evhost_rc ran = evhost_run(&socket_kit_host, NULL);
        if (ran == EVHOST_IDLE || ran == EVHOST_LOW_SPACE) return true;
        if (ran != EVHOST_OK) return false;
    }
    return false;
}

void kit_driver_turn(uint32_t away_ms, bool accept, bool low_space) {
    drv port = socket_kit_port();
    drv_turn turn = {.wait_ms = 0, .away_ms = away_ms, .starts = kit_starts(), .accept = accept, .low_space = low_space};
    port.turn(port.self, &turn);
}

void kit_set_free_bytes(uint64_t bytes) {
    ports_kfs_t files = simfs_port(&kit_event_fs);
    core_str_t name = {.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
    size_t size = 0;
    if (bytes == UINT64_MAX) {
        (void)simfs_fault(&kit_event_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0});
        return;
    }
    (void)files.ops->read_all(files.ctx, name, NULL, 0, &size);
    (void)simfs_fault(&kit_event_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, size + bytes});
}

static bool deliver_head(ev_head head, bool again, const void *payload) {
    drv port = socket_kit_port();
    evhost_delivery delivery = {.system = FRONT, .again = again, .head = head, .payload = payload};
    return port.take(port.self, &delivery);
}

bool socket_kit_deliver(uint16_t kind, bool again, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = kind, .seq = ++delivery_seq};
    return deliver_head(head, again, payload);
}

bool kit_deliver_caused(uint16_t kind, uint64_t cause, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = kind, .seq = ++delivery_seq, .cause = cause};
    return deliver_head(head, false, payload);
}

static bool send_record(uint64_t conn, kit_span span, uint8_t last, bool again) {
    static _Alignas(8) unsigned char record[HTTP_SEND_BYTES + HTTP_SEND_TAIL_MAX];
    http_send part = {.conn = conn, .offset = span.offset, .total = span.total, .bytes = span.bytes, .last = last};
    uint32_t bytes = span.bytes > HTTP_SEND_TAIL_MAX ? HTTP_SEND_TAIL_MAX : span.bytes;
    memcpy(record, &part, sizeof part);
    kit_answer_bytes(conn, (kit_span){span.offset, span.total, bytes}, record + sizeof part);
    return socket_kit_deliver(KIND_SEND, again, record, (uint32_t)sizeof part + bytes);
}

bool kit_send_part(uint64_t conn, kit_span span, uint8_t last) {
    return send_record(conn, span, last, false);
}

bool kit_send_again(uint64_t conn, kit_span span, uint8_t last) {
    return send_record(conn, span, last, true);
}

typedef struct host_saved {
    evhost host;
    drvloop loop;
    plis_t listener;
    simfs_t files;
    simclock_t clock;
    simrng_t rng;
    rawfile_guard guard;
    front_state front;
    uint64_t delivery_seq;
    size_t storage_bytes;
    size_t memory_bytes;
    bool lock_taken;
} host_saved;

static host_saved saved;
static host_room saved_room;
static sock saved_sock;
static _Alignas(16) unsigned char saved_events[EVENT_STORAGE_BYTES];

static size_t used_storage(void) {
    ports_kfs_t port = simfs_port(&kit_event_fs);
    uint64_t free_bytes = EVENT_DATA_BYTES;
    (void)port.ops->free_bytes(port.ctx, &free_bytes);
    return simfs_storage_bytes(EVENT_FILES, 0) + (size_t)(EVENT_DATA_BYTES - free_bytes);
}

void kit_save(void) {
    static evhost_config hosting;
    hosting = host_config();
    saved.host = socket_kit_host;
    saved.loop = socket_kit_loop;
    saved.listener = kit_listener;
    saved.files = kit_event_fs;
    saved.clock = socket_kit_clock;
    saved.rng = rng;
    saved.guard = guard;
    saved.front = kit_front;
    saved.delivery_seq = delivery_seq;
    saved.lock_taken = lock_taken;
    saved.storage_bytes = used_storage();
    saved.memory_bytes = evhost_memory_bytes(&hosting);
    memcpy(&saved_room, &room, offsetof(host_room, memory) + saved.memory_bytes);
    memcpy(saved_room.scratch, room.scratch, sizeof room.scratch);
    memcpy(&saved_sock, &kit_sock, sizeof kit_sock);
    memcpy(saved_events, event_storage, saved.storage_bytes);
}

void kit_restore(void) {
    socket_kit_host = saved.host;
    socket_kit_loop = saved.loop;
    kit_listener = saved.listener;
    kit_event_fs = saved.files;
    socket_kit_clock = saved.clock;
    rng = saved.rng;
    guard = saved.guard;
    kit_front = saved.front;
    delivery_seq = saved.delivery_seq;
    lock_taken = saved.lock_taken;
    memcpy(&room, &saved_room, offsetof(host_room, memory) + saved.memory_bytes);
    memcpy(room.scratch, saved_room.scratch, sizeof room.scratch);
    memcpy(&kit_sock, &saved_sock, sizeof kit_sock);
    memcpy(event_storage, saved_events, saved.storage_bytes);
    kit_outlets = 0;
    kit_outlets_again = 0;
    kit_busy = false;
    kit_wall_synced = true;
    net_reset();
}
