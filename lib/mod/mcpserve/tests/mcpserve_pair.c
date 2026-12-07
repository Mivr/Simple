#include "lib/mod/mcpserve/tests/mcpserve_pair.h"

#include <string.h>

#include "lib/mod/http/http.h"

enum { PAIR_AREA = 524288, PAIR_JOURNAL = 2097152, PAIR_STEP = 524288, PAIR_ROOM = 65536, PAIR_DIRECTORY = 18448, PAIR_KITS = 2 };

typedef struct pair_directory {
    unsigned char bytes[PAIR_DIRECTORY];
} pair_directory;

static const char *const pair_paths[PAIR_PATHS] = {"/mcp", "/mcp/", "/static", "/other", ""};
static const uint8_t pair_verbs[PAIR_VERBS] = {0, 1, 2, 3, 8};
static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";
static const char call_body[] = "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":"
                                "\"tally\",\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char notice_body[] = "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}";
static const char *const pair_bodies[PAIR_BODIES] = {list_body, call_body, notice_body};
static const declare_endpoint wide_endpoints[] = {{.path = "/mcp", .verbs = 3, .serve = 1}};
static const declare_family owed_families[] = {{.name = "lamps", .title = "Lamps", .summary = "Lamps.", .order = 9}};
static const declare_table pair_fronts[PAIR_FRONTS] = {
    {0},
    {.families = owed_families, .family_count = 1},
    {.endpoints = wide_endpoints, .endpoint_count = 1},
};

static _Alignas(8) unsigned char served_area[PAIR_AREA];
static _Alignas(8) unsigned char routed_area[PAIR_AREA];
static _Alignas(8) unsigned char served_journal[PAIR_JOURNAL];
static _Alignas(8) unsigned char routed_journal[PAIR_JOURNAL];
static _Alignas(16) unsigned char served_scratch[sizeof(mcpserve_scratch)];
static _Alignas(16) unsigned char routed_scratch[sizeof(mcpserve_scratch)];
static _Alignas(8) unsigned char pair_room[PAIR_ROOM];
static endpoints_state table_now;
static endpoints_state table_first;
static endpoints_rows variant_rows[PAIR_TABLES];
static declare_table front_now;
static pair_directory directory_now;
static mcpserve_state serve_now;
static evtest_kit served_kit;
static evtest_kit routed_kit;

static const ev_selector table_selectors[] = {{.name = "endpoints.table", .offset = 0, .bytes = sizeof(endpoints_state)}};
static const ev_module table_module = {.name = "endpoints.table", .selectors = table_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(endpoints_state)};
static const ev_selector front_selectors[] = {{.name = "declare.table", .offset = 0, .bytes = sizeof(declare_table)}};
static const ev_module front_module = {.name = "declare.rows", .selectors = front_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(declare_table)};
static const ev_selector directory_selectors[] = {{.name = "caller.emails", .offset = 0, .bytes = PAIR_DIRECTORY}};
static const ev_module directory_module = {.name = "caller.directory", .selectors = directory_selectors,
                                           .selector_count = 1, .state_bytes = PAIR_DIRECTORY};
static const ev_bind serve_binds[] = {{MCPSERVE_ENVELOPE_SLOT_FIRST, BENCH_REQUEST_1},
                                      {MCPSERVE_ENVELOPE_SLOT_FIRST + 1, BENCH_REQUEST_2}};

static const ev_instance pair_instances[] = {
    {.module = &table_module, .state = &table_now, .initial = &table_first, .state_bytes = sizeof table_now},
    {.module = &front_module, .state = &front_now, .state_bytes = sizeof front_now},
    {.module = &directory_module, .state = &directory_now, .state_bytes = sizeof directory_now},
    {.module = &mcpserve_module, .state = &serve_now, .state_bytes = sizeof serve_now, .binds = serve_binds,
     .bind_count = 2},
    {.module = &http_module},
};

static const ev_kind_ref pair_inputs[] = {{BENCH_RECEIVED, &http_received_entry}};

static ev_subsystem pair_subsystem = {.name = "mcp", .instances = pair_instances, .instance_count = 5};

static bool open_one(evtest_kit *kit, const char *module, unsigned char *area, unsigned char *journal) {
    evtest_config config = {.system_name = "bench", .subsystem = &pair_subsystem, .module = module, .area = area,
                            .area_bytes = PAIR_AREA, .scratch = kit == &served_kit ? served_scratch : routed_scratch,
                            .scratch_bytes = sizeof served_scratch, .system_number = BENCH_FRONT};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = PAIR_JOURNAL, .step_bytes = PAIR_STEP,
                               .inputs = pair_inputs, .input_count = 1};
    if (evtest_kit_open(kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(kit, 1, bench_t0) == EVTEST_OK;
}

static void table_of(uint8_t table) {
    if (table == 1u) table_first.rows.endpoints[0].serve = 2;
    if (table == 2u) table_first.rows.endpoint_count = 0;
    if (table == 3u) table_first.rows.endpoints[0].verbs = 2;
    if (table != 4u) return;
    menu_endpoint(&table_first, 1, "/static", 2);
    table_first.rows.endpoints[1].serve = 2;
}

enum { DIRECT_RESERVE = 524288, DIRECT_SLOTS = 64 };

typedef struct direct_book {
    uint32_t reserves;
    uint32_t commits;
} direct_book;

static _Alignas(16) unsigned char direct_scratch[sizeof(mcpserve_scratch)];
static _Alignas(8) unsigned char direct_reserved[DIRECT_RESERVE];
static _Alignas(8) unsigned char direct_payload[PAIR_ROOM];
static _Alignas(8) unsigned char direct_directory[PAIR_DIRECTORY];
static endpoints_state direct_table;
static mcpserve_calls direct_calls;
static uint16_t direct_slots[DIRECT_SLOTS];

static bool pair_opened;
static endpoints_state *tables_in[PAIR_KITS];
static declare_table *fronts_in[PAIR_KITS];

static void build_variants(void) {
    for (uint8_t table = 0; table < PAIR_TABLES; table++) {
        menu_default(&table_first);
        table_of(table);
        memcpy(&variant_rows[table], &table_first.rows, sizeof variant_rows[table]);
    }
    menu_default(&table_first);
}

static bool open_both(void) {
    uint32_t bytes = 0;
    pair_subsystem.catalog = bench_catalog_of();
    build_variants();
    menu_default(&direct_table);
    for (uint16_t slot = 0; slot < DIRECT_SLOTS; slot++) direct_slots[slot] = (uint16_t)(BENCH_TICK + 64u + slot);
    if (!open_one(&served_kit, "mcpserve.serve", served_area, served_journal)) return false;
    if (!open_one(&routed_kit, "http.route", routed_area, routed_journal)) return false;
    for (uint32_t kit = 0; kit < PAIR_KITS; kit++) {
        evtest *bench = kit == 0u ? &served_kit.bench : &routed_kit.bench;
        tables_in[kit] = (endpoints_state *)(uintptr_t)evtest_state(bench, "endpoints.table", &bytes);
        if (tables_in[kit] == NULL || bytes != sizeof(endpoints_state)) return false;
        fronts_in[kit] = (declare_table *)(uintptr_t)evtest_state(bench, "declare.table", &bytes);
        if (fronts_in[kit] == NULL || bytes != sizeof(declare_table)) return false;
    }
    return true;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    direct_book *book = out->host;
    (void)kind;
    book->reserves++;
    return len <= sizeof direct_reserved ? direct_reserved : NULL;
}

static void direct_commit(ev_out *out) {
    direct_book *book = out->host;
    book->commits++;
}

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof direct_scratch;
    return direct_scratch;
}

static const ev_handler *received_of(const ev_module *module) {
    for (uint16_t index = 0; index < module->handler_count; index++) {
        if (module->handlers[index].entry == &http_received_entry) return &module->handlers[index];
    }
    return NULL;
}

static uint32_t direct_run(const ev_module *module, const ev_view *view, const ev_head *head) {
    direct_book book = {0, 0};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch_of, .host = &book};
    const ev_handler *handler = received_of(module);
    if (handler == NULL) return UINT32_MAX;
    memcpy(direct_payload, pair_room, head->len);
    handler->handle(view, head, direct_payload, &out);
    return book.commits;
}

bool pair_open(uint8_t front, uint8_t table) {
    if (!pair_opened && !open_both()) return false;
    pair_opened = true;
    for (uint32_t kit = 0; kit < PAIR_KITS; kit++) {
        memcpy(&tables_in[kit]->rows, &variant_rows[table % PAIR_TABLES], sizeof(endpoints_rows));
        memcpy(fronts_in[kit], &pair_fronts[front % PAIR_FRONTS], sizeof(declare_table));
    }
    return true;
}

static uint32_t pack(const pair_state *state) {
    bench_http http = mcpserve_bench_call(7, "member@example.test", pair_bodies[state->body % PAIR_BODIES]);
    http.path = pair_paths[state->path % PAIR_PATHS];
    http.verb = pair_verbs[state->verb % PAIR_VERBS];
    return bench_pack(&http, pair_room, sizeof pair_room);
}

static void deliver_to(evtest_kit *kit, const evtest_event *event, uint32_t *outputs, evtest_rc *result) {
    *result = evtest_kit_deliver(kit, event);
    *outputs = *result == EVTEST_OK ? evtest_output_count(&kit->bench) : 0u;
}

bool pair_deliver(const pair_state *state, pair_outcome *outcome) {
    evtest_event event = {.kind = BENCH_RECEIVED, .payload = pair_room, .stored = state->stored % PAIR_STORES == 1u};
    event.len = pack(state);
    event.time_us = state->time % PAIR_TIMES == 0u ? bench_t0 : INT64_MIN;
    if (event.len == 0u) return false;
    deliver_to(&served_kit, &event, &outcome->served, &outcome->served_rc);
    deliver_to(&routed_kit, &event, &outcome->routed, &outcome->routed_rc);
    return true;
}

static bool verb_in_range(const pair_state *state) {
    uint8_t verb = pair_verbs[state->verb % PAIR_VERBS];
    return verb >= 1u && verb <= HTTP_VERB_MAX;
}

bool pair_exactly_one(const pair_state *state) {
    pair_outcome outcome = {0, 0, EVTEST_OK, EVTEST_OK};
    bool refused = state->stored % PAIR_STORES == 0u && !verb_in_range(state);
    if (!pair_deliver(state, &outcome)) return false;
    if (refused) return outcome.served_rc == EVTEST_INVALID && outcome.routed_rc == EVTEST_INVALID;
    if (outcome.served_rc != EVTEST_OK || outcome.routed_rc != EVTEST_OK) return false;
    return (outcome.routed > 0u) != (outcome.served > 0u);
}

static bool direct_answers(const pair_state *state, pair_outcome *outcome) {
    const declare_table *front = &pair_fronts[state->front % PAIR_FRONTS];
    ev_view_read served_reads[4] = {{&direct_table, sizeof direct_table, 0}, {direct_directory, PAIR_DIRECTORY, 0},
                                    {&direct_calls, sizeof direct_calls, 0}, {front, sizeof(declare_table), 0}};
    ev_view_read routed_reads[2] = {{&direct_table, sizeof direct_table, 0}, {front, sizeof(declare_table), 0}};
    ev_view view = {.reads = served_reads, .slots = direct_slots, .read_count = 4, .slot_count = DIRECT_SLOTS,
                    .system = BENCH_FRONT, .base = BENCH_TICK};
    ev_head head = {.len = pack(state), .kind = BENCH_RECEIVED, .seq = 1};
    head.time_us = state->time % PAIR_TIMES == 0u ? bench_t0 : INT64_MIN;
    if (head.len == 0u || !pair_opened) return false;
    view.tail = pair_room + sizeof(http_received);
    view.tail_bytes = head.len - (uint32_t)sizeof(http_received);
    memcpy(&direct_table.rows, &variant_rows[state->table % PAIR_TABLES], sizeof direct_table.rows);
    outcome->served = direct_run(&mcpserve_module, &view, &head);
    view.reads = routed_reads;
    view.read_count = 2;
    outcome->routed = direct_run(&http_module, &view, &head);
    return outcome->served != UINT32_MAX && outcome->routed != UINT32_MAX;
}

bool pair_direct_exactly_one(const pair_state *state) {
    pair_outcome outcome = {0, 0, EVTEST_OK, EVTEST_OK};
    if (state->stored % PAIR_STORES == 0u && !verb_in_range(state)) return true;
    if (!direct_answers(state, &outcome)) return false;
    return (outcome.routed > 0u) != (outcome.served > 0u);
}

pair_state pair_state_of(const uint8_t *bytes) {
    pair_state state = {(uint8_t)(bytes[0] % PAIR_FRONTS), (uint8_t)(bytes[1] % PAIR_TABLES),
                        (uint8_t)(bytes[2] % PAIR_PATHS),  (uint8_t)(bytes[3] % PAIR_VERBS),
                        (uint8_t)(bytes[4] % PAIR_TIMES),  (uint8_t)(bytes[5] % PAIR_STORES),
                        (uint8_t)(bytes[6] % PAIR_BODIES), 0};
    return state;
}

pair_state pair_state_at(uint32_t index) {
    uint8_t bytes[PAIR_CHOICES];
    uint32_t rest = index;
    static const uint8_t radix[PAIR_CHOICES] = {PAIR_BODIES, PAIR_STORES, PAIR_TIMES, PAIR_VERBS,
                                                PAIR_PATHS,  PAIR_TABLES, PAIR_FRONTS};
    for (uint32_t place = 0; place < PAIR_CHOICES; place++) {
        bytes[PAIR_CHOICES - 1u - place] = (uint8_t)(rest % radix[place]);
        rest /= radix[place];
    }
    return pair_state_of(bytes);
}
