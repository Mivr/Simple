#include "systems/front/system/tests/front_rig.h"

#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_complete.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/front/system/tests/front_standin.h"

enum {
    DATA_BYTES = 32 * 1024 * 1024,
    FILES = 8,
    MEMORY_BYTES = 24 * 1024 * 1024,
    SCRATCH_BYTES = 2 * 1024 * 1024,
    KINDS = 512,
    REFS = 1024,
    INSTANCES = 32,
    BLOCK_BYTES = 512,
    GROUP_STEPS = 8,
    REFUSAL_LIMIT = 8,
    BODY_ROOM = 4096,
    IDLE_LIMIT = 400,
    DECLARING_TICKS = 30
};

const char rig_call_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"people\","
                             "\"arguments\":{\"action\":\"list\"}}}";
const char rig_refuse_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"people\","
                               "\"arguments\":{\"action\":\"list\",\"note\":\"refuse\"}}}";

const char rig_notify_body[] = "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"notifications\","
                                "\"arguments\":{\"action\":\"list\"}}}";
const char rig_mark_body[] = "{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"tools/call\",\"params\":{\"name\":\"notifications\","
                             "\"arguments\":{\"action\":\"mark_done\",\"notification_id\":1}}}";

static const ev_catalog *const filler_libraries[] = {&clock_library};
static const ev_entry *const filler_entries[] = {&clock_tick_entry};
static const ev_catalog filler_catalog = {.name = "filler.idle", .scope = 1, .entries = filler_entries,
                                          .entry_count = 1, .libraries = filler_libraries, .library_count = 1};
static void emit_nothing(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_emit raiser_emits[] = {
    {.kind = PEOPLE_ADDED, .most = 1, .entry = &people_added_entry},
    {.kind = PEOPLE_NAMED, .most = 1, .entry = &people_named_entry},
    {.kind = PEOPLE_EMAIL_SET, .most = 1, .entry = &people_email_set_entry},
    {.kind = PEOPLE_REMOVED, .most = 1, .entry = &people_removed_entry},
    {.kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS, .most = 1, .entry = &notify_raise_entry},
};

static const ev_handler raiser_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = emit_nothing,
     .emits = raiser_emits, .emit_count = sizeof raiser_emits / sizeof raiser_emits[0]},
    {.kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3, .least = sizeof(call_request), .entry = &call_request_2_entry,
     .handle = emit_nothing},
};

static const ev_module raiser_module = {.name = "people.raiser", .handlers = raiser_handlers, .handler_count = 2};
static const ev_instance raiser_instances[] = {{.module = &raiser_module}};

static const ev_subsystem raiser_subsystems[] = {{.name = "idle", .catalog = &filler_catalog},
                                                 {.name = "people", .catalog = &people_catalog,
                                                  .instances = raiser_instances, .instance_count = 1}};
static const ev_entry *const raiser_foreign_entries[] = {&notify_raise_entry, &notify_opened_entry, &notify_rejected_entry,
                                                         &call_request_2_entry};
static const ev_catalog raiser_foreign = {.name = "rig.foreign", .scope = EV_SCOPE_FOREIGN, .entries = raiser_foreign_entries,
                                          .entry_count = sizeof raiser_foreign_entries / sizeof raiser_foreign_entries[0]};
static const ev_kind_ref raiser_outlets[] = {{EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1, &notify_opened_entry},
                                             {EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2, &notify_rejected_entry}};
static const ev_system money_system = {.name = "money", .subsystems = raiser_subsystems, .subsystem_count = 2,
                                       .foreign = &raiser_foreign, .outlets = raiser_outlets, .outlet_count = 2,
                                       .step_bytes = 524288};
static const ev_entry *const outside_foreign_entries[] = {&call_request_3_entry};
static const ev_catalog outside_foreign = {.name = "rigout.foreign", .scope = EV_SCOPE_FOREIGN,
                                           .entries = outside_foreign_entries, .entry_count = 1};
static const ev_handler receiver_handlers[] = {
    {.kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS, .least = sizeof(call_request), .entry = &call_request_3_entry,
     .handle = emit_nothing},
};

static const ev_module receiver_module = {.name = "idle.receiver", .handlers = receiver_handlers, .handler_count = 1};
static const ev_instance receiver_instances[] = {{.module = &receiver_module}};
static const ev_subsystem outside_subsystems[] = {{.name = "idle", .catalog = &filler_catalog,
                                                   .instances = receiver_instances, .instance_count = 1}};
static const ev_system outside_system = {.name = "outside", .subsystems = outside_subsystems, .subsystem_count = 1,
                                         .foreign = &outside_foreign, .step_bytes = 524288};

static const ev_system *const rig_systems[RIG_SYSTEMS] = {&rig_standin_system, &money_system, &outside_system,
                                                          &front_system};

static const ev_route rig_routes[] = {
    {.from = RIG_FRONT, .from_kind = MCP_CALL_REQUEST_1, .into = RIG_STANDIN, .into_kind = STANDIN_FOREIGN_REQUEST,
     .entry = &call_request_1_entry},
    {.from = RIG_FRONT, .from_kind = MCP_CALL_REQUEST_2, .into = RIG_MONEY, .into_kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3,
     .entry = &call_request_2_entry},
    {.from = RIG_FRONT, .from_kind = MCP_CALL_REQUEST_3, .into = RIG_OUTSIDE, .into_kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
     .entry = &call_request_3_entry},
    {.from = RIG_FRONT, .from_kind = MCP_ENDPOINTS_VERDICT, .into = RIG_STANDIN, .into_kind = STANDIN_FOREIGN_VERDICT,
     .entry = &endpoints_verdict_entry},
    {.from = RIG_STANDIN, .from_kind = STANDIN_CALL_REPLY, .into = RIG_FRONT, .into_kind = MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = RIG_STANDIN, .from_kind = STANDIN_DECLARE_ROW, .into = RIG_FRONT, .into_kind = MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = RIG_STANDIN, .from_kind = STANDIN_CALLER_KNOWN, .into = RIG_FRONT, .into_kind = MCP_CALLER_KNOWN,
     .entry = &caller_known_entry},
    {.from = RIG_MONEY, .from_kind = PEOPLE_ADDED, .into = RIG_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_ADDED,
     .entry = &people_added_entry},
    {.from = RIG_MONEY, .from_kind = PEOPLE_NAMED, .into = RIG_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_NAMED,
     .entry = &people_named_entry},
    {.from = RIG_MONEY, .from_kind = PEOPLE_EMAIL_SET, .into = RIG_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_EMAIL_SET,
     .entry = &people_email_set_entry},
    {.from = RIG_MONEY, .from_kind = PEOPLE_REMOVED, .into = RIG_FRONT, .into_kind = FRONT_FOREIGN_PEOPLE_REMOVED,
     .entry = &people_removed_entry},
    {.from = RIG_MONEY, .from_kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS, .into = RIG_FRONT, .into_kind = NOTIFY_RAISE,
     .entry = &notify_raise_entry},
    {.from = RIG_FRONT, .from_kind = NOTIFY_OPENED, .into = RIG_MONEY, .into_kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
     .entry = &notify_opened_entry},
    {.from = RIG_FRONT, .from_kind = NOTIFY_REJECTED, .into = RIG_MONEY, .into_kind = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
     .entry = &notify_rejected_entry},
};

const ev_application rig_application = {.name = "rig", .systems = rig_systems, .system_count = RIG_SYSTEMS,
                                         .routes = rig_routes, .route_count = sizeof rig_routes / sizeof rig_routes[0]};

typedef struct rig_lock {
    bool held;
} rig_lock;

static _Alignas(16) unsigned char fs_storage[DATA_BYTES + 65536];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static simfs_t files;
static simclock_t clock_sim;
static simrng_t random_sim;
static rig_lock lock_state;
static rawfile_guard guard;
static evhost host;
static rig_part parts[RIG_PARTS_MAX];
static uint32_t part_count;
static unsigned char arena[RIG_ANSWER_MAX];
static uint32_t arena_used;
static const char file_name[] = "events";
static const char lock_key[] = "events.lock";

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    rig_lock *lock = context;
    (void)key;
    (void)deadline;
    if (lock->held) return PORTS_LOCK_E_HELD;
    lock->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    rig_lock *lock = context;
    lock->held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const rig_lock *lock = context;
    return lock->held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static void keep_part(const evhost_delivery *delivery) {
    http_send send;
    memcpy(&send, delivery->payload, sizeof send);
    if (part_count >= RIG_PARTS_MAX || send.bytes > RIG_ANSWER_MAX - arena_used) return;
    memcpy(arena + arena_used, delivery->payload + sizeof send, send.bytes);
    parts[part_count] = (rig_part){.conn = send.conn, .offset = arena_used, .bytes = send.bytes, .last = send.last};
    arena_used += send.bytes;
    part_count++;
}

static bool deliver(void *context, const evhost_delivery *delivery) {
    (void)context;
    if (delivery->system != RIG_FRONT) return true;
    if (delivery->head.kind == MCP_HTTP_SEND) keep_part(delivery);
    return true;
}

static evhost_config make_config(const ev_application *application) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = application;
    config.files = simfs_port(&files);
    config.file_name = (core_str_t){.ptr = file_name, .len = sizeof file_name - 1u};
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = &lock_state};
    config.lock_key = (core_str_t){.ptr = lock_key, .len = sizeof lock_key - 1u};
    config.wall = simclock_wall_port(&clock_sim);
    config.random = simrng_port(&random_sim);
    config.outlet = (evhost_outlet){.context = NULL, .deliver = deliver};
    config.guard = &guard;
    config.tables = (evplan_tables){kinds, KINDS, refs, REFS, instances, INSTANCES};
    config.memory = (evhost_memory){.bytes = memory, .size = sizeof memory};
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.group_bytes = front_system.step_bytes;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = BLOCK_BYTES;
    config.group_steps = GROUP_STEPS;
    config.refusal_limit = REFUSAL_LIMIT;
    config.reserve_bytes = (uint64_t)front_system.inbox_inputs * front_system.step_bytes +
                           (uint64_t)rig_standin_system.inbox_inputs * rig_standin_system.step_bytes;
    return config;
}

evhost_rc rig_run_idle(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t count = 0; count < IDLE_LIMIT && result == EVHOST_OK; count++) {
        result = evhost_run(&host, NULL);
        simclock_advance(&clock_sim, 1);
    }
    return result == EVHOST_IDLE ? EVHOST_OK : result;
}

bool rig_declared(void) {
    return endpoints_complete(rig_state(RIG_FRONT, "endpoints.table"), rig_state(RIG_FRONT, "declare.table"));
}

static bool send_rows(void) {
    uint32_t ticks = 0;
    return rig_rest_until_declared(&ticks);
}

bool rig_open_as(const ev_application *application, bool declared) {
    evhost_config config = make_config(application);
    memset(&host, 0, sizeof host);
    memset(&lock_state, 0, sizeof lock_state);
    guard.poisoned = false;
    part_count = 0;
    arena_used = 0;
    if (!simfs_init(&files, fs_storage, sizeof fs_storage, FILES, DATA_BYTES)) return false;
    simclock_init(&clock_sim, 1);
    simclock_wall_set(&clock_sim, 1700000000, 0);
    simrng_seed(&random_sim, 5);
    if (evhost_open(&host, &config, NULL) != EVHOST_OK) return false;
    if (rig_run_idle() != EVHOST_OK) return false;
    return !declared || send_rows();
}

bool rig_open(void) {
    return rig_open_as(&rig_application, true);
}

bool rig_reopen(const ev_application *application) {
    evhost_config config = make_config(application);
    evhost_close(&host);
    memset(&host, 0, sizeof host);
    memset(&lock_state, 0, sizeof lock_state);
    guard.poisoned = false;
    if (evhost_open(&host, &config, NULL) != EVHOST_OK) return false;
    return rig_run_idle() == EVHOST_OK;
}

bool rig_rest_until_declared(uint32_t *ticks) {
    *ticks = 0;
    while (*ticks < DECLARING_TICKS && !rig_declared()) {
        if (rig_push_tick() != EVHOST_OK || rig_run_idle() != EVHOST_OK) return false;
        (*ticks)++;
    }
    return rig_declared();
}

void rig_close(void) {
    evhost_close(&host);
}

evhost *rig_host(void) {
    return &host;
}

static uint32_t pack_call(unsigned char *payload, uint64_t conn, const char *body) {
    static const char path[] = "/mcp";
    static const char kid[] = "kid-invented";
    static const char email[] = "member@example.test";
    http_received fixed;
    uint32_t used = sizeof fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = conn;
    fixed.check = (caller_check){.present = 1, .checked = 1, .mode = 1, .identity = 1};
    fixed.path_bytes = sizeof path - 1u;
    fixed.kid_bytes = sizeof kid - 1u;
    fixed.email_bytes = sizeof email - 1u;
    fixed.body_bytes = (uint32_t)strlen(body);
    fixed.verb = 1;
    memcpy(payload, &fixed, sizeof fixed);
    memcpy(payload + used, path, fixed.path_bytes);
    used += fixed.path_bytes;
    memcpy(payload + used, kid, fixed.kid_bytes);
    used += fixed.kid_bytes;
    memcpy(payload + used, email, fixed.email_bytes);
    used += fixed.email_bytes;
    memcpy(payload + used, body, fixed.body_bytes);
    return used + fixed.body_bytes;
}

evhost_rc rig_push_call(uint64_t conn, const char *body) {
    static _Alignas(8) unsigned char payload[BODY_ROOM];
    uint32_t length = 0;
    evhost_input input;
    if (strlen(body) + 256u > sizeof payload) return EVHOST_ARG;
    length = pack_call(payload, conn, body);
    input = (evhost_input){.system = RIG_FRONT, .kind = MCP_HTTP_RECEIVED, .len = length, .payload = payload};
    return evhost_push(&host, &input);
}

evhost_rc rig_push_tick(void) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    evhost_input input = {.system = RIG_FRONT, .kind = MCP_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
    evhost_input standin = {.system = RIG_STANDIN, .kind = STANDIN_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
    evhost_rc result = evhost_push(&host, &input);
    return result == EVHOST_OK ? evhost_push(&host, &standin) : result;
}

uint32_t rig_parts_of(uint64_t conn, uint32_t *last_count) {
    uint32_t found = 0;
    uint32_t last = 0;
    for (uint32_t index = 0; index < part_count; index++) {
        if (parts[index].conn != conn) continue;
        found++;
        last += parts[index].last;
    }
    if (last_count != NULL) *last_count = last;
    return found;
}

uint32_t rig_answer_of(uint64_t conn, char *text, uint32_t room) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < part_count; index++) {
        if (parts[index].conn != conn || parts[index].bytes > room - used) continue;
        memcpy(text + used, arena + parts[index].offset, parts[index].bytes);
        used += parts[index].bytes;
    }
    return used;
}

const void *rig_state(uint16_t system, const char *selector) {
    uint16_t index = evhost_selector(&host, system, selector);
    uint32_t bytes = 0;
    if (index == EVHOST_NONE) return NULL;
    return evhost_state(&host, system, index, &bytes);
}

uint32_t rig_open_calls(void) {
    const mcpserve_calls *calls = rig_state(RIG_FRONT, "mcpserve.calls");
    uint32_t used = 0;
    for (uint32_t index = 0; calls != NULL && index < MCPSERVE_CALLS_MAX; index++) used += calls->calls[index].used == 1u;
    return used;
}
