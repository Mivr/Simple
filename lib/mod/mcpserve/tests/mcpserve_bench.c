#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

#include <string.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/view/caller/caller.h"

enum {
    AREA_BYTES = 524288,
    JOURNAL_BYTES = 8388608,
    STEP_BYTES = 524288,
    DIRECTORY_CAP = 256,
    DIRECTORY_EMAIL = 64,
    PAYLOAD_ROOM = 65536
};

typedef struct bench_entry {
    uint32_t person;
    uint16_t email_bytes;
    char email[DIRECTORY_EMAIL];
    uint8_t reserved[2];
} bench_entry;

typedef struct bench_directory {
    uint32_t count;
    uint32_t full;
    uint32_t ignored;
    uint32_t reserved;
    bench_entry entries[DIRECTORY_CAP];
} bench_directory;

_Static_assert(sizeof(bench_directory) == 18448, "the fixture directory has the layout of caller.emails");

const int64_t bench_t0 = 1767225600000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(mcpserve_scratch)];
static _Alignas(8) unsigned char payload_room[PAYLOAD_ROOM];
static endpoints_state table_state;
static endpoints_state table_initial;
static bench_directory directory_state;
static mcpserve_state serve_state;
static evtest_kit kit;
static uint32_t refusing;
static int64_t bench_now;
static bool storing;

static const ev_entry *const bench_entries[] = {
    &clock_tick_entry,      &http_received_entry,   &http_refused_entry,    &http_closed_entry,
    &http_send_entry,       &call_request_1_entry,  &call_request_2_entry,  &call_request_3_entry,
    &call_request_4_entry,  &call_request_5_entry,  &call_request_6_entry,  &call_request_7_entry,
    &call_request_8_entry,  &call_request_9_entry,  &call_request_10_entry, &call_request_11_entry,
    &call_request_12_entry, &call_request_13_entry, &call_request_14_entry, &call_request_15_entry,
    &call_request_16_entry, &call_asked_entry,      &call_reply_entry,      &declare_row_entry,
    &endpoints_verdict_entry, &caller_ask_entry,    &caller_known_entry,    &caller_gone_entry,
    &caller_refused_entry,  &mcpserve_pending_entry, &mcpserve_resumed_entry, &clock_wake_entry};

static const ev_catalog *const bench_libraries[] = {&clock_library,     &http_library,   &call_library,
                                                    &declare_library,   &endpoints_library, &caller_library,
                                                    &mcpserve_library};

static const ev_catalog bench_catalog = {
    .name = "bench.mcp", .scope = 1, .entries = bench_entries,
    .entry_count = sizeof bench_entries / sizeof bench_entries[0], .libraries = bench_libraries,
    .library_count = sizeof bench_libraries / sizeof bench_libraries[0]};

static const ev_selector table_selectors[] = {{.name = "endpoints.table", .offset = 0, .bytes = sizeof(endpoints_state)}};

static const ev_module table_module = {.name = "endpoints.table", .selectors = table_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(endpoints_state)};

static bench_entry *entry_of(bench_directory *state, uint32_t person, core_str_t email) {
    uint32_t count = state->count < DIRECTORY_CAP ? state->count : DIRECTORY_CAP;
    for (uint32_t index = 0; index < count; index++) {
        bench_entry *entry = &state->entries[index];
        if (entry->person == person || caller_email_equal((core_str_t){entry->email, entry->email_bytes}, email)) {
            return entry;
        }
    }
    if (count >= DIRECTORY_CAP) return NULL;
    state->count = count + 1u;
    return &state->entries[count];
}

static void directory_known(void *state, const ev_head *head, const unsigned char *payload) {
    caller_known known;
    bench_entry *entry = NULL;
    memcpy(&known, payload, sizeof known);
    if (known.person == 0u || known.email_bytes == 0u || known.email_bytes > DIRECTORY_EMAIL) return;
    if (head->len != sizeof known + known.email_bytes) return;
    entry = entry_of(state, known.person, (core_str_t){(const char *)payload + sizeof known, known.email_bytes});
    if (entry == NULL) return;
    memset(entry, 0, sizeof *entry);
    entry->person = known.person;
    entry->email_bytes = known.email_bytes;
    memcpy(entry->email, payload + sizeof known, known.email_bytes);
}

static void directory_started(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    (void)payload;
    memset(state, 0, sizeof(bench_directory));
}

static const ev_entry *const directory_slots[] = {&caller_known_entry};

static const ev_fold directory_folds[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(caller_known), .entry = &caller_known_entry,
     .fold = directory_known},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = directory_started},
};

static const ev_selector directory_selectors[] = {{.name = "caller.emails", .offset = 0, .bytes = sizeof(bench_directory),
                                                   .folds = directory_folds, .fold_count = 2}};

static const ev_module directory_module = {.name = "caller.directory", .selectors = directory_selectors,
                                           .selector_count = 1, .slots = directory_slots, .slot_count = 1,
                                           .state_bytes = sizeof(bench_directory)};

enum {
    REFUSER_SLOT_PENDING = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    REFUSER_SLOT_RESUMED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    REFUSER_SLOT_ASK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    REFUSER_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3
};

static void refuse_if(uint32_t kind, ev_out *out) {
    if ((refusing & kind) != 0u) (void)ev_reserve(out, REFUSER_SLOT_TICK, sizeof(clock_tick));
}

static void refuser_pending(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    refuse_if(BENCH_REFUSE_PENDING, out);
}

static void refuser_resumed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    refuse_if(BENCH_REFUSE_RESUMED, out);
}

static void refuser_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    refuse_if(BENCH_REFUSE_ASK, out);
}

static const ev_entry *const refuser_slots[] = {&mcpserve_pending_entry, &mcpserve_resumed_entry, &caller_ask_entry,
                                                &clock_tick_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = REFUSER_SLOT_PENDING, .least = sizeof(mcpserve_pending), .entry = &mcpserve_pending_entry,
     .handle = refuser_pending},
    {.kind = REFUSER_SLOT_RESUMED, .least = sizeof(mcpserve_resumed), .entry = &mcpserve_resumed_entry,
     .handle = refuser_resumed},
    {.kind = REFUSER_SLOT_ASK, .least = sizeof(caller_ask), .entry = &caller_ask_entry, .handle = refuser_ask},
};

static const ev_module refuser_module = {.name = "mcpserve.refuser", .handlers = refuser_handlers, .handler_count = 3,
                                         .slots = refuser_slots, .slot_count = 4};

static const ev_bind serve_binds[] = {{MCPSERVE_ENVELOPE_SLOT_FIRST, BENCH_REQUEST_1},
                                      {MCPSERVE_ENVELOPE_SLOT_FIRST + 1, BENCH_REQUEST_2}};

static const ev_selector front_selectors[] = {{.name = "declare.table", .offset = 0, .bytes = sizeof(declare_table)}};

static const ev_module front_module = {.name = "declare.rows", .selectors = front_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(declare_table)};

static const declare_table front_owes_nothing;
static declare_table front_state;

static const ev_instance bench_instances[] = {
    {.module = &table_module, .state = &table_state, .initial = &table_initial, .state_bytes = sizeof table_state},
    {.module = &front_module, .state = &front_state, .initial = &front_owes_nothing, .state_bytes = sizeof front_state},
    {.module = &directory_module, .state = &directory_state, .state_bytes = sizeof directory_state},
    {.module = &mcpserve_module, .state = &serve_state, .state_bytes = sizeof serve_state, .binds = serve_binds,
     .bind_count = 2},
    {.module = &refuser_module},
};

static const ev_subsystem bench_subsystem = {.name = "mcp", .catalog = &bench_catalog, .instances = bench_instances,
                                             .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const mcpserve_calls *calls = evtest_state(bench, "mcpserve.calls", NULL);
    const mcpserve_directory *emails = evtest_state(bench, "caller.emails", NULL);
    evtest_need judged = {.seconds = 0, .data_time = false};
    (void)context;
    (void)time_known;
    if (calls == NULL) return judged;
    judged.seconds = mcpserve_need(calls, emails).seconds;
    return judged;
}

static const evtest_need_config bench_need_config = {.need = bench_need, .wake_selector = "mcpserve.calls",
                                                     .wake_offset = offsetof(mcpserve_calls, wake_s),
                                                     .tick_kind = BENCH_TICK, .wake_kind = BENCH_WAKE};

static const ev_kind_ref bench_inputs[] = {
    {BENCH_RECEIVED, &http_received_entry}, {BENCH_CLOSED, &http_closed_entry}, {BENCH_TICK, &clock_tick_entry},
    {BENCH_KNOWN, &caller_known_entry},     {BENCH_GONE, &caller_gone_entry},   {BENCH_CALLER_REFUSED, &caller_refused_entry},
};

bool bench_open_with(const endpoints_state *table) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "mcpserve.serve",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = BENCH_FRONT};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = &bench_need_config};
    if (table != &table_initial) memcpy(&table_initial, table, sizeof table_initial);
    refusing = 0;
    storing = false;
    bench_now = bench_t0;
    if (evtest_kit_open(&kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&kit, 1, bench_t0) == EVTEST_OK;
}

bool mcpserve_bench_reset(void) {
    ev_started started = {1};
    if (evtest_kit_spoiled(&kit)) return mcpserve_bench_open();
    refusing = 0;
    storing = false;
    bench_now = bench_t0;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return mcpserve_bench_fold(EV_KIND_STARTED, &started, sizeof started) == EVTEST_OK;
}

const ev_catalog *bench_catalog_of(void) {
    return &bench_catalog;
}

bool bench_front(const declare_table *table) {
    return evtest_kit_preset(&kit, "declare.table", table, sizeof *table) == EVTEST_OK;
}

bool mcpserve_bench_open(void) {
    menu_default(&table_initial);
    return bench_open_with(&table_initial);
}

evtest_kit *mcpserve_bench_kit(void) {
    return &kit;
}

endpoints_state *mcpserve_bench_table(void) {
    return &table_initial;
}

const mcpserve_calls *bench_calls(void) {
    return evtest_state(&kit.bench, "mcpserve.calls", NULL);
}

void mcpserve_bench_refuse(uint32_t kinds) {
    refusing = kinds;
}

void mcpserve_bench_store(bool stored) {
    storing = stored;
}

int64_t mcpserve_bench_time(void) {
    return bench_now;
}

static void put_part(unsigned char *payload, uint32_t *used, const char *text, uint16_t *bytes) {
    uint32_t length = text == NULL ? 0u : (uint32_t)strlen(text);
    *bytes = (uint16_t)length;
    if (length > 0u) memcpy(payload + *used, text, length);
    *used += length;
}

static uint8_t header_bits(const bench_http *http) {
    uint8_t bits = 0;
    if (http->force_headers != 0u) return http->headers;
    if (http->version != NULL) bits |= HTTP_HEADER_VERSION;
    if (http->method != NULL) bits |= HTTP_HEADER_METHOD;
    if (http->name != NULL) bits |= HTTP_HEADER_NAME;
    return bits;
}

uint32_t bench_pack(const bench_http *http, unsigned char *payload, uint32_t room) {
    http_received event;
    uint32_t used = sizeof event;
    uint32_t body = http->body == NULL ? 0u : (http->body_bytes > 0u ? http->body_bytes : (uint32_t)strlen(http->body));
    if (room < sizeof event + HTTP_HEAD_PARTS_MAX + body) return 0;
    memset(&event, 0, sizeof event);
    event.conn = http->conn;
    event.check = http->check;
    put_part(payload, &used, http->path, &event.path_bytes);
    put_part(payload, &used, http->kid, &event.kid_bytes);
    put_part(payload, &used, http->email, &event.email_bytes);
    put_part(payload, &used, http->claim, &event.claim_bytes);
    put_part(payload, &used, http->version, &event.version_bytes);
    put_part(payload, &used, http->method, &event.method_bytes);
    put_part(payload, &used, http->name, &event.name_bytes);
    if (body > 0u) memcpy(payload + used, http->body, body);
    event.body_bytes = body;
    event.verb = http->verb;
    event.headers = header_bits(http);
    memcpy(payload, &event, sizeof event);
    return used + body;
}

bench_http mcpserve_bench_call(uint64_t conn, const char *email, const char *body) {
    bench_http http;
    memset(&http, 0, sizeof http);
    http.conn = conn;
    http.check = (caller_check){1, 1, 0, 0, BENCH_MODE_ENFORCE, BENCH_IDENTITY_EMAIL, 0, 0, 0, 0};
    http.path = "/mcp";
    http.kid = "kid-invented";
    http.email = email;
    http.body = body;
    http.verb = 1;
    return http;
}

evtest_rc bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = storing};
    bench_now = time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc bench_step_http(const bench_http *http) {
    uint32_t length = bench_pack(http, payload_room, sizeof payload_room);
    if (length == 0u) return EVTEST_ARG;
    return bench_step_at(BENCH_RECEIVED, payload_room, length, bench_now);
}

evtest_rc mcpserve_bench_route(const ev_step_refused *refused) {
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof *refused, .payload = refused, .time_us = bench_now,
                          .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    event.stored = false;
    delivered = evtest_kit_fold(&kit, &event);
    return delivered == EVTEST_OK ? evtest_kit_fold_outputs(&kit) : delivered;
}

evtest_rc mcpserve_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_now, .stored = false};
    return evtest_kit_fold(&kit, &event);
}

static uint32_t with_email(const void *fixed, uint32_t bytes, const char *email) {
    uint32_t length = (uint32_t)strlen(email);
    memcpy(payload_room, fixed, bytes);
    memcpy(payload_room + bytes, email, length);
    return bytes + length;
}

evtest_rc bench_known(uint64_t conn, uint32_t person, const char *email) {
    caller_known known = {conn, person, (uint16_t)strlen(email), 0};
    uint32_t length = with_email(&known, sizeof known, email);
    return bench_step_at(BENCH_KNOWN, payload_room, length, bench_now);
}

evtest_rc bench_caller_refused(uint64_t conn, uint8_t reason, const char *email) {
    caller_refused refused;
    uint32_t length = 0;
    memset(&refused, 0, sizeof refused);
    refused.conn = conn;
    refused.email_bytes = (uint16_t)strlen(email);
    refused.reason = reason;
    length = with_email(&refused, sizeof refused, email);
    return bench_step_at(BENCH_CALLER_REFUSED, payload_room, length, bench_now);
}

evtest_rc mcpserve_bench_tick(uint32_t missed, int64_t time_us) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    return bench_step_at(BENCH_TICK, &tick, sizeof tick, time_us);
}

evtest_rc bench_send_last(uint64_t conn) {
    http_send send = {conn, 0, 0, 0, 1, {0, 0, 0}};
    return mcpserve_bench_fold(BENCH_SEND, &send, sizeof send);
}

uint32_t mcpserve_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool bench_nth(uint16_t kind, uint32_t nth, bench_record *record) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < mcpserve_bench_outputs(); index++) {
        if (!evtest_output(&kit.bench, index, &record->head, &record->payload)) return false;
        if (record->head.kind != kind) continue;
        if (seen == nth) {
            record->kind = kind;
            return true;
        }
        seen++;
    }
    return false;
}

uint32_t mcpserve_bench_count(uint16_t kind) {
    bench_record record;
    uint32_t count = 0;
    while (bench_nth(kind, count, &record)) count++;
    return count;
}

uint32_t mcpserve_bench_answer(uint64_t conn, char *answer, uint32_t room) {
    bench_record record;
    uint32_t used = 0;
    for (uint32_t nth = 0; bench_nth(BENCH_SEND, nth, &record); nth++) {
        http_send send;
        memcpy(&send, record.payload, sizeof send);
        if (send.conn != conn || used + send.bytes > room) continue;
        memcpy(answer + used, record.payload + sizeof send, send.bytes);
        used += send.bytes;
    }
    return used;
}

const mcpserve_call *bench_call_of(uint64_t conn) {
    const mcpserve_calls *calls = bench_calls();
    for (uint32_t index = 0; calls != NULL && index < MCPSERVE_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u && calls->calls[index].pending.conn == conn) return &calls->calls[index];
    }
    return NULL;
}

uint32_t bench_used(void) {
    const mcpserve_calls *calls = bench_calls();
    uint32_t used = 0;
    for (uint32_t index = 0; calls != NULL && index < MCPSERVE_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u) used++;
    }
    return used;
}

static core_str_t part_of(const bench_http *http, uint8_t bit, const char *text) {
    if ((header_bits(http) & bit) == 0u) return (core_str_t){NULL, 0};
    return core_str_from_cstr(text == NULL ? "" : text);
}

uint32_t bench_oracle(const bench_http *http, const menu_oracle_mode *mode, char *answer, uint32_t room) {
    uint32_t body = http->body == NULL ? 0u : (http->body_bytes > 0u ? http->body_bytes : (uint32_t)strlen(http->body));
    mcp_in_t request = {part_of(http, HTTP_HEADER_VERSION, http->version), part_of(http, HTTP_HEADER_METHOD, http->method),
                        part_of(http, HTTP_HEADER_NAME, http->name), {http->body == NULL ? "" : http->body, body}};
    return menu_oracle_answer(&request, mode, answer, room);
}

static char ours[BENCH_ANSWER_ROOM];
static char theirs[BENCH_ANSWER_ROOM];

bool bench_same_answer(uint64_t conn, const bench_http *http, const menu_oracle_mode *mode) {
    uint32_t our_bytes = mcpserve_bench_answer(conn, ours, sizeof ours);
    uint32_t their_bytes = bench_oracle(http, mode, theirs, sizeof theirs);
    return our_bytes > 0u && our_bytes == their_bytes && memcmp(ours, theirs, our_bytes) == 0;
}

bool bench_envelope(uint32_t nth, call_request *request, core_str_t *args) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < mcpserve_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload)) return false;
        if (head.kind < BENCH_REQUEST_1 || head.kind > BENCH_REQUEST_1 + CALL_SYSTEM_MAX - 1u || seen++ != nth) continue;
        memcpy(request, payload, sizeof *request);
        *args = (core_str_t){(const char *)payload + sizeof *request, head.len - (uint32_t)sizeof *request};
        return true;
    }
    return false;
}
