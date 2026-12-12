#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/socket/tests/fixture.h"
#include "lib/fmt/httproute/httproute.h"

enum { STATUS_UNSYNCED = 503, STATUS_FORBIDDEN = 403, STATUS_NOT_FOUND = 404, STATUS_NO_METHOD = 405, PLAN_DIGITS = 6 };

front_state kit_front;
const unsigned char *kit_override;
uint32_t kit_override_len;

static const char mcp_path[] = "/mcp";
static const char broken_path[] = "/broken";

static const ev_entry *const front_entries[] = {&http_received_entry, &http_refused_entry, &http_closed_entry,
                                                &http_send_entry};
static const ev_catalog *const front_libraries[] = {&http_library};
static const ev_catalog front_catalog = {.name = "front.web", .scope = 1, .entries = front_entries, .entry_count = 4,
                                         .libraries = front_libraries, .library_count = 1};

void kit_answer_bytes(uint64_t conn, kit_span span, unsigned char *into) {
    unsigned char head[64];
    uint32_t head_len = kit_answer_head(span.total, head);
    for (uint32_t index = 0; index < span.bytes; index++) {
        uint64_t place = (uint64_t)span.offset + index;
        if (place < head_len) {
            into[index] = head[place];
        } else {
            into[index] = (unsigned char)('a' + (place + (conn & 0xFFu)) % 26u);
        }
    }
}

uint32_t kit_answer_head(uint32_t total, unsigned char *into) {
    static const char text[] = "HTTP/1.1 200 OK\r\nContent-Length: 0000000\r\nConnection: close\r\n\r\n";
    uint32_t head_len = sizeof text - 1u;
    uint32_t body;
    if (total < head_len) return 0;
    body = total - head_len;
    memcpy(into, text, head_len);
    for (uint32_t digit = 0; digit < 7u; digit++) {
        into[39u - digit] = (unsigned char)('0' + body % 10u);
        body /= 10u;
    }
    return head_len;
}

uint32_t socket_kit_bare(uint16_t status, uint8_t allow, unsigned char *into, uint32_t room) {
    core_buf_t answer;
    if (!core_buf_init(&answer, (char *)into, room) || !httproute_write_bare(status, allow, &answer)) return 0;
    return core_buf_overflow(&answer) ? 0 : (uint32_t)core_buf_len(&answer);
}

static void emit_part(ev_out *out, const http_send *record, const unsigned char *bytes) {
    unsigned char *place = ev_reserve(out, KIND_SEND, (uint32_t)sizeof *record + record->bytes);
    if (place == NULL) return;
    memcpy(place, record, sizeof *record);
    if (record->bytes > 0) memcpy(place + sizeof *record, bytes, record->bytes);
    ev_commit(out);
}

static void emit_answer(ev_out *out, uint64_t conn, uint32_t total, uint8_t closing) {
    static unsigned char bytes[FIXTURE_PART_BYTES];
    uint32_t offset = 0;
    do {
        uint32_t left = total - offset;
        http_send record = {.conn = conn, .offset = offset, .total = total};
        record.bytes = left < FIXTURE_PART_BYTES ? left : FIXTURE_PART_BYTES;
        record.last = offset + record.bytes == total ? closing : 0u;
        if (kit_override != NULL) memcpy(bytes, kit_override + offset, record.bytes);
        if (kit_override == NULL) kit_answer_bytes(conn, (kit_span){offset, total, record.bytes}, bytes);
        emit_part(out, &record, bytes);
        offset += record.bytes;
    } while (offset < total);
}

static uint32_t plan_size(const unsigned char *body, uint32_t body_bytes) {
    uint32_t size = 0;
    if (body_bytes < 1u + PLAN_DIGITS) return 100;
    for (uint32_t index = 1; index <= PLAN_DIGITS; index++) size = size * 10u + (uint32_t)(body[index] - '0') % 10u;
    return size > FIXTURE_ANSWER_MAX ? FIXTURE_ANSWER_MAX : size;
}

static void answer_plan(ev_out *out, uint64_t conn, const unsigned char *body, uint32_t body_bytes) {
    char plan = body_bytes > 0 ? (char)body[0] : 'A';
    uint32_t size = kit_override != NULL ? kit_override_len : plan_size(body, body_bytes);
    if (plan == 'S') return;
    if (plan == 'R') {
        (void)ev_reserve(out, KIND_CLOSED, HTTP_CLOSED_BYTES);
        return;
    }
    if (plan == 'Z') {
        http_send last = {.conn = conn, .offset = size, .total = size, .bytes = 0, .last = 1};
        emit_answer(out, conn, size, 0);
        emit_part(out, &last, NULL);
        return;
    }
    emit_answer(out, conn, size, plan == 'N' ? 0u : 1u);
}

static void on_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_received record;
    uint32_t before;
    (void)view;
    memcpy(&record, payload, sizeof record);
    before = (uint32_t)sizeof record + record.path_bytes + record.kid_bytes + record.email_bytes + record.claim_bytes +
             record.version_bytes + record.method_bytes + record.name_bytes;
    if ((uint64_t)before + record.body_bytes > head->len) return;
    answer_plan(out, record.conn, payload + before, record.body_bytes);
}

static bool path_is(const http_refused *record, const unsigned char *payload, const char *path, uint32_t bytes) {
    return record->path_bytes == bytes && memcmp(payload + sizeof *record, path, bytes) == 0;
}

static uint16_t status_for(const http_refused *record, const unsigned char *payload) {
    bool mcp = path_is(record, payload, mcp_path, sizeof mcp_path - 1u);
    if (record->reason == HTTP_REFUSED_FRAME) return record->status;
    if (record->reason == HTTP_REFUSED_UNSYNCED) return STATUS_UNSYNCED;
    if (record->reason == HTTP_REFUSED_ENDPOINT) return mcp ? STATUS_NO_METHOD : STATUS_NOT_FOUND;
    return STATUS_FORBIDDEN;
}

static void on_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    static unsigned char bytes[512];
    http_refused record;
    http_send part = {.last = 1};
    uint16_t status;
    (void)view;
    (void)head;
    memcpy(&record, payload, sizeof record);
    if (record.reason == HTTP_REFUSED_ENDPOINT && path_is(&record, payload, broken_path, sizeof broken_path - 1u)) {
        (void)ev_reserve(out, KIND_CLOSED, HTTP_CLOSED_BYTES);
        return;
    }
    status = status_for(&record, payload);
    part.conn = record.conn;
    part.bytes = socket_kit_bare(status, status == STATUS_NO_METHOD ? 1u : 0u, bytes, sizeof bytes);
    part.total = part.bytes;
    emit_part(out, &part, bytes);
}

static uint32_t counter_of(uint64_t conn) {
    uint32_t counter = (uint32_t)(conn & 0xFFFFFFFFu);
    return counter < FIXTURE_CONNS ? counter : 0u;
}

static void fold_closed(front_state *front, const unsigned char *payload) {
    http_closed record;
    uint32_t counter;
    memcpy(&record, payload, sizeof record);
    counter = counter_of(record.conn);
    front->closed++;
    front->closed_of[counter]++;
    front->reason_of[counter] = record.reason;
    front->sent_of[counter] = record.sent;
}

static void fold_received(front_state *front, const unsigned char *payload, uint32_t counter) {
    http_received record;
    memcpy(&record, payload, sizeof record);
    front->received++;
    front->received_of[counter]++;
    front->verdict_of[counter] = record.check.verdict;
}

static void front_fold(void *state, const ev_head *head, const unsigned char *payload) {
    front_state *front = state;
    http_refused refused;
    uint64_t conn;
    if (head->kind == EV_KIND_STARTED) front->starts++;
    if (head->kind == KIND_CLOSED) fold_closed(front, payload);
    if (head->kind != KIND_RECEIVED && head->kind != KIND_REFUSED) return;
    memcpy(&conn, payload, sizeof conn);
    front->order[(front->received + front->refused) % FIXTURE_CONNS] = (uint8_t)counter_of(conn);
    if (head->kind == KIND_RECEIVED) {
        fold_received(front, payload, counter_of(conn));
        return;
    }
    memcpy(&refused, payload, sizeof refused);
    front->refused++;
    front->refused_of[counter_of(conn)]++;
    front->status_of[counter_of(conn)] = refused.status;
}

static const ev_emit received_emits[] = {{.kind = KIND_SEND, .most = 5, .entry = &http_send_entry}};
static const ev_emit refused_emits[] = {{.kind = KIND_SEND, .most = 1, .entry = &http_send_entry}};

static const ev_handler front_handlers[] = {
    {.kind = KIND_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .handle = on_received,
     .emits = received_emits, .emit_count = 1},
    {.kind = KIND_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .handle = on_refused,
     .emits = refused_emits, .emit_count = 1},
};

static const ev_fold front_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = front_fold},
    {.kind = KIND_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = front_fold},
    {.kind = KIND_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = front_fold},
    {.kind = KIND_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = front_fold},
};

static const ev_selector front_selectors[] = {
    {.name = "web.book", .offset = 0, .bytes = sizeof(front_state), .folds = front_folds, .fold_count = 4},
};

static const ev_module front_module = {.name = "web.answer", .handlers = front_handlers, .handler_count = 2,
                                       .selectors = front_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(front_state)};

static const ev_instance front_instances[] = {
    {.module = &front_module, .state = &kit_front, .state_bytes = sizeof(front_state)}};

static const ev_subsystem front_subsystems[] = {
    {.name = "web", .catalog = &front_catalog, .instances = front_instances, .instance_count = 1}};

static const ev_kind_ref front_inputs[] = {{.kind = KIND_RECEIVED, .entry = &http_received_entry},
                                           {.kind = KIND_REFUSED, .entry = &http_refused_entry},
                                           {.kind = KIND_CLOSED, .entry = &http_closed_entry}};
static const ev_kind_ref front_outlets[] = {{.kind = KIND_SEND, .entry = &http_send_entry},
                                            {.kind = KIND_RECEIVED, .entry = &http_received_entry},
                                            {.kind = KIND_REFUSED, .entry = &http_refused_entry}};

static const ev_system front_system = {
    .name = "front", .subsystems = front_subsystems, .subsystem_count = 1, .inputs = front_inputs, .input_count = 3,
    .outlets = front_outlets, .outlet_count = 3, .step_bytes = FIXTURE_STEP_BYTES,
    .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = FIXTURE_INBOX_INPUTS};

static const ev_system *const fixture_systems[] = {&front_system};

const ev_application kit_application = {.name = "socket", .systems = fixture_systems,
                                            .system_count = FIXTURE_SYSTEMS};

void kit_reset_front(void) {
    memset(&kit_front, 0, sizeof kit_front);
}
