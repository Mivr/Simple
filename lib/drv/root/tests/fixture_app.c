#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/root/tests/fixture_rows.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

enum {
    LINE_MOST = 64,
    METHOD_BYTES = 3,
    FRONT_OUTLETS = 5,
    DESK_PLAIN_ENTRIES = 13,
    DESK_PLAIN_LIBRARIES = 5,
    DESK_INSTANCES = 3,
    ROWS_SLOT = 1
};

static bool note_enabled;

fx_state fx_front;
fx_state fx_initial;
uint32_t fx_requests;

static const ev_entry *const desk_entries[] = {
    &clock_tick_entry,  &io_line_entry,       &io_blob_part_entry, &io_blob_close_entry,
    &io_blob_stored_entry, &http_received_entry, &http_refused_entry, &http_closed_entry,
    &http_send_entry,   &signin_issuer_entry, &outcall_request_entry, &outcall_answered_entry,
    &signin_keys_wanted_entry, &declare_row_entry, &endpoints_verdict_entry,
    &clock_wake_entry};
static const ev_catalog *const desk_libraries[] = {&clock_library, &io_library, &http_library, &signin_library,
                                                   &outcall_library, &declare_library, &endpoints_library};
static ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                  .entry_count = DESK_PLAIN_ENTRIES, .libraries = desk_libraries,
                                  .library_count = DESK_PLAIN_LIBRARIES};

static void emit_line(ev_out *out, const char *text) {
    io_line fixed = {.bytes = (uint16_t)strlen(text), .stream = IO_STREAM_ERROR};
    unsigned char *bytes = ev_reserve(out, FX_LINE, (uint32_t)(sizeof fixed + fixed.bytes));
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    memcpy(bytes + sizeof fixed, text, fixed.bytes);
    ev_commit(out);
}

static void emit_request(ev_out *out, const unsigned char *host, uint16_t host_bytes, uint64_t number) {
    outcall_request fixed = {.go_seq = number, .method_bytes = METHOD_BYTES, .host_bytes = host_bytes};
    unsigned char *bytes = ev_reserve(out, FX_REQUEST, (uint32_t)(sizeof fixed + METHOD_BYTES + host_bytes));
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    memcpy(bytes + sizeof fixed, "GET", METHOD_BYTES);
    memcpy(bytes + sizeof fixed + METHOD_BYTES, host, host_bytes);
    ev_commit(out);
}

static void on_issuer(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    signin_issuer fixed;
    (void)view;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.host_bytes == 0 || fixed.host_bytes > head->len - sizeof fixed) return;
    for (uint32_t number = 1; number <= fx_requests && number <= HTTPS_QUEUE; number++) {
        emit_request(out, payload + sizeof fixed, fixed.host_bytes, number);
    }
    emit_line(out, "issuer pushed");
}

static void emit_note(ev_out *out) {
    signin_keys_wanted fixed;
    unsigned char *bytes = ev_reserve(out, FX_NOTE, (uint32_t)sizeof fixed);
    memset(&fixed, 0, sizeof fixed);
    fixed.reason = SIGNIN_UNKNOWN_KEY;
    if (bytes == NULL) return;
    memcpy(bytes, &fixed, sizeof fixed);
    ev_commit(out);
}

static void on_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    emit_line(out, "answered");
    if (note_enabled) emit_note(out);
}

static void on_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void book_fold(void *state, const ev_head *head, const unsigned char *payload) {
    fx_book *book = state;
    clock_tick tick;
    if (head->kind == EV_KIND_STARTED) book->starts++;
    if (head->kind == FX_ISSUER) book->issuers++;
    if (head->kind == FX_ANSWERED) book->answers++;
    if (head->kind != FX_TICK) {
        book->others++;
        return;
    }
    memcpy(&tick, payload, sizeof tick);
    book->ticks++;
    book->seconds += 1u + (uint64_t)tick.missed;
}

static const ev_emit issuer_emits[] = {{.kind = FX_REQUEST, .most = HTTPS_QUEUE, .entry = &outcall_request_entry},
                                       {.kind = FX_LINE, .most = 1, .entry = &io_line_entry}};
static const ev_emit answered_emits[] = {{.kind = FX_LINE, .most = 1, .entry = &io_line_entry},
                                         {.kind = FX_NOTE, .most = 1, .entry = &signin_keys_wanted_entry}};
static const ev_emit received_emits[] = {{.kind = FX_SEND, .most = 1, .entry = &http_send_entry}};

static ev_handler desk_handlers[] = {
    {.kind = FX_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .handle = on_issuer,
     .emits = issuer_emits, .emit_count = 2},
    {.kind = FX_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry, .handle = on_answered,
     .emits = answered_emits, .emit_count = 1},
    {.kind = FX_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .handle = on_received,
     .emits = received_emits, .emit_count = 1},
};

static const ev_fold book_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = book_fold},
    {.kind = FX_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = book_fold},
    {.kind = FX_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = book_fold},
    {.kind = FX_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry, .fold = book_fold},
    {.kind = FX_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = book_fold},
    {.kind = FX_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = book_fold},
    {.kind = FX_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = book_fold},
    {.kind = FX_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = book_fold},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.table", .offset = offsetof(fx_state, table), .bytes = sizeof(endpoints_state)},
    {.name = "desk.keys", .offset = offsetof(fx_state, keys), .bytes = sizeof(signin_store)},
    {.name = "desk.book", .offset = offsetof(fx_state, book), .bytes = sizeof(fx_book), .folds = book_folds,
     .fold_count = sizeof book_folds / sizeof book_folds[0]},
};

static const ev_module desk_module = {.name = "desk.answer", .handlers = desk_handlers,
                                      .handler_count = sizeof desk_handlers / sizeof desk_handlers[0],
                                      .selectors = desk_selectors, .selector_count = 3,
                                      .state_bytes = sizeof(fx_state)};

static endpoints_state rows_endpoints;
static endpoints_state rows_endpoints_initial;
static declare_state rows_declare;
static declare_state rows_declare_initial;

static const ev_instance desk_instances[DESK_INSTANCES] = {
    {.module = &desk_module, .state = &fx_front, .initial = &fx_initial, .state_bytes = sizeof(fx_state)},
    {.module = &endpoints_module, .state = &rows_endpoints, .initial = &rows_endpoints_initial,
     .state_bytes = sizeof rows_endpoints},
    {.module = &declare_module, .state = &rows_declare, .initial = &rows_declare_initial,
     .state_bytes = sizeof rows_declare}};

static ev_subsystem front_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref front_inputs[] = {
    {.kind = FX_TICK, .entry = &clock_tick_entry},          {.kind = FX_RECEIVED, .entry = &http_received_entry},
    {.kind = FX_REFUSED, .entry = &http_refused_entry},     {.kind = FX_CLOSED, .entry = &http_closed_entry},
    {.kind = FX_ISSUER, .entry = &signin_issuer_entry},     {.kind = FX_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = FX_STORED, .entry = &io_blob_stored_entry}};

static const ev_kind_ref front_outlets[] = {
    {.kind = FX_SEND, .entry = &http_send_entry}, {.kind = FX_RECEIVED, .entry = &http_received_entry},
    {.kind = FX_LINE, .entry = &io_line_entry}, {.kind = FX_REQUEST, .entry = &outcall_request_entry},
    {.kind = FX_REFUSED, .entry = &http_refused_entry}, {.kind = FX_NOTE, .entry = &signin_keys_wanted_entry}};

static ev_system front_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0], .outlets = front_outlets,
    .outlet_count = FRONT_OUTLETS, .step_bytes = FX_STEP_BYTES,
    .inbox_bytes = FX_INBOX_BYTES, .inbox_inputs = FX_INBOX_INPUTS};

static const ev_system *const fx_systems[] = {&front_system};

const ev_application fx_application = {.name = "rootdemo", .systems = fx_systems, .system_count = 1};

void fx_set_endpoint(const char *path, bool accepted) {
    endpoints_endpoint *endpoint = &fx_initial.table.rows.endpoints[0];
    memset(&fx_initial.table.rows, 0, sizeof fx_initial.table.rows);
    if (path == NULL) return;
    fx_initial.table.rows.endpoint_count = 1;
    endpoint->path_bytes = (uint8_t)strlen(path);
    memcpy(endpoint->path, path, endpoint->path_bytes);
    endpoint->verbs = 1;
    endpoint->serve = ENDPOINTS_SERVE_MCP;
    endpoint->accepted = accepted ? 1u : 0u;
}

void fx_note_outlet(bool enabled) {
    note_enabled = enabled;
    front_system.outlet_count = enabled ? FRONT_OUTLETS + 1u : FRONT_OUTLETS;
    desk_handlers[1].emit_count = enabled ? 2 : 1;
}

void fx_use_rows(bool enabled) {
    const call_address own = {.system = FX_FRONT + 1, .slot = ROWS_SLOT};
    memset(&rows_endpoints, 0, sizeof rows_endpoints);
    memset(&rows_endpoints_initial, 0, sizeof rows_endpoints_initial);
    memset(&rows_declare, 0, sizeof rows_declare);
    memset(&rows_declare_initial, 0, sizeof rows_declare_initial);
    rows_endpoints_initial.own = own;
    rows_declare_initial.progress.own = own;
    if (enabled) rows_declare_initial.table = *fx_rows_table();
    desk_catalog.entry_count = enabled ? DESK_PLAIN_ENTRIES + 3u : DESK_PLAIN_ENTRIES;
    desk_catalog.library_count = enabled ? DESK_PLAIN_LIBRARIES + 2u : DESK_PLAIN_LIBRARIES;
    front_subsystems[0].instance_count = enabled ? DESK_INSTANCES : 1u;
}
