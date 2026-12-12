#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/hostsim/tests/asked.h"
#include "lib/sim/hostsim/tests/wake.h"

enum {
    WAKE_ENTRIES = 7,
    WAKE_BINDINGS = 7,
    WAKE_STEP_BYTES = 1048576,
    WAKE_INBOX_BYTES = 262144,
    WAKE_INBOX_INPUTS = 4,
    WAKE_MEMORY_BYTES = 8388608,
    WAKE_SCRATCH_BYTES = 16384,
    WAKE_BLOCK_BYTES = 512,
    WAKE_GROUP_STEPS = 8,
    WAKE_TABLE_KINDS = 64,
    WAKE_TABLE_REFS = 128,
    WAKE_TABLE_INSTANCES = 8
};

typedef struct wake_desk {
    endpoints_state table;
    signin_store keys;
    uint64_t ticks;
} wake_desk;

typedef struct wake_room {
    evplan_kind kinds[WAKE_TABLE_KINDS];
    evplan_ref refs[WAKE_TABLE_REFS];
    evplan_instance instances[WAKE_TABLE_INSTANCES];
    _Alignas(16) unsigned char scratch[WAKE_SCRATCH_BYTES];
    _Alignas(16) unsigned char memory[WAKE_MEMORY_BYTES];
} wake_room;

hostsim wake_sim;
wake_plan wake_given;

static wake_room room;
static evhost_config hosting;
static root_config wake_root;
static wake_desk desk_state;
static const wake_desk desk_initial = {
    .table = {.rows = {.endpoint_count = 1,
                       .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                                      .accepted = 1}}}}};

static const ev_entry *const desk_entries[WAKE_ENTRIES] = {
    &clock_tick_entry,  &clock_wake_entry, &http_received_entry, &http_refused_entry,
    &http_closed_entry, &http_send_entry,  &signin_issuer_entry};
static const ev_catalog *const desk_libraries[] = {&clock_library, &http_library, &signin_library};
static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                        .entry_count = WAKE_ENTRIES, .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};

static void emit_wake(ev_out *out, uint32_t from_s) {
    clock_wake wake = {.after_s = wake_given.after_s, .from_s = from_s};
    unsigned char *bytes = ev_reserve(out, WAKE_WAKE, sizeof wake);
    if (bytes == NULL) return;
    memcpy(bytes, &wake, sizeof wake);
    ev_commit(out);
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick tick;
    bool wanted;
    (void)view;
    (void)head;
    memcpy(&tick, payload, sizeof tick);
    if (wake_given.refuse && tick.at_s == wake_given.refuse_at_s) {
        (void)ev_reserve(out, WAKE_WAKE, sizeof(clock_wake));
        return;
    }
    wanted = wake_given.every_tick || tick.at_s == 1u;
    if (wake_given.after_s != 0 && tick.at_s != 0 && wanted) emit_wake(out, tick.at_s);
}

static void count_fold(void *state, const ev_head *head, const unsigned char *payload) {
    uint64_t ticks;
    (void)payload;
    if (head->kind != WAKE_TICK) return;
    memcpy(&ticks, state, sizeof ticks);
    ticks++;
    memcpy(state, &ticks, sizeof ticks);
}

static const ev_emit tick_emits[] = {{.kind = WAKE_WAKE, .most = 1, .entry = &clock_wake_entry}};

static const ev_handler desk_handlers[] = {{.kind = WAKE_TICK, .least = sizeof(clock_tick),
                                            .entry = &clock_tick_entry, .handle = on_tick, .emits = tick_emits,
                                            .emit_count = 1}};

static const ev_fold desk_folds[] = {
    {.kind = WAKE_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = count_fold},
    {.kind = WAKE_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = count_fold},
    {.kind = WAKE_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = count_fold},
    {.kind = WAKE_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = count_fold},
    {.kind = WAKE_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = count_fold},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.table", .offset = offsetof(wake_desk, table), .bytes = sizeof(endpoints_state)},
    {.name = "desk.keys", .offset = offsetof(wake_desk, keys), .bytes = sizeof(signin_store)},
    {.name = "desk.count", .offset = offsetof(wake_desk, ticks), .bytes = sizeof(uint64_t), .folds = desk_folds,
     .fold_count = sizeof desk_folds / sizeof desk_folds[0]},
};

static const ev_module desk_module = {.name = "desk.wake", .handlers = desk_handlers, .handler_count = 1,
                                      .selectors = desk_selectors,
                                      .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
                                      .state_bytes = sizeof(wake_desk)};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &desk_state, .initial = &desk_initial, .state_bytes = sizeof desk_state},
    {.module = &asked_module, .state = &asked_desk, .state_bytes = sizeof asked_desk}};

static const ev_subsystem front_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = sizeof desk_instances / sizeof desk_instances[0]}};

static const ev_kind_ref front_inputs[] = {
    {.kind = WAKE_TICK, .entry = &clock_tick_entry},      {.kind = WAKE_RECEIVED, .entry = &http_received_entry},
    {.kind = WAKE_REFUSED, .entry = &http_refused_entry}, {.kind = WAKE_CLOSED, .entry = &http_closed_entry},
    {.kind = WAKE_ISSUER, .entry = &signin_issuer_entry}};

static const ev_kind_ref front_outlets[] = {{.kind = WAKE_SEND, .entry = &http_send_entry},
                                            {.kind = WAKE_RECEIVED, .entry = &http_received_entry},
                                            {.kind = WAKE_REFUSED, .entry = &http_refused_entry},
                                            {.kind = WAKE_WAKE, .entry = &clock_wake_entry}};

static const ev_system front_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0], .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0], .step_bytes = WAKE_STEP_BYTES,
    .inbox_bytes = WAKE_INBOX_BYTES, .inbox_inputs = WAKE_INBOX_INPUTS};

static const ev_system *const wake_systems[] = {&front_system};

static const ev_application wake_application = {.name = "wakedemo", .systems = wake_systems, .system_count = 1};

static const root_binding wake_bindings[WAKE_BINDINGS] = {
    {.system = 0, .kind = WAKE_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = WAKE_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = WAKE_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = WAKE_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = WAKE_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK}};

static void hosting_init(void) {
    memset(&hosting, 0, sizeof hosting);
    hosting.application = &wake_application;
    hosting.tables = (evplan_tables){room.kinds, WAKE_TABLE_KINDS, room.refs, WAKE_TABLE_REFS, room.instances,
                                     WAKE_TABLE_INSTANCES};
    hosting.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    hosting.scratch = room.scratch;
    hosting.scratch_bytes = sizeof room.scratch;
    hosting.group_bytes = WAKE_STEP_BYTES;
    hosting.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    hosting.block_bytes = WAKE_BLOCK_BYTES;
    hosting.group_steps = WAKE_GROUP_STEPS;
}

bool wake_init(void) {
    hostsim_config config = {.root = &wake_root};
    hosting_init();
    wake_root = (root_config){.host = &hosting, .program = "wakedemo", .bindings = wake_bindings,
                              .binding_count = WAKE_BINDINGS, .front = 0, .issuer_kind = WAKE_ISSUER,
                              .keys_selector = "desk.keys", .endpoints_selector = "desk.table",
                              .clock_mode = wake_given.asked ? DRVCLOCK_ASKED : DRVCLOCK_DENSE};
    memset(&desk_state, 0, sizeof desk_state);
    memset(&asked_desk, 0, sizeof asked_desk);
    if (evhost_memory_bytes(&hosting) > sizeof room.memory) return false;
    return hostsim_init(&wake_sim, &config);
}

uint64_t wake_ticks(void) {
    return desk_state.ticks;
}
