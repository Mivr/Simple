#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_direct.h"

enum { CHANGE = 5, ARRIVAL_LAST = 1799, MICROS = 1000000 };

static const int64_t at_us = 1796497200000000;

static const direct_setup full = {.scratch_bytes = sizeof(d1_request_scratch)};

static bool go_refused(const outcall_go *outgoing) { return d1_request_direct_go(outgoing, &full) && direct_refused(); }

static bool go_sent(const outcall_go *outgoing, bench_sent *sent) { return d1_request_direct_go(outgoing, &full) && d1_request_direct_sent(sent); }

static uint32_t stored(uint8_t kind, uint8_t fields, const core_str_t texts[BENCH_TEXT_FIELDS], int64_t time_us) {
    reservations_requested request = fx_request(kind, fx_resv_a, fields);
    d1_request_direct_open();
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
    return d1_request_bench_go_of(D1_OP_RESV_CHANGED, &arg);
}

static void t_a_changed_key_outside_the_years_builds_nothing(ctest_t *test) {
    const int64_t extremes[3] = {INT64_MAX, 7258118400000, 371086902374400000};
    const int64_t before[3] = {INT64_MIN, -1, 0};
    outcall_go outgoing;
    static bench_sent sent;
    d1_request_direct_open();
    for (size_t place = 0; place < 3; place++) {
        outgoing = changed_go(extremes[place]);
        CHECK(test, go_refused(&outgoing));
    }
    for (size_t place = 0; place < 3; place++) {
        outgoing = changed_go(before[place]);
        CHECK(test, go_sent(&outgoing, &sent) && fx_contains(sent.body.ptr, sent.body.len, "[\"\",\"\",\"\"]"));
    }
    outgoing = changed_go(1);
    CHECK(test, go_sent(&outgoing, &sent));
    CHECK(test, fx_contains(sent.body.ptr, sent.body.len, "\"1970-01-01T00:00:00.001\""));
}

static void t_a_stored_arrival_above_1799_builds_nothing(ctest_t *test) {
    const uint8_t kinds[2] = {RESERVATIONS_KIND_UPDATE, RESERVATIONS_KIND_BOOK};
    const uint8_t fields[2] = {RESERVATIONS_CHANGE_ARRIVAL, RESERVATIONS_CHANGE_FIELDS_ALL};
    for (size_t place = 0; place < 2; place++) {
        reservations_requested request = fx_request(kinds[place], fx_resv_a, fields[place]);
        outcall_go outgoing;
        static bench_sent sent;
        CHECK(test, stored(kinds[place], fields[place], NULL, at_us) == CHANGE);
        outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(test, go_sent(&outgoing, &sent) && fx_contains(sent.body.ptr, sent.body.len, "\"29:59\""));
        d1_request_direct_open();
        request.change = CHANGE;
        request.arrival_min = UINT16_MAX;
        CHECK(test, direct_request(&request, NULL, at_us));
        outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(test, go_refused(&outgoing));
        request.arrival_min = ARRIVAL_LAST + 1;
        CHECK(test, direct_request(&request, NULL, at_us));
        outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(test, go_refused(&outgoing));
    }
}

static void t_a_stored_cancel_time_outside_the_years_builds_nothing(ctest_t *test) {
    const int64_t extremes[2] = {INT64_MAX, -MICROS};
    outcall_go outgoing;
    static bench_sent sent;
    for (size_t place = 0; place < 2; place++) {
        CHECK(test, stored(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, NULL, extremes[place]) == CHANGE);
        outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(test, go_refused(&outgoing));
        outgoing = direct_change_go(D1_OP_CHECK, CHANGE);
        CHECK(test, go_sent(&outgoing, &sent));
    }
}

static void t_a_cancel_time_of_zero_or_int64_min_sends_1970(ctest_t *test) {
    outcall_go outgoing;
    static bench_sent sent;
    CHECK(test, stored(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, NULL, 0) == CHANGE);
    outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(test, go_sent(&outgoing, &sent) && fx_contains(sent.body.ptr, sent.body.len, "\"1970-01-01T00:00:00Z\""));
    CHECK(test, stored(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, NULL, INT64_MIN) == CHANGE);
    outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(test, go_sent(&outgoing, &sent) && fx_contains(sent.body.ptr, sent.body.len, "\"1970-01-01T00:00:00Z\""));
}

static void t_a_stored_change_kind_outside_one_to_four_builds_nothing(ctest_t *test) {
    const uint8_t kinds[3] = {0, RESERVATIONS_KIND_BOOK + 1, UINT8_MAX};
    for (size_t place = 0; place < 3; place++) {
        outcall_go outgoing;
        CHECK(test, stored(kinds[place], RESERVATIONS_CHANGE_FIELDS_ALL, NULL, at_us) == CHANGE);
        outgoing = direct_change_go(D1_OP_CHECK, CHANGE);
        CHECK(test, go_refused(&outgoing));
        outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(test, go_refused(&outgoing));
    }
}

static void t_invalid_utf8_in_a_stored_text_builds_nothing(ctest_t *test) {
    const core_str_t bad = {"ab\xff", 3};
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) {
        core_str_t texts[BENCH_TEXT_FIELDS] = {{NULL, 0}};
        outcall_go outgoing;
        texts[0] = fx_str("Иван");
        texts[field] = bad;
        CHECK(test, stored(RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, texts, at_us) == CHANGE);
        outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
        CHECK(test, field == RESERVATIONS_FIELD_REASON - 1 ? d1_request_direct_go(&outgoing, &full) && d1_request_direct_outputs() == 1
                : go_refused(&outgoing));
    }
}

static void t_invalid_utf8_in_a_stored_table_or_lang_builds_nothing(ctest_t *test) {
    reservations_requested request = fx_request(RESERVATIONS_KIND_BOOK, fx_resv_a, RESERVATIONS_CHANGE_FIELDS_ALL);
    outcall_go outgoing;
    d1_request_direct_open();
    request.change = CHANGE;
    memcpy(request.lang, "\xff\xfe", 2);
    CHECK(test, direct_request(&request, NULL, at_us));
    outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(test, go_refused(&outgoing));
    memcpy(request.lang, "bg", 2);
    memcpy(request.table, "\xc3", 1);
    CHECK(test, direct_request(&request, NULL, at_us));
    outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(test, go_refused(&outgoing));
}

static void t_a_budget_above_the_maximum_is_capped(ctest_t *test) {
    d1_arg_page page;
    outcall_go outgoing;
    static bench_sent sent;
    memset(&page, 0, sizeof page);
    outgoing = d1_request_bench_go_of(D1_OP_EVENTS, &page);
    outgoing.budget_ms = UINT32_MAX;
    d1_request_direct_open();
    CHECK(test, go_sent(&outgoing, &sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
    outgoing.budget_ms = OUTCALL_BUDGET_MAX_MS;
    CHECK(test, go_sent(&outgoing, &sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
}

static void t_the_largest_stored_texts_fit_the_body_limit(ctest_t *test) {
    static char control[RESERVATIONS_NOTES_MAX + 1];
    const uint16_t most[BENCH_TEXT_FIELDS] = {RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX,
                                              RESERVATIONS_NOTES_MAX, RESERVATIONS_REASON_MAX};
    core_str_t texts[BENCH_TEXT_FIELDS];
    static bench_sent sent;
    outcall_go outgoing;
    memset(control, 1, sizeof control);
    for (size_t field = 0; field < BENCH_TEXT_FIELDS; field++) texts[field] = (core_str_t){control, most[field]};
    CHECK(test, stored(RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, texts, at_us) == CHANGE);
    outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(test, go_sent(&outgoing, &sent));
    CHECK(test, sent.body.len > 6 * (RESERVATIONS_NAME_MAX + RESERVATIONS_NOTES_MAX));
    CHECK(test, sent.body.len <= CRED_BODY_MAX);
    texts[RESERVATIONS_FIELD_NOTES - 1].len = RESERVATIONS_NOTES_MAX + 1;
    CHECK(test, stored(RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL, texts, at_us) == CHANGE);
    outgoing = direct_change_go(D1_OP_PUSH, CHANGE);
    CHECK(test, go_refused(&outgoing));
}

CTEST_SUITE("d1_request_stored",
            {"a_changed_key_outside_the_years_builds_nothing", t_a_changed_key_outside_the_years_builds_nothing},
            {"a_stored_arrival_above_1799_builds_nothing", t_a_stored_arrival_above_1799_builds_nothing},
            {"a_stored_cancel_time_outside_the_years_builds_nothing",
             t_a_stored_cancel_time_outside_the_years_builds_nothing},
            {"a_cancel_time_of_zero_or_int64_min_sends_1970", t_a_cancel_time_of_zero_or_int64_min_sends_1970},
            {"a_stored_change_kind_outside_one_to_four_builds_nothing",
             t_a_stored_change_kind_outside_one_to_four_builds_nothing},
            {"invalid_utf8_in_a_stored_text_builds_nothing", t_invalid_utf8_in_a_stored_text_builds_nothing},
            {"invalid_utf8_in_a_stored_table_or_lang_builds_nothing",
             t_invalid_utf8_in_a_stored_table_or_lang_builds_nothing},
            {"a_budget_above_the_maximum_is_capped", t_a_budget_above_the_maximum_is_capped},
            {"the_largest_stored_texts_fit_the_body_limit", t_the_largest_stored_texts_fit_the_body_limit})
