#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { STATUS_DIGITS = 3, SEND_PARTS = 6, FLAG_BYTES = 1 };

static const char HEAD_START[] = "HTTP/1.1 ";
static const char HEAD_LENGTH[] = " X\r\nContent-Length: ";
static const char HEAD_END[] = "\r\nConnection: close\r\n\r\n";

static const ev_entry *const desk_entries[] = {
    &clock_tick_entry,         &io_line_entry,           &io_blob_part_entry,      &io_blob_close_entry,
    &io_blob_stored_entry,     &http_received_entry,     &http_refused_entry,      &http_closed_entry,
    &http_send_entry,          &signin_issuer_entry,     &signin_keys_wanted_entry, &signin_fetch_now_entry,
    &signin_fetch_status_entry, &signin_keys_fetched_entry, &outcall_want_entry,   &outcall_go_entry,
    &outcall_result_entry,     &outcall_done_entry,      &outcall_request_entry,   &outcall_answered_entry,
    &clock_wake_entry, &signin_hold_entry};
static const ev_catalog *const desk_libraries[] = {&clock_library, &io_library, &http_library, &signin_library,
                                                   &outcall_library};
static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                        .entry_count = sizeof desk_entries / sizeof desk_entries[0],
                                        .libraries = desk_libraries,
                                        .library_count = sizeof desk_libraries / sizeof desk_libraries[0]};

static uint32_t digits_of(uint32_t value) {
    uint32_t count = 1;
    while (value >= 10u) {
        value /= 10u;
        count++;
    }
    return count;
}

static unsigned char *put_text(unsigned char *place, core_str_t text) {
    if (text.len > 0) memcpy(place, text.ptr, text.len);
    return place + text.len;
}

static unsigned char *put_number(unsigned char *place, uint32_t value, uint32_t width) {
    for (uint32_t index = width; index > 0; index--) {
        place[index - 1u] = (unsigned char)('0' + value % 10u);
        value /= 10u;
    }
    return place + width;
}

static uint32_t parts_len(const core_str_t *parts, uint32_t count) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < count; index++) total += (uint32_t)parts[index].len;
    return total;
}

typedef struct fix_answer {
    uint64_t conn;
    uint16_t status;
    const core_str_t *parts;
    uint32_t count;
} fix_answer;

static void send_answer(ev_out *out, const fix_answer *answer) {
    uint32_t body = parts_len(answer->parts, answer->count);
    uint32_t total = (uint32_t)(sizeof HEAD_START - 1u + STATUS_DIGITS + sizeof HEAD_LENGTH - 1u + digits_of(body) +
                                sizeof HEAD_END - 1u + body);
    http_send fixed = {.conn = answer->conn, .offset = 0, .total = total, .bytes = total, .last = 1};
    unsigned char *place = ev_reserve(out, FIX_SEND, (uint32_t)sizeof fixed + total);
    if (place == NULL) return;
    memcpy(place, &fixed, sizeof fixed);
    place = put_text(place + sizeof fixed, (core_str_t){HEAD_START, sizeof HEAD_START - 1u});
    place = put_number(place, answer->status, STATUS_DIGITS);
    place = put_text(place, (core_str_t){HEAD_LENGTH, sizeof HEAD_LENGTH - 1u});
    place = put_number(place, body, digits_of(body));
    place = put_text(place, (core_str_t){HEAD_END, sizeof HEAD_END - 1u});
    for (uint32_t index = 0; index < answer->count; index++) place = put_text(place, answer->parts[index]);
    ev_commit(out);
}

static core_str_t email_of(const http_received *fixed, const ev_head *head, const unsigned char *payload) {
    uint32_t offset = (uint32_t)sizeof *fixed + fixed->path_bytes + fixed->kid_bytes;
    if (offset > head->len || fixed->email_bytes > head->len - offset) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)payload + offset, fixed->email_bytes};
}

static void on_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_received fixed;
    char present = '0';
    char verdict[2];
    core_str_t parts[SEND_PARTS];
    (void)view;
    memcpy(&fixed, payload, sizeof fixed);
    present = (char)('0' + (fixed.check.present > 9 ? 9 : fixed.check.present));
    verdict[0] = (char)('0' + fixed.check.verdict / 10u % 10u);
    verdict[1] = (char)('0' + fixed.check.verdict % 10u);
    parts[0] = core_str_from_cstr("present ");
    parts[1] = (core_str_t){&present, FLAG_BYTES};
    parts[2] = core_str_from_cstr(" verdict ");
    parts[3] = (core_str_t){verdict, sizeof verdict};
    parts[4] = core_str_from_cstr(" email ");
    parts[5] = email_of(&fixed, head, payload);
    send_answer(out, &(fix_answer){.conn = fixed.conn, .status = 200, .parts = parts, .count = SEND_PARTS});
}

static void on_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_refused fixed;
    (void)view;
    (void)head;
    memcpy(&fixed, payload, sizeof fixed);
    send_answer(out, &(fix_answer){.conn = fixed.conn, .status = fixed.status == 0 ? 404 : fixed.status});
}

static void book_fold(void *state, const ev_head *head, const unsigned char *payload) {
    fix_book *book = state;
    if (head->kind == EV_KIND_STARTED) book->starts++;
    if (head->kind == FIX_REFUSED) book->refused++;
    if (head->kind == FIX_CLOSED) book->closed++;
    if (head->kind == FIX_STORED) book->stored++;
    if (head->kind == FIX_RECEIVED) {
        http_received fixed;
        memcpy(&fixed, payload, sizeof fixed);
        book->received++;
        book->signed_in += fixed.check.present == 1 && fixed.check.verdict == 0 ? 1u : 0u;
    }
    if (head->kind == FIX_TICK) {
        clock_tick tick;
        memcpy(&tick, payload, sizeof tick);
        book->ticks++;
        book->seconds += 1u + (uint64_t)tick.missed;
    }
}

static const ev_emit send_emits[] = {{.kind = FIX_SEND, .most = 1, .entry = &http_send_entry}};

static const ev_handler desk_handlers[] = {
    {.kind = FIX_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .handle = on_received,
     .emits = send_emits, .emit_count = 1},
    {.kind = FIX_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .handle = on_refused,
     .emits = send_emits, .emit_count = 1},
};

static const ev_fold book_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = book_fold},
    {.kind = FIX_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = book_fold},
    {.kind = FIX_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = book_fold},
    {.kind = FIX_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = book_fold},
    {.kind = FIX_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = book_fold},
    {.kind = FIX_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = book_fold},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.table", .offset = offsetof(fix_desk, table), .bytes = sizeof(endpoints_state)},
    {.name = "desk.book", .offset = offsetof(fix_desk, book), .bytes = sizeof(fix_book), .folds = book_folds,
     .fold_count = sizeof book_folds / sizeof book_folds[0]},
};

static const ev_module desk_module = {.name = "desk.answer", .handlers = desk_handlers,
                                      .handler_count = sizeof desk_handlers / sizeof desk_handlers[0],
                                      .selectors = desk_selectors,
                                      .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
                                      .state_bytes = sizeof(fix_desk)};

static outcall_state fix_queue;
static const outcall_state fix_queue_initial = {.blobs = {.system = FIX_FRONT + 1u}};
static signin_state fix_check;
static fetch_state fix_fetch;
static fix_desk fix_desk_state;
static const fix_desk fix_desk_initial = {
    .table = {.rows = {.endpoint_count = 1,
                       .endpoints = {{.path = "/mcp", .path_bytes = 4, .verbs = 1, .serve = ENDPOINTS_SERVE_MCP,
                                      .accepted = 1}}}}};

static const ev_instance desk_instances[] = {
    {.module = &outcall_module, .state = &fix_queue, .initial = &fix_queue_initial, .state_bytes = sizeof fix_queue},
    {.module = &signin_module, .state = &fix_check, .state_bytes = sizeof fix_check},
    {.module = &fetch_module, .state = &fix_fetch, .state_bytes = sizeof fix_fetch},
    {.module = &desk_module, .state = &fix_desk_state, .initial = &fix_desk_initial, .state_bytes = sizeof fix_desk_state},
};

static const ev_subsystem front_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances,
     .instance_count = sizeof desk_instances / sizeof desk_instances[0]}};

static const ev_kind_ref front_inputs[] = {
    {.kind = FIX_TICK, .entry = &clock_tick_entry},         {.kind = FIX_RECEIVED, .entry = &http_received_entry},
    {.kind = FIX_REFUSED, .entry = &http_refused_entry},    {.kind = FIX_CLOSED, .entry = &http_closed_entry},
    {.kind = FIX_ISSUER, .entry = &signin_issuer_entry},    {.kind = FIX_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = FIX_STORED, .entry = &io_blob_stored_entry}};

static const ev_kind_ref front_outlets[] = {
    {.kind = FIX_SEND, .entry = &http_send_entry}, {.kind = FIX_RECEIVED, .entry = &http_received_entry},
    {.kind = FIX_LINE, .entry = &io_line_entry},   {.kind = FIX_REQUEST, .entry = &outcall_request_entry}};

static const ev_system front_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0], .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0], .step_bytes = FIX_STEP_BYTES,
    .inbox_bytes = FIX_INBOX_BYTES, .inbox_inputs = FIX_INBOX_INPUTS};

static const ev_system *const fix_systems[] = {&front_system};

const ev_application fix_application = {.name = "hostsimfix", .systems = fix_systems, .system_count = 1};
