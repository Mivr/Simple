#include <string.h>

#include "lib/mod/mcpserve/reply/tests/reply_bench.h"
#include "lib/view/rows/rows.h"

enum { PAYLOAD_ROOM = 70000 };

static _Alignas(8) unsigned char payload_room[PAYLOAD_ROOM];
static _Alignas(8) unsigned char tail_room[BENCH_TAIL_ROOM];
static char ours[BENCH_ANSWER_ROOM];
static char theirs[BENCH_ANSWER_ROOM];

bench_pending reply_bench_sent(uint64_t conn) {
    bench_pending spec;
    memset(&spec, 0, sizeof spec);
    spec.conn = conn;
    spec.state = MCPSERVE_SENT;
    spec.id_text = "7";
    spec.family = BENCH_FAMILY_TALLY;
    spec.action = BENCH_ACTION_ADD;
    spec.tool = MENU_TALLY_ADD;
    return spec;
}

bench_pending bench_parked(uint64_t conn) {
    bench_pending spec = reply_bench_sent(conn);
    spec.state = MCPSERVE_PARKED;
    spec.email = "newcomer@example.test";
    return spec;
}

static uint32_t put(unsigned char *payload, uint32_t used, const char *text, uint16_t *bytes) {
    uint32_t length = text == NULL ? 0u : (uint32_t)strlen(text);
    *bytes = (uint16_t)length;
    if (length > 0u) memcpy(payload + used, text, length);
    return used + length;
}

uint32_t bench_pack_pending(const bench_pending *spec, unsigned char *payload, uint32_t room) {
    mcpserve_pending event;
    uint32_t used = sizeof event;
    if (room < sizeof event + MCPSERVE_PENDING_TAIL_MAX) return 0;
    memset(&event, 0, sizeof event);
    event.conn = spec->conn;
    event.due_us = reply_bench_t0 + (int64_t)BENCH_WAIT_S * BENCH_SECOND;
    event.family = spec->family;
    event.action = spec->action;
    event.tool = spec->tool;
    event.state = spec->state;
    event.headers = spec->headers;
    used = put(payload, used, spec->id_text, &event.id_bytes);
    used = put(payload, used, spec->version, &event.version_bytes);
    used = put(payload, used, spec->method, &event.method_bytes);
    used = put(payload, used, spec->name, &event.name_bytes);
    used = put(payload, used, spec->email, &event.email_bytes);
    memcpy(payload, &event, sizeof event);
    return used;
}

evtest_rc reply_bench_open_call(const bench_pending *spec) {
    uint32_t length = bench_pack_pending(spec, payload_room, sizeof payload_room);
    evtest_rc result = EVTEST_OK;
    if (length == 0u) return EVTEST_ARG;
    if (spec->state == MCPSERVE_SENT) result = reply_bench_envelope(spec->conn, BENCH_REQUEST_2);
    if (result != EVTEST_OK) return result;
    result = reply_bench_fold(BENCH_PENDING, payload_room, length);
    if (result == EVTEST_OK && spec->state == MCPSERVE_PARKED) result = reply_bench_ask(spec->conn);
    return result;
}

static void fill_text(rows *builder, const void *subject) {
    rows_begin(builder, 1);
    rows_text(builder, 1, core_str_from_cstr(subject));
}

uint32_t bench_reply_tail(const bench_text *spec, call_reply *fixed, unsigned char *tail) {
    rows_reply reply = {fill_text, spec->text, spec->is_error, {0}};
    uint32_t bytes = rows_prepare(&reply, spec->conn, fixed);
    if (bytes > BENCH_TAIL_ROOM) return 0;
    rows_fill(&reply, tail, bytes);
    return bytes;
}

evtest_rc bench_reply_raw(const call_reply *fixed, const unsigned char *tail, uint32_t tail_bytes) {
    memcpy(payload_room, fixed, sizeof *fixed);
    if (tail_bytes > 0u) memcpy(payload_room + sizeof *fixed, tail, tail_bytes);
    return reply_bench_step_at(BENCH_REPLY, payload_room, (uint32_t)sizeof *fixed + tail_bytes, reply_bench_time());
}

evtest_rc bench_reply(uint64_t conn, const char *text, uint8_t is_error) {
    call_reply fixed;
    bench_text spec = {text, conn, is_error, {0}};
    uint32_t bytes = bench_reply_tail(&spec, &fixed, tail_room);
    if (bytes == 0u) return EVTEST_ARG;
    return bench_reply_raw(&fixed, tail_room, bytes);
}

uint32_t reply_bench_outputs(void) {
    return evtest_output_count(&reply_bench_kit()->bench);
}

bool reply_bench_nth(uint16_t kind, uint32_t nth, bench_record *record) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < reply_bench_outputs(); index++) {
        if (!evtest_output(&reply_bench_kit()->bench, index, &record->head, &record->payload)) return false;
        if (record->head.kind != kind) continue;
        if (seen == nth) {
            record->kind = kind;
            return true;
        }
        seen++;
    }
    return false;
}

uint32_t reply_bench_count(uint16_t kind) {
    bench_record record;
    uint32_t count = 0;
    while (reply_bench_nth(kind, count, &record)) count++;
    return count;
}

uint32_t reply_bench_answer(uint64_t conn, char *answer, uint32_t room) {
    bench_record record;
    uint32_t used = 0;
    for (uint32_t nth = 0; reply_bench_nth(BENCH_SEND, nth, &record); nth++) {
        http_send send;
        memcpy(&send, record.payload, sizeof send);
        if (send.conn != conn || used + send.bytes > room) continue;
        memcpy(answer + used, record.payload + sizeof send, send.bytes);
        used += send.bytes;
    }
    return used;
}

const reply_call *reply_bench_call_of(uint64_t conn) {
    const reply_calls *calls = reply_bench_calls();
    for (uint32_t index = 0; calls != NULL && index < REPLY_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u && calls->calls[index].pending.conn == conn) return &calls->calls[index];
    }
    return NULL;
}

uint32_t reply_bench_used(void) {
    const reply_calls *calls = reply_bench_calls();
    uint32_t used = 0;
    for (uint32_t index = 0; calls != NULL && index < REPLY_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u) used++;
    }
    return used;
}

mcp_in_t reply_bench_request(const bench_pending *spec, core_str_t body) {
    core_str_t version = {spec->version == NULL ? "" : spec->version, spec->version == NULL ? 0u : strlen(spec->version)};
    core_str_t method = {spec->method == NULL ? "" : spec->method, spec->method == NULL ? 0u : strlen(spec->method)};
    core_str_t name = {spec->name == NULL ? "" : spec->name, spec->name == NULL ? 0u : strlen(spec->name)};
    mcp_in_t request = {version, method, name, body};
    if ((spec->headers & HTTP_HEADER_VERSION) == 0u) request.protocol_version = (core_str_t){NULL, 0};
    if ((spec->headers & HTTP_HEADER_METHOD) == 0u) request.method = (core_str_t){NULL, 0};
    if ((spec->headers & HTTP_HEADER_NAME) == 0u) request.name = (core_str_t){NULL, 0};
    return request;
}

bool reply_bench_same_answer(uint64_t conn, const mcp_in_t *request, const menu_oracle_mode *mode) {
    uint32_t our_bytes = reply_bench_answer(conn, ours, sizeof ours);
    uint32_t their_bytes = reply_menu_oracle_answer(request, mode, theirs, sizeof theirs);
    return our_bytes > 0u && our_bytes == their_bytes && memcmp(ours, theirs, our_bytes) == 0;
}
