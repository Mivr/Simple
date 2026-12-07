#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { ASKED_MOST = 16, JDOM_ROOM = 65536, ARRIVAL_EIGHT = 1200, PARTY_TWO = 2, LISTINGS = 5, STARTS_SEEN = 3 };

static const char contract_token[] = "DtMWltMUzRDvkL4Eyy2s7RA7";
static const char *secret_texts[5] = {fx_account, fx_database, d1_request_fx_token, fx_manage_key, contract_token};

typedef struct asked_names {
    core_str_t names[ASKED_MOST];
    size_t count;
} asked_names;

static core_str_t recording_lookup(const void *context, core_str_t name, bool taken) {
    asked_names *asked = (asked_names *)(uintptr_t)context;
    const bench_secrets *secrets = bench_default_secrets();
    if (!taken && asked->count < ASKED_MOST) asked->names[asked->count++] = name;
    for (size_t index = 0; index < BENCH_SECRETS; index++) {
        if (core_str_eq(name, fx_str(secrets->name[index]))) return fx_str(secrets->value[index]);
    }
    return (core_str_t){NULL, 0};
}

static bool fill_asking(core_str_t template_bytes, uint32_t most, asked_names *asked) {
    static char room[BENCH_BODY_ROOM];
    cred_source source = {.lookup = recording_lookup, .context = asked};
    static cred_filled filled;
    core_buf_t buf;
    memset(&filled, 0, sizeof filled);
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    filled.out = &buf;
    filled.most = most;
    return cred_fill(template_bytes, &source, &filled) == CRED_OK;
}

static uint32_t booking(void) {
    const char *texts[BENCH_TEXT_FIELDS] = {"Иван Пример", NULL, NULL, NULL, NULL};
    reservations_requested request = fx_request(RESERVATIONS_KIND_BOOK, fx_resv_a, RESERVATIONS_CHANGE_FIELDS_ALL);
    d1_request_fx_id(fx_event_a, request.event);
    memcpy(request.table, "A1", 2);
    request.party = PARTY_TWO;
    request.arrival_min = ARRIVAL_EIGHT;
    memcpy(request.lang, "bg", 2);
    return fx_prepared(&request, texts);
}

static bool page_built(uint16_t operation, bench_sent *sent) {
    d1_arg_page page;
    memset(&page, 0, sizeof page);
    return d1_request_bench_open() && d1_request_bench_built(operation, &page, sent);
}

static void t_every_valid_key_gives_the_fixed_request_shape(ctest_t *test) {
    bench_sent sent;
    CHECK(test, page_built(D1_OP_EVENTS, &sent));
    CHECK(test, core_str_eq(sent.parts.method, fx_str("POST")));
    CHECK(test, core_str_eq(sent.parts.host, fx_str("api.cloudflare.com")));
    CHECK(test, core_str_eq(sent.parts.type, fx_str("application/json")));
    CHECK_EQ_U64(test, sent.parts.capture.len, 0);
    CHECK(test, cred_check(sent.parts.path) == CRED_OK && cred_check(sent.parts.auth) == CRED_OK);
    CHECK(test, cred_check(sent.parts.body) == CRED_OK);
    CHECK(test, core_str_eq(sent.path, fx_str("/client/v4/accounts/0123456789abcdef0123456789abcdef/d1/database/"
                                           "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b/query")));
    CHECK(test, core_str_eq(sent.auth, fx_str("Bearer example-token-not-real")));
    CHECK_EQ_U64(test, sent.fixed.capture_bytes, 0);
}

static void t_the_body_parses_with_jdom_and_carries_the_fixed_statement(ctest_t *test) {
    static _Alignas(64) uint8_t room[JDOM_ROOM];
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    bench_sent sent;
    CHECK(test, page_built(D1_OP_SERIES, &sent));
    CHECK(test, core_arena_init(&arena, room, sizeof room));
    CHECK(test, json_parse(&arena, sent.body, NULL, &root, &offset) == JSON_OK);
    CHECK_EQ_U64(test, json_len(root), 2);
    CHECK(test, fx_sql_is(sent.body, fx_sql_series));
    CHECK_EQ_U64(test, json_len(json_obj_get(root, fx_str("params"))), 1);
}

static bool upper_without_dots(core_str_t name) {
    for (size_t place = 0; place < name.len; place++) {
        char letter = name.ptr[place];
        if (!((letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_')) return false;
    }
    return name.len > 0;
}

static bool asked_only(const asked_names *asked, const char *const *names, size_t count) {
    if (asked->count != count) return false;
    for (size_t index = 0; index < count; index++) {
        if (!core_str_eq(asked->names[index], fx_str(names[index])) || !upper_without_dots(asked->names[index])) return false;
    }
    return true;
}

static bool asked_by(core_str_t template_bytes, uint32_t most, const char *const *names, size_t count) {
    static asked_names asked;
    memset(&asked, 0, sizeof asked);
    return fill_asking(template_bytes, most, &asked) && asked_only(&asked, names, count);
}

static void t_only_upper_case_keys_without_dots_are_asked(ctest_t *test) {
    const char *path_names[2] = {"D1_ACCOUNT", "D1_DATABASE"};
    const char *auth_names[1] = {"D1_TOKEN"};
    const char *book_names[1] = {"D1_MANAGE_KEY"};
    static bench_sent sent;
    CHECK(test, page_built(D1_OP_RESV_ALL, &sent));
    CHECK(test, asked_by(sent.parts.path, CRED_PATH_MAX, path_names, 2));
    CHECK(test, asked_by(sent.parts.auth, CRED_AUTHORIZATION_MAX, auth_names, 1));
    CHECK(test, asked_by(sent.parts.body, CRED_BODY_MAX, NULL, 0));
    CHECK(test, fx_change_built(D1_OP_PUSH, booking(), 0, &sent));
    CHECK(test, asked_by(sent.parts.body, CRED_BODY_MAX, book_names, 1));
}

static void t_each_missing_required_key_builds_nothing(ctest_t *test) {
    bench_sent sent;
    core_str_t out;
    CHECK(test, fx_change_built(D1_OP_PUSH, booking(), 0, &sent));
    for (size_t missing = 0; missing < BENCH_SECRETS; missing++) {
        bench_secrets secrets = *bench_default_secrets();
        bool filled;
        secrets.value[missing] = NULL;
        filled = d1_request_bench_fill(sent.parts.path, CRED_PATH_MAX, &secrets, &out) == CRED_OK &&
                 d1_request_bench_fill(sent.parts.auth, CRED_AUTHORIZATION_MAX, &secrets, &out) == CRED_OK &&
                 d1_request_bench_fill(sent.parts.body, CRED_BODY_MAX, &secrets, &out) == CRED_OK;
        CHECK(test, !filled);
    }
}

static bool holds_no_secret(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (d1_request_bench_outputs() != 1 || !d1_request_bench_output(0, &head, &payload)) return false;
    for (size_t index = 0; index < sizeof secret_texts / sizeof secret_texts[0]; index++) {
        if (fx_contains(payload, head.len, secret_texts[index])) return false;
    }
    return true;
}

static void t_no_secret_in_any_event(ctest_t *test) {
    const uint16_t ops[3] = {D1_OP_RESV_ALL, D1_OP_EVENTS, D1_OP_SERIES};
    bench_sent sent;
    for (size_t place = 0; place < 3; place++) {
        CHECK(test, page_built(ops[place], &sent));
        CHECK(test, holds_no_secret());
    }
    CHECK(test, fx_change_built(D1_OP_PUSH, booking(), 0, &sent));
    CHECK(test, holds_no_secret());
    CHECK(test, fx_contains(sent.body.ptr, sent.body.len, contract_token));
    CHECK(test, fx_change_built(D1_OP_CHECK, booking(), 0, &sent));
    CHECK(test, holds_no_secret());
}

static void t_manage_token_by_template_only(ctest_t *test) {
    bench_sent sent;
    CHECK(test, fx_change_built(D1_OP_PUSH, booking(), 0, &sent));
    CHECK(test, fx_contains(sent.parts.body.ptr, sent.parts.body.len, "D1_MANAGE_KEY"));
    CHECK(test, fx_contains(sent.parts.body.ptr, sent.parts.body.len, fx_resv_a));
    CHECK(test, !fx_contains(sent.parts.body.ptr, sent.parts.body.len, contract_token));
    CHECK(test, !fx_contains(sent.parts.body.ptr, sent.parts.body.len, fx_manage_key));
    CHECK(test, fx_param_is(sent.body, 9, contract_token));
    CHECK(test, fx_change_built(D1_OP_CHECK, booking(), 0, &sent));
    CHECK(test, !fx_contains(sent.parts.body.ptr, sent.parts.body.len, "D1_MANAGE_KEY"));
}

static void t_listings_set_to_blob(ctest_t *test) {
    const uint16_t ops[LISTINGS] = {D1_OP_RESV_CHANGED, D1_OP_RESV_ALL, D1_OP_RESV_MISSING, D1_OP_EVENTS, D1_OP_SERIES};
    uint8_t arg[D1_ARG_BYTES];
    bench_sent sent;
    CHECK(test, d1_request_bench_open() && fx_mirror(fx_resv_b, fx_event_a, RESERVATIONS_STATUS_ACTIVE));
    for (size_t place = 0; place < LISTINGS; place++) {
        memset(arg, 0, sizeof arg);
        if (ops[place] == D1_OP_RESV_MISSING) memset(arg + D1_ID_BYTES, 0xFF, D1_ID_BYTES);
        CHECK(test, d1_request_bench_built(ops[place], arg, &sent));
        CHECK_EQ_U64(test, sent.fixed.to_blob, 1);
    }
    CHECK(test, fx_change_built(D1_OP_PUSH, booking(), 0, &sent));
    CHECK_EQ_U64(test, sent.fixed.to_blob, 0);
    CHECK(test, fx_change_built(D1_OP_CHECK, booking(), 0, &sent));
    CHECK_EQ_U64(test, sent.fixed.to_blob, 0);
}

static void t_a_request_copies_the_go(ctest_t *test) {
    d1_arg_page page;
    outcall_go outgoing;
    bench_sent sent;
    memset(&page, 0, sizeof page);
    CHECK(test, d1_request_bench_open());
    outgoing = d1_request_bench_go_of(D1_OP_EVENTS, &page);
    outgoing.starts = STARTS_SEEN;
    outgoing.attempt = 2;
    CHECK(test, d1_request_bench_step_go(&outgoing) == EVTEST_OK && d1_request_bench_sent_of(&sent));
    CHECK_EQ_U64(test, sent.fixed.starts, STARTS_SEEN);
    CHECK_EQ_U64(test, sent.fixed.go_seq, d1_request_bench_go_seq());
    CHECK_EQ_I64(test, sent.fixed.start_by_us, outgoing.start_by_us);
    CHECK_EQ_I64(test, sent.fixed.deadline_us, outgoing.deadline_us);
    CHECK_EQ_U64(test, sent.fixed.budget_ms, BENCH_BUDGET_MS);
    CHECK_EQ_U64(test, sent.fixed.answer_max, OUTCALL_ANSWER_MAX);
}

CTEST_SUITE("d1_request_config",
            {"every_valid_key_gives_the_fixed_request_shape", t_every_valid_key_gives_the_fixed_request_shape},
            {"the_body_parses_with_jdom_and_carries_the_fixed_statement",
             t_the_body_parses_with_jdom_and_carries_the_fixed_statement},
            {"only_upper_case_keys_without_dots_are_asked", t_only_upper_case_keys_without_dots_are_asked},
            {"each_missing_required_key_builds_nothing", t_each_missing_required_key_builds_nothing},
            {"no_secret_in_any_event", t_no_secret_in_any_event},
            {"manage_token_by_template_only", t_manage_token_by_template_only},
            {"listings_set_to_blob", t_listings_set_to_blob},
            {"a_request_copies_the_go", t_a_request_copies_the_go})
