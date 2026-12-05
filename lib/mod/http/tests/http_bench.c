#include "lib/mod/http/tests/http_bench.h"

#include <string.h>

enum { BENCH_AREA_BYTES = 131072, BENCH_JOURNAL_BYTES = 8388608, BENCH_SEND_MAX = HTTP_SEND_BYTES + 512 };

static const ev_selector table_selectors[] = {
    {.name = "endpoints.table", .offset = 0, .bytes = sizeof(endpoints_state)},
};

static const ev_module table_module = {
    .name = "endpoints.table",
    .selectors = table_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(endpoints_state),
};

static const ev_selector front_selectors[] = {
    {.name = "declare.table", .offset = 0, .bytes = sizeof(declare_table)},
};

static const ev_module front_module = {
    .name = "declare.rows",
    .selectors = front_selectors,
    .selector_count = 1,
    .state_bytes = sizeof(declare_table),
};

static const declare_table bench_owed_nothing;
static declare_table bench_front;
static endpoints_state bench_table;
static endpoints_state bench_initial;
static endpoints_state bench_scene;
static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(16) unsigned char bench_scratch[sizeof(http_route_scratch)];
static _Alignas(8) unsigned char bench_payload[HTTP_BENCH_TAIL_BYTES];
static _Alignas(8) unsigned char bench_expected[BENCH_SEND_MAX];
static evtest_kit bench_kit;

static const ev_instance bench_instances[] = {
    {.module = &table_module, .state = &bench_table, .initial = &bench_initial, .state_bytes = sizeof bench_table},
    {.module = &front_module, .state = &bench_front, .initial = &bench_owed_nothing, .state_bytes = sizeof bench_front},
    {.module = &http_module, .state = NULL, .state_bytes = 0},
};

static const ev_entry *const bench_entries[] = {&http_received_entry, &http_refused_entry, &http_closed_entry,
                                                &http_send_entry, &endpoints_verdict_entry, &declare_row_entry};
static const ev_catalog *const bench_libraries[] = {&http_library, &endpoints_library, &declare_library};

static const ev_catalog bench_catalog = {.name = "demo.mcp", .scope = 1, .entries = bench_entries, .entry_count = 6,
                                         .libraries = bench_libraries, .library_count = 3};

static const ev_subsystem bench_subsystem = {
    .name = "mcp", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 3};

static const ev_kind_ref bench_inputs[] = {
    {.kind = HTTP_BENCH_RECEIVED_KIND, .entry = &http_received_entry},
    {.kind = HTTP_BENCH_REFUSED_KIND, .entry = &http_refused_entry},
};

bool http_bench_open(void) {
    evtest_config config = {.system_name = "demo", .subsystem = &bench_subsystem, .module = "http.route",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = 3};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = 65536, .inputs = bench_inputs, .input_count = 2};
    memset(&bench_initial, 0, sizeof bench_initial);
    memset(&bench_scene, 0, sizeof bench_scene);
    bench_initial.own = (call_address){.system = 3, .slot = 1};
    bench_scene.own = bench_initial.own;
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *http_bench_kit(void) {
    return &bench_kit;
}

endpoints_state *http_bench_scene(void) {
    return &bench_scene;
}

bool http_bench_preset(void) {
    return evtest_kit_preset(&bench_kit, "endpoints.table", &bench_scene, sizeof bench_scene) == EVTEST_OK;
}

const endpoints_state *http_bench_table_now(void) {
    return &bench_table;
}

const declare_table *http_bench_front_now(void) {
    return &bench_front;
}

bool http_bench_front(const declare_table *table) {
    return evtest_kit_preset(&bench_kit, "declare.table", table, sizeof *table) == EVTEST_OK;
}

void http_bench_add_row(uint8_t index, const char *path, uint8_t verbs) {
    endpoints_endpoint *row = &bench_scene.rows.endpoints[index % ENDPOINTS_ROWS_MAX];
    size_t length = strlen(path);
    memset(row, 0, sizeof *row);
    memcpy(row->path, path, length > ENDPOINTS_PATH_MAX ? ENDPOINTS_PATH_MAX : length);
    row->path_bytes = (uint8_t)(length > ENDPOINTS_PATH_MAX ? ENDPOINTS_PATH_MAX : length);
    row->verbs = verbs;
    row->serve = ENDPOINTS_SERVE_MCP;
    row->accepted = 1;
    if (bench_scene.rows.endpoint_count <= index % ENDPOINTS_ROWS_MAX) {
        bench_scene.rows.endpoint_count = (uint8_t)(index % ENDPOINTS_ROWS_MAX + 1);
    }
}

void http_bench_mcp_table(void) {
    http_bench_add_row(0, "/mcp", HTTP_BENCH_POST);
}

http_bench_request http_bench_ask(const char *path, uint8_t verb) {
    http_bench_request request = {.path_bytes = (uint16_t)strlen(path), .verb = verb, .stored = false,
                                  .time_us = http_bench_time, .path = path};
    return request;
}

http_refused http_bench_refusal(uint8_t reason, uint16_t status) {
    http_refused event;
    memset(&event, 0, sizeof event);
    event.conn = http_bench_conn;
    event.reason = reason;
    event.status = status;
    event.verb = reason == HTTP_REFUSED_FRAME ? 0 : 1;
    event.check.mode = 1;
    return event;
}

http_received http_bench_receipt(void) {
    http_received event;
    memset(&event, 0, sizeof event);
    event.conn = http_bench_conn;
    event.check.mode = 1;
    event.verb = 1;
    return event;
}

evtest_rc http_bench_deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const http_bench_request *request) {
    uint32_t path_bytes = request->path_bytes;
    evtest_event event = {.kind = kind, .payload = bench_payload, .time_us = request->time_us, .stored = request->stored};
    if (path_bytes > sizeof bench_payload - fixed_bytes) return EVTEST_ARG;
    memcpy(bench_payload, fixed, fixed_bytes);
    if (path_bytes > 0) memcpy(bench_payload + fixed_bytes, request->path, path_bytes);
    event.len = fixed_bytes + path_bytes;
    return evtest_kit_deliver(&bench_kit, &event);
}

evtest_rc http_bench_refuse(http_refused *event, const http_bench_request *request) {
    event->path_bytes = request->path_bytes;
    if (event->reason != HTTP_REFUSED_FRAME) event->verb = request->verb;
    return http_bench_deliver(HTTP_BENCH_REFUSED_KIND, event, sizeof *event, request);
}

evtest_rc http_bench_receive(http_received *event, const http_bench_request *request) {
    event->path_bytes = request->path_bytes;
    event->verb = request->verb;
    return http_bench_deliver(HTTP_BENCH_RECEIVED_KIND, event, sizeof *event, request);
}

bool http_bench_answers(uint64_t conn, const char *bytes) {
    size_t length = strlen(bytes);
    http_send send;
    evtest_expect expected = {.kind = HTTP_BENCH_SEND_KIND, .payload = bench_expected};
    if (length > BENCH_SEND_MAX - HTTP_SEND_BYTES) return false;
    memset(&send, 0, sizeof send);
    send.conn = conn;
    send.total = (uint32_t)length;
    send.bytes = (uint32_t)length;
    send.last = 1;
    memcpy(bench_expected, &send, sizeof send);
    memcpy(bench_expected + sizeof send, bytes, length);
    expected.len = (uint32_t)(sizeof send + length);
    return evtest_only_output(&bench_kit.bench, &expected);
}

bool http_bench_silent(void) {
    return evtest_output_count(&bench_kit.bench) == 0;
}
