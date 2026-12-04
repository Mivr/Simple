#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_direct.h"

enum { CHANGE = 5, ARRIVAL_LAST = 1799, MICROS = 1000000 };

static const int64_t at_us = 1796497200000000;

static const direct_setup full = {.scratch_bytes = sizeof(d1_request_scratch)};

static bool go_refused(const outcall_go *go) { return direct_go(go, &full) && direct_refused(); }

static bool go_sent(const outcall_go *go, bench_sent *sent) { return direct_go(go, &full) && direct_sent(sent); }

static uint32_t stored(uint8_t kind, uint8_t fields, const core_str_t texts[BENCH_TEXT_FIELDS], int64_t time_us) {
    reservations_requested request = fx_request(kind, fx_resv_a, fields);
    direct_open();
    direct_mirror(fx_resv_a, RESERVATIONS_STATUS_ACTIVE);
    request.change = CHANGE;
    request.party = 2;
    request.arrival_min = ARRIVAL_LAST;
    memcpy(request.table, "A1", 2);
    memcpy(request.lang, "bg", 2);
    return direct_request(&request, texts, time_us) ? CHANGE : 0;
}

static outcall_go changed_go(int64_t from_ms) {
    d1_arg_changed arg;
    memset(&arg, 0, sizeof arg);
    arg.from_ms = from_ms;
    return bench_go_of(D1_OP_RESV_CHANGED, &arg);
}

static void t_a_changed_key_outside_the_years_builds_nothing(ctest_t *t) {
    const int64_t extremes[2] = {INT64_MAX, 7258118400000};
    const int64_t before[3] = {INT64_MIN, -1, 0};
    outcall_go go;
    static bench_sent sent;
    direct_open();
    for (size_t place = 0; place < 2; place++) {
        go = changed_go(extremes[place]);
        CHECK(t, go_refused(&go));
    }
    for (size_t place = 0; place < 3; place++) {
        go = changed_go(before[place]);
        CHECK(t, go_sent(&go, &sent) && fx_contains(sent.body.ptr, sent.body.len, "[\"\",\"\",\"\"]"));
    }
    go = changed_go(1);
    CHECK(t, go_sent(&go, &sent));
    CHECK(t, fx_contains(sent.body.ptr, sent.body.len, "\"1970-01-01T00:00:00.001\""));
}

static void t_a_stored_arrival_above_1799_builds_nothing(ctest_t *t) {
    const uint8_t kinds[2] = {RESERVATIONS_KIND_UPDATE, RESERVATIONS_KIND_BOOK};
    const uint8_t fields[2] = {RESERVATIONS_CHANGE_ARRIVAL, RESERVATIONS_CHANGE_FIELDS_ALL};
    for (size_t place = 0; place < 2; place++) {
        reservations_requested request = fx_request(kinds[place], fx_resv_a, fields[place]);
        outcall_go go;
        static bench_sent sent;
        CHECK(t, stored(kinds[place], fields[place], NULL, at_us) == CHANGE);
        go = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(t, go_sent(&go, &sent) && fx_contains(sent.body.ptr, sent.body.len, "\"29:59\""));
        direct_open();
        request.change = CHANGE;
        request.arrival_min = UINT16_MAX;
        CHECK(t, direct_request(&request, NULL, at_us));
        go = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(t, go_refused(&go));
        request.arrival_min = ARRIVAL_LAST + 1;
        CHECK(t, direct_request(&request, NULL, at_us));
        go = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(t, go_refused(&go));
    }
}

static void t_a_stored_cancel_time_outside_the_years_builds_nothing(ctest_t *t) {
    const int64_t extremes[2] = {INT64_MAX, -MICROS};
    outcall_go go;
    static bench_sent sent;
    for (size_t place = 0; place < 2; place++) {
        CHECK(t, stored(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, NULL, extremes[place]) == CHANGE);
        go = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(t, go_refused(&go));
        go = direct_change_go(D1_OP_CHECK, CHANGE);
        CHECK(t, go_sent(&go, &sent));
    }
    CHECK(t, stored(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, NULL, 0) == CHANGE);
    go = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(t, go_sent(&go, &sent) && fx_contains(sent.body.ptr, sent.body.len, "\"1970-01-01T00:00:00Z\""));
    CHECK(t, stored(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, NULL, INT64_MIN) == CHANGE);
    go = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(t, go_sent(&go, &sent) && fx_contains(sent.body.ptr, sent.body.len, "\"1970-01-01T00:00:00Z\""));
}

static void t_invalid_utf8_in_a_stored_text_builds_nothing(ctest_t *t) {
    const core_str_t bad = {"ab\xff", 3};
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) {
        core_str_t texts[BENCH_TEXT_FIELDS] = {{NULL, 0}};
        outcall_go go;
        texts[0] = fx_str("Иван");
        texts[field] = bad;
        CHECK(t, stored(RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, texts, at_us) == CHANGE);
        go = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(t, field == RESERVATIONS_FIELD_REASON - 1 ? direct_go(&go, &full) && direct_outputs() == 1 : go_refused(&go));
    }
}

static void t_invalid_utf8_in_a_stored_table_or_lang_builds_nothing(ctest_t *t) {
    reservations_requested request = fx_request(RESERVATIONS_KIND_BOOK, fx_resv_a, RESERVATIONS_CHANGE_FIELDS_ALL);
    outcall_go go;
    direct_open();
    request.change = CHANGE;
    memcpy(request.lang, "\xff\xfe", 2);
    CHECK(t, direct_request(&request, NULL, at_us));
    go = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(t, go_refused(&go));
    memcpy(request.lang, "bg", 2);
    memcpy(request.table, "\xc3", 1);
    CHECK(t, direct_request(&request, NULL, at_us));
    go = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(t, go_refused(&go));
}

static void t_a_budget_above_the_maximum_is_capped(ctest_t *t) {
    d1_arg_page page;
    outcall_go go;
    static bench_sent sent;
    memset(&page, 0, sizeof page);
    go = bench_go_of(D1_OP_EVENTS, &page);
    go.budget_ms = UINT32_MAX;
    direct_open();
    CHECK(t, go_sent(&go, &sent));
    CHECK_EQ_U64(t, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
    go.budget_ms = OUTCALL_BUDGET_MAX_MS;
    CHECK(t, go_sent(&go, &sent));
    CHECK_EQ_U64(t, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
}

static void t_the_largest_stored_texts_fit_the_body_limit(ctest_t *t) {
    static char control[RESERVATIONS_NOTES_MAX + 1];
    const uint16_t most[BENCH_TEXT_FIELDS] = {RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX,
                                              RESERVATIONS_NOTES_MAX, RESERVATIONS_REASON_MAX};
    core_str_t texts[BENCH_TEXT_FIELDS];
    static bench_sent sent;
    outcall_go go;
    memset(control, 1, sizeof control);
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) texts[field] = (core_str_t){control, most[field]};
    CHECK(t, stored(RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, texts, at_us) == CHANGE);
    go = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(t, go_sent(&go, &sent));
    CHECK(t, sent.body.len > 6 * (RESERVATIONS_NAME_MAX + RESERVATIONS_NOTES_MAX));
    CHECK(t, sent.body.len <= CRED_BODY_MAX);
    texts[RESERVATIONS_FIELD_NOTES - 1].len = RESERVATIONS_NOTES_MAX + 1;
    CHECK(t, stored(RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, texts, at_us) == CHANGE);
    go = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(t, go_refused(&go));
}

CTEST_SUITE("d1_request_stored",
            {"a_changed_key_outside_the_years_builds_nothing", t_a_changed_key_outside_the_years_builds_nothing},
            {"a_stored_arrival_above_1799_builds_nothing", t_a_stored_arrival_above_1799_builds_nothing},
            {"a_stored_cancel_time_outside_the_years_builds_nothing",
             t_a_stored_cancel_time_outside_the_years_builds_nothing},
            {"invalid_utf8_in_a_stored_text_builds_nothing", t_invalid_utf8_in_a_stored_text_builds_nothing},
            {"invalid_utf8_in_a_stored_table_or_lang_builds_nothing",
             t_invalid_utf8_in_a_stored_table_or_lang_builds_nothing},
            {"a_budget_above_the_maximum_is_capped", t_a_budget_above_the_maximum_is_capped},
            {"the_largest_stored_texts_fit_the_body_limit", t_the_largest_stored_texts_fit_the_body_limit})
