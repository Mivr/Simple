#include "systems/club/d1/d1wire/tests/d1fx.h"

#include <string.h>

enum { POOL_ROOM = 1048576, ARENA_ROOM = 65536, ASKED_ROOM = 64, ARRIVAL_DEFAULT = 1290, PARTY_DEFAULT = 4 };

const char d1fx_account[] = "0123456789abcdef0123456789abcdef";
const char d1fx_database[] = "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b";
const char d1fx_token[] = "example-token-not-real";
const char d1fx_manage_key[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
const char d1fx_brand_1_id[] = "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d";
const char d1fx_brand_2_id[] = "7b8c9d0e-1f2a-4b3c-9d4e-5f6a7b8c9d0e";
const char d1fx_brand_1[] = "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://club.example/events Example Club";
const char d1fx_brand_2[] = "7b8c9d0e-1f2a-4b3c-9d4e-5f6a7b8c9d0e https://bar.example/nights Пример Бар";
const char d1fx_event_a[] = "11111111-2222-4333-8444-000000000001";
const char d1fx_event_b[] = "11111111-2222-4333-8444-000000000002";
const char d1fx_resv_a[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a01";
const char d1fx_resv_b[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a02";

static const char *const key_names[D1FX_KEYS] = {"D1_ACCOUNT", "D1_DATABASE", "D1_TOKEN",   "D1_MANAGE_KEY",
                                                 "D1_BRAND_1", "D1_BRAND_2",  "D1_BRAND_3", "D1_BRAND_4",
                                                 "D1_BRAND_5", "D1_BRAND_6",  "D1_BRAND_7", "D1_BRAND_8"};

static const char *const column_names[D1FX_COLS] = {
    "id",    "event", "tbl",    "party", "arrival", "status", "cancelled", "created", "updated", "lang",     "name", "phone",
    "email", "notes", "reason", "k",     "starts",  "ends",   "brand",     "series",  "extra",   "sold_out", "kind"};

static cal_slice_t g_cal;
static resv_slice_t g_core;
static resv_texts_t g_texts;
static d1wire_session_t g_session;
static d1fx_config_t g_config;
static ev_t g_commands[D1FX_COMMANDS_CAP];
static ev_t g_facts[RX_MAX_EMIT];
static size_t g_n_commands;
static long g_fail_at;
static size_t g_rejections;
static uint8_t g_hidden[CLUB_SLICE_IDS];
static char g_scratch[D1FX_SCRATCH_ROOM];
static char g_doc_room[D1FX_DOC_ROOM];
static core_buf_t g_doc;
static size_t g_rows_written;
static char g_pool[POOL_ROOM];
static size_t g_pool_used;
static _Alignas(64) uint8_t g_arena[ARENA_ROOM];

void d1fx_reset(void) {
    memset(&g_cal, 0, sizeof g_cal);
    memset(&g_core, 0, sizeof g_core);
    memset(&g_texts, 0, sizeof g_texts);
    memset(&g_session, 0, sizeof g_session);
    memset(&g_config, 0, sizeof g_config);
    memset(g_hidden, 0, sizeof g_hidden);
    g_n_commands = 0;
    g_fail_at = D1FX_NO_FAILURE;
    g_rejections = 0;
    g_config.value[D1FX_ACCOUNT] = d1fx_account;
    g_config.value[D1FX_DATABASE] = d1fx_database;
    g_config.value[D1FX_TOKEN] = d1fx_token;
    g_config.value[D1FX_MANAGE_KEY] = d1fx_manage_key;
    g_config.value[D1FX_BRAND_1] = d1fx_brand_1;
    g_config.value[D1FX_BRAND_1 + 1] = d1fx_brand_2;
}

d1fx_config_t *d1fx_config_values(void) { return &g_config; }

static core_str_t fake_get(void *ctx, core_str_t key) {
    d1fx_config_t *config = ctx;
    if (config->n_asked < ASKED_ROOM) config->asked[config->n_asked++] = key;
    for (size_t pos = 0; pos < D1FX_KEYS; pos++) {
        if (core_str_eq(key, core_str_from_cstr(key_names[pos])) && config->value[pos] != NULL) {
            return core_str_from_cstr(config->value[pos]);
        }
    }
    return (core_str_t){NULL, 0};
}

club_config_t d1fx_config(void) { return (club_config_t){&g_config, fake_get}; }

static const void *slice_of(void *ctx, uint8_t slice) {
    (void)ctx;
    if (slice >= CLUB_SLICE_IDS || g_hidden[slice]) return NULL;
    if (slice == CLUB_SLICE_CALENDAR) return &g_cal;
    if (slice == RESV_SLICE_CORE) return &g_core;
    if (slice == RESV_SLICE_TEXTS) return &g_texts;
    return NULL;
}

club_slices_t d1fx_slices(void) { return (club_slices_t){NULL, slice_of}; }

void d1fx_hide_slice(uint8_t slice) { g_hidden[slice] = 1; }

d1wire_session_t *d1fx_session(void) { return &g_session; }
cal_slice_t *d1fx_cal(void) { return &g_cal; }
resv_slice_t *d1fx_resv(void) { return &g_core; }
resv_texts_t *d1fx_texts(void) { return &g_texts; }

void d1fx_id(const char *uuid, uint8_t ident[16]) {
    memset(ident, 0, 16);
    (void)club_id_from_uuid_text(ident, uuid, strlen(uuid));
}

core_str_t d1fx_str(const char *text) { return core_str_from_cstr(text); }

const ev_type_t *d1fx_row_of(uint16_t type) {
    for (size_t pos = 0; pos < cal_n_types; pos++) {
        if (cal_types[pos].id == type) return &cal_types[pos];
    }
    for (size_t pos = 0; pos < resv_n_types; pos++) {
        if (resv_types[pos].id == type) return &resv_types[pos];
    }
    return NULL;
}

ev_t d1fx_event(uint16_t type, const void *payload, size_t count) {
    ev_t event;
    memset(&event, 0, sizeof event);
    (void)ev_put(&event, d1fx_row_of(type), payload, count);
    return event;
}

static bool is_calendar_command(uint16_t type) { return type >= CAL_PUT_EVENT && type <= CAL_DROP_SERIES_GAP; }

static bool is_resv_command(uint16_t type) { return type >= RESV_PUT && type <= RESV_FAIL; }

static void fold_all(const ev_t *facts, size_t count, bool calendar) {
    for (size_t pos = 0; pos < count; pos++) {
        if (facts[pos].h.type == CAL_REJECTED || facts[pos].h.type == RESV_REJECTED) g_rejections++;
        if (calendar) {
            cal_fold(&g_cal, &facts[pos]);
        } else {
            resv_fold(&g_core, &facts[pos]);
            resv_texts_fold(&g_texts, &facts[pos]);
        }
    }
}

static void react_and_fold(const ev_t *command) {
    ev_t *facts = g_facts;
    rx_emit_t emit = {facts, 0, RX_MAX_EMIT};
    const void *calendar[1] = {&g_cal};
    const void *resv[3] = {&g_core, &g_texts, &g_cal};
    bool is_calendar = is_calendar_command(command->h.type);
    if (is_calendar) cal_import_react(calendar, command, &emit);
    if (is_resv_command(command->h.type)) resv_react(resv, command, &emit);
    if (emit.n > emit.cap) {
        g_rejections++;
        emit.n = emit.cap;
    }
    fold_all(facts, emit.n, is_calendar);
}

static bool fake_command(void *ctx, const ev_t *command) {
    (void)ctx;
    if (g_fail_at >= 0 && (size_t)g_fail_at == g_n_commands) return false;
    if (g_n_commands < D1FX_COMMANDS_CAP) g_commands[g_n_commands] = *command;
    g_n_commands++;
    react_and_fold(command);
    return true;
}

club_commands_t d1fx_commands(void) { return (club_commands_t){NULL, fake_command}; }

size_t d1fx_n_commands(void) { return g_n_commands; }
const ev_t *d1fx_command_at(size_t pos) { return pos < g_n_commands && pos < D1FX_COMMANDS_CAP ? &g_commands[pos] : NULL; }
void d1fx_forget_commands(void) { g_n_commands = 0; }
void d1fx_fail_at(long pos) { g_fail_at = pos; }
size_t d1fx_rejections(void) { return g_rejections; }

bool d1fx_run(uint16_t type, const void *payload, size_t count) {
    ev_t command = d1fx_event(type, payload, count);
    if (command.h.type != type) return false;
    react_and_fold(&command);
    return true;
}

bool d1fx_build_in(const club_net_wanted_t *wanted, size_t scratch_cap, club_request_t *request) {
    club_config_t config = d1fx_config();
    club_slices_t slices = d1fx_slices();
    core_buf_t scratch;
    if (!core_buf_init(&scratch, g_scratch, scratch_cap)) return false;
    return d1wire_build(&g_session, &config, &slices, wanted, &scratch, request);
}

bool d1fx_build(const club_net_wanted_t *wanted, club_request_t *request) {
    return d1fx_build_in(wanted, sizeof g_scratch, request);
}

club_net_wanted_t d1fx_wanted(uint16_t operation, const void *arg, size_t count) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = 1;
    wanted.op = operation;
    wanted.adapter = CLUB_ADAPTER_D1;
    wanted.deadline_ms = operation == D1_OP_PUSH ? D1_DEADLINE_WRITE_MS : D1_DEADLINE_READ_MS;
    if (arg != NULL) memcpy(wanted.arg, arg, count < sizeof wanted.arg ? count : sizeof wanted.arg);
    return wanted;
}

static bool put_event(const char *uuid) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    d1fx_id(uuid, core.id);
    core.start_utc = D1FX_EVENT_START;
    core.end_utc = D1FX_EVENT_END;
    core.brand = 1;
    core.status = 1;
    return d1fx_run(CAL_PUT_EVENT, &core, sizeof core);
}

bool d1fx_prepare(void) {
    d1_arg_page_t page;
    club_net_wanted_t wanted;
    club_request_t request;
    memset(&page, 0, sizeof page);
    wanted = d1fx_wanted(D1_OP_EVENTS, &page, sizeof page);
    if (!d1fx_build(&wanted, &request)) return false;
    for (size_t pos = 0; pos < g_session.n_brands; pos++) {
        if (!d1fx_run(CAL_PUT_BRAND, &g_session.brand[pos].brand, sizeof(cal_brand_t))) return false;
    }
    return put_event(d1fx_event_a) && put_event(d1fx_event_b) && g_cal.n_events == 2;
}

static bool request_texts(uint32_t change, uint8_t bits, const char *const texts[RESV_TEXT_FIELDS]) {
    textparts_part_t part;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        bool wanted = texts != NULL && texts[field] != NULL && (bits & 1u << field) != 0;
        core_str_t text = wanted ? d1fx_str(texts[field]) : d1fx_str("");
        for (size_t pos = 0; pos < textparts_count(text); pos++) {
            if (!textparts_make(text, pos, &part)) return false;
            club_id_from_u32(part.owner, change);
            part.field = (uint8_t)(field + 1);
            if (!d1fx_run(RESV_REQUEST_TEXT, &part, sizeof part)) return false;
        }
    }
    return true;
}

uint32_t d1fx_request(const resv_request_t *request, const char *const texts[RESV_TEXT_FIELDS]) {
    uint32_t change = g_core.last_change + 1;
    if (!d1fx_run(RESV_REQUEST, request, sizeof *request) || resv_change(&g_core, change) == NULL) return 0;
    return request_texts(change, request->texts, texts) ? change : 0;
}

bool d1fx_put_resv(const char *uuid, const char *event, uint8_t status) {
    resv_core_t core;
    memset(&core, 0, sizeof core);
    d1fx_id(uuid, core.id);
    d1fx_id(event, core.event);
    memcpy(core.table, "B3", 2);
    core.created_utc = D1FX_NOW - 1000;
    core.updated_utc = D1FX_NOW - 1000;
    core.arrival_min = ARRIVAL_DEFAULT;
    core.party = PARTY_DEFAULT;
    core.status = status;
    memcpy(core.lang, "bg", 2);
    return d1fx_run(RESV_PUT, &core, sizeof core) && resv_view(&g_core, core.id, &(resv_view_t){0});
}

club_net_outcome_t d1fx_parse_in(const club_net_wanted_t *wanted, uint16_t status, core_str_t body,
                                 size_t arena_cap, uint8_t done[CLUB_NET_DONE_ARG_BYTES]) {
    core_arena_t arena;
    club_commands_t commands = d1fx_commands();
    if (!core_arena_init(&arena, g_arena, arena_cap < sizeof g_arena ? arena_cap : sizeof g_arena)) {
        return CLUB_NET_REFUSED;
    }
    return d1wire_parse(&g_session, wanted, status, body, &arena, &commands, done);
}

club_net_outcome_t d1fx_parse(const club_net_wanted_t *wanted, uint16_t status, core_str_t body,
                              uint8_t done[CLUB_NET_DONE_ARG_BYTES]) {
    return d1fx_parse_in(wanted, status, body, D1_PARSE_ARENA_BYTES, done);
}

void d1fx_doc_start(void) {
    (void)core_buf_init(&g_doc, g_doc_room, sizeof g_doc_room);
    g_rows_written = 0;
}

void d1fx_put(const char *text) { core_buf_put_str(&g_doc, d1fx_str(text)); }

void d1fx_put_row(const d1fx_row_t *row) {
    bool first = true;
    if (g_rows_written++ > 0) d1fx_put(",");
    d1fx_put("{");
    for (size_t pos = 0; pos < D1FX_COLS; pos++) {
        if (row->value[pos] == NULL) continue;
        d1fx_put(first ? "\"" : ",\"");
        d1fx_put(column_names[pos]);
        d1fx_put("\":");
        d1fx_put(row->value[pos]);
        first = false;
    }
    if (row->tail != NULL) d1fx_put(row->tail);
    d1fx_put("}");
}

void d1fx_open_rows(void) { d1fx_put("{\"result\":[{\"results\":["); }

void d1fx_close_rows(const char *result_tail, const char *top_tail) {
    d1fx_put("]");
    d1fx_put(result_tail != NULL ? result_tail : ",\"success\":true,\"meta\":{\"changes\":0}");
    d1fx_put("}]");
    d1fx_put(top_tail != NULL ? top_tail : ",\"errors\":[],\"messages\":[],\"success\":true");
    d1fx_put("}");
}

core_str_t d1fx_doc(void) { return core_buf_str(&g_doc); }

core_str_t d1fx_answer(const d1fx_row_t *rows, size_t count) {
    d1fx_doc_start();
    d1fx_open_rows();
    for (size_t pos = 0; pos < count; pos++) d1fx_put_row(&rows[pos]);
    d1fx_close_rows(NULL, NULL);
    return d1fx_doc();
}

static char *pool_take(size_t count) {
    char *pos;
    if (g_pool_used + count + 1 > sizeof g_pool) return NULL;
    pos = g_pool + g_pool_used;
    g_pool_used += count + 1;
    pos[count] = '\0';
    return pos;
}

const char *d1fx_quoted(const char *text) {
    size_t len = strlen(text);
    char *pos = pool_take(len + 2);
    if (pos == NULL) return "\"\"";
    pos[0] = '"';
    memcpy(pos + 1, text, len);
    pos[len + 1] = '"';
    return pos;
}

const char *d1fx_repeat(const char *unit, size_t times) {
    size_t len = strlen(unit);
    char *pos = pool_take(len * times);
    if (pos == NULL) return "";
    for (size_t count = 0; count < times; count++) memcpy(pos + count * len, unit, len);
    return pos;
}

d1fx_row_t d1fx_resv_row(const char *id_json) {
    d1fx_row_t row;
    memset(&row, 0, sizeof row);
    row.value[D1FX_COL_ID] = id_json;
    row.value[D1FX_COL_EVENT] = d1fx_quoted(d1fx_event_a);
    row.value[D1FX_COL_TBL] = "\"B3\"";
    row.value[D1FX_COL_PARTY] = "4";
    row.value[D1FX_COL_ARRIVAL] = "\"21:30\"";
    row.value[D1FX_COL_STATUS] = "\"active\"";
    row.value[D1FX_COL_CANCELLED] = "null";
    row.value[D1FX_COL_CREATED] = "\"2026-12-01T10:00:00Z\"";
    row.value[D1FX_COL_UPDATED] = "\"2026-12-01T10:05:00.250Z\"";
    row.value[D1FX_COL_LANG] = "\"bg\"";
    row.value[D1FX_COL_NAME] = "\"Мила Примерова\"";
    row.value[D1FX_COL_PHONE] = "\"+000 000 000 001\"";
    row.value[D1FX_COL_EMAIL] = "\"mila@example.com\"";
    row.value[D1FX_COL_NOTES] = "\"Близо до сцената\"";
    row.value[D1FX_COL_REASON] = "null";
    return row;
}

d1fx_row_t d1fx_changed_row(const char *id_json, const char *k_json) {
    d1fx_row_t row = d1fx_resv_row(id_json);
    row.value[D1FX_COL_K] = k_json;
    return row;
}

d1fx_row_t d1fx_event_row(const char *id_json) {
    d1fx_row_t row;
    memset(&row, 0, sizeof row);
    row.value[D1FX_COL_ID] = id_json;
    row.value[D1FX_COL_STARTS] = "\"2026-12-05T20:00:00+00:00\"";
    row.value[D1FX_COL_ENDS] = "\"2026-12-06T02:00:00+00:00\"";
    row.value[D1FX_COL_BRAND] = d1fx_quoted(d1fx_brand_1_id);
    row.value[D1FX_COL_STATUS] = "\"published\"";
    row.value[D1FX_COL_NAME] = "\"Зимна нощ\"";
    row.value[D1FX_COL_SERIES] = "null";
    row.value[D1FX_COL_EXTRA] = "null";
    row.value[D1FX_COL_SOLD_OUT] = "0";
    row.value[D1FX_COL_KIND] = "\"party\"";
    return row;
}

d1fx_row_t d1fx_series_row(const char *id_json, const char *name_json) {
    d1fx_row_t row;
    memset(&row, 0, sizeof row);
    row.value[D1FX_COL_ID] = id_json;
    row.value[D1FX_COL_NAME] = name_json;
    return row;
}

bool d1fx_contains(const void *bytes, size_t count, const char *needle) {
    const uint8_t *hay = bytes;
    size_t len = strlen(needle);
    for (size_t pos = 0; len > 0 && pos + len <= count; pos++) {
        if (memcmp(hay + pos, needle, len) == 0) return true;
    }
    return false;
}

bool d1fx_command_is(size_t pos, uint16_t type, const void *payload, size_t count) {
    ev_t want = d1fx_event(type, payload, count);
    const ev_t *got = d1fx_command_at(pos);
    return got != NULL && want.h.type == type && memcmp(got, &want, sizeof want) == 0;
}

size_t d1fx_count_type(uint16_t type) {
    size_t count = 0;
    for (size_t pos = 0; pos < g_n_commands && pos < D1FX_COMMANDS_CAP; pos++) {
        if (g_commands[pos].h.type == type) count++;
    }
    return count;
}

const char *d1fx_numbered_id(const char *prefix, size_t number) {
    char *pos = pool_take(36);
    size_t len = strlen(prefix);
    if (pos == NULL || len > 32) return "";
    memcpy(pos, prefix, len);
    for (size_t digit = 0; digit < 4; digit++) {
        pos[35 - digit] = (char)('0' + number % 10);
        number /= 10;
    }
    memset(pos + len, '0', 32 - len);
    return pos;
}
