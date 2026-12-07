#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { JDOM_ROOM = 262144, FACT_ROOM = 4096, REPEAT_ROOM = 16384, NUMBERED_ROOM = 40, HEX_BASE = 16, DIGIT_TEN = 10 };

const char fx_account[] = "0123456789abcdef0123456789abcdef";
const char fx_database[] = "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b";
const char d1_request_fx_token[] = "example-token-not-real";
const char fx_manage_key[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
const char fx_event_a[] = "11111111-2222-4333-8444-000000000001";
const char fx_event_b[] = "11111111-2222-4333-8444-000000000002";
const char fx_resv_a[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a01";
const char fx_resv_b[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a02";

static const bench_secrets default_secrets = {
    .name = {"D1_ACCOUNT", "D1_DATABASE", "D1_TOKEN", "D1_MANAGE_KEY"},
    .value = {fx_account, fx_database, d1_request_fx_token, fx_manage_key},
};

static _Alignas(8) unsigned char fact_room[FACT_ROOM];
static char repeat_room[REPEAT_ROOM];
static char numbered_room[NUMBERED_ROOM];

const bench_secrets *bench_default_secrets(void) { return &default_secrets; }

static int hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + DIGIT_TEN;
    return 0;
}

void d1_request_fx_id(const char *uuid, uint8_t identity[D1_ID_BYTES]) {
    size_t byte = 0;
    memset(identity, 0, D1_ID_BYTES);
    for (size_t place = 0; uuid[place] != '\0' && byte < D1_ID_BYTES; place++) {
        if (uuid[place] == '-') continue;
        identity[byte] = (uint8_t)(hex_value(uuid[place]) * HEX_BASE + hex_value(uuid[place + 1]));
        byte++;
        place++;
    }
}

core_str_t fx_str(const char *text) { return core_str_from_cstr(text); }

bool fx_contains(const void *bytes, size_t count, const char *needle) {
    size_t len = strlen(needle);
    const unsigned char *hay = bytes;
    for (size_t place = 0; len > 0 && place + len <= count; place++) {
        if (memcmp(hay + place, needle, len) == 0) return true;
    }
    return false;
}

const char *d1_request_fx_repeat(const char *unit, size_t times) {
    size_t len = strlen(unit);
    size_t used = 0;
    for (size_t time = 0; time < times && used + len < sizeof repeat_room; time++) {
        memcpy(repeat_room + used, unit, len);
        used += len;
    }
    repeat_room[used] = '\0';
    return repeat_room;
}

const char *d1_request_fx_numbered_id(const char *prefix, size_t number) {
    size_t len = strlen(prefix);
    memcpy(numbered_room, prefix, len);
    numbered_room[len] = (char)('0' + number / 100 % DIGIT_TEN);
    numbered_room[len + 1] = (char)('0' + number / DIGIT_TEN % DIGIT_TEN);
    numbered_room[len + 2] = (char)('0' + number % DIGIT_TEN);
    numbered_room[len + 3] = '\0';
    return numbered_room;
}

reservations_requested fx_request(uint8_t kind, const char *resv, uint8_t fields) {
    reservations_requested request;
    memset(&request, 0, sizeof request);
    if (resv != NULL) d1_request_fx_id(resv, request.resv);
    request.person = 7;
    request.kind = kind;
    request.fields = fields;
    return request;
}

uint32_t fx_requested(reservations_requested *fixed, uint32_t change, const char *const texts[BENCH_TEXT_FIELDS]) {
    uint16_t *lengths[BENCH_TEXT_FIELDS] = {&fixed->name_bytes, &fixed->phone_bytes, &fixed->email_bytes,
                                             &fixed->notes_bytes, &fixed->reason_bytes};
    uint32_t length = sizeof *fixed;
    fixed->change = change;
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) {
        const char *text = texts == NULL ? NULL : texts[field];
        *lengths[field] = (uint16_t)(text == NULL ? 0 : strlen(text));
        if (*lengths[field] > 0) fixed->texts |= (uint8_t)(1u << field);
        if (*lengths[field] > 0 && length + *lengths[field] <= sizeof fact_room) memcpy(fact_room + length, text, *lengths[field]);
        length += *lengths[field];
    }
    memcpy(fact_room, fixed, sizeof *fixed);
    if (length > sizeof fact_room) return 0;
    return d1_request_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, fact_room, length) == EVTEST_OK ? change : 0;
}

bool fx_mirror(const char *uuid, const char *event, uint8_t status) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    d1_request_fx_id(uuid, core.reservation);
    d1_request_fx_id(event, core.event);
    memcpy(core.table, "A1", 2);
    core.created_utc = BENCH_AT_UTC - 86400;
    core.updated_utc = BENCH_AT_UTC - 86400;
    core.arrival_min = 1200;
    core.party = 2;
    core.status = status;
    return d1_request_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_SET, &core, sizeof core) == EVTEST_OK;
}

bool fx_applied(uint32_t change) {
    reservations_outcome outcome;
    const outside_venue_entry *entry = outside_venue_entry_of(d1_request_bench_venue(), change);
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    if (entry != NULL) memcpy(outcome.resv, entry->request.resv, sizeof outcome.resv);
    return d1_request_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, &outcome, sizeof outcome) == EVTEST_OK;
}

bool fx_change_arg(uint32_t change, uint8_t rounds, d1_arg_change *arg) {
    outside_venue_outbound outbound;
    memset(arg, 0, sizeof *arg);
    if (!outside_venue_outbound_of(d1_request_bench_venue(), change, &outbound)) return false;
    return d1_request_change_arg(&outbound, rounds, arg);
}

uint32_t fx_prepared(reservations_requested *request, const char *const texts[BENCH_TEXT_FIELDS]) {
    uint8_t status = request->kind == RESERVATIONS_KIND_REINSTATE ? RESERVATIONS_STATUS_CANCELLED : RESERVATIONS_STATUS_ACTIVE;
    if (!d1_request_bench_open()) return 0;
    if (request->kind != RESERVATIONS_KIND_BOOK && !fx_mirror(fx_resv_a, fx_event_a, status)) return 0;
    return fx_requested(request, 1, texts);
}

bool fx_change_built(uint16_t operation, uint32_t change, uint8_t rounds, bench_sent *sent) {
    d1_arg_change arg;
    if (!fx_change_arg(change, rounds, &arg)) return false;
    return d1_request_bench_built(operation, &arg, sent);
}

static const json_value_t *parsed(core_str_t body) {
    static _Alignas(64) uint8_t room[JDOM_ROOM];
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    if (!core_arena_init(&arena, room, sizeof room)) return NULL;
    if (json_parse(&arena, body, NULL, &root, &offset) != JSON_OK) return NULL;
    return root;
}

bool fx_param_is(core_str_t body, size_t place, const char *want) {
    const json_value_t *root = parsed(body);
    core_str_t got = {NULL, 0};
    if (root == NULL || json_len(root) != 2) return false;
    return json_get_str(json_at(json_obj_get(root, fx_str("params")), place), &got) && core_str_eq(got, fx_str(want));
}

bool fx_sql_is(core_str_t body, const char *want) {
    const json_value_t *root = parsed(body);
    core_str_t got = {NULL, 0};
    return root != NULL && json_get_str(json_obj_get(root, fx_str("sql")), &got) && core_str_eq(got, fx_str(want));
}
