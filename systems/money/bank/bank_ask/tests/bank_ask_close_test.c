#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum { LIST = BANK_ASK_TOOL_LIST_REQUESTS, MARK = BANK_ASK_TOOL_MARK_PAID, CANCEL = BANK_ASK_TOOL_CANCEL_REQUEST };

static bool story(void) {
    if (!bank_ask_bench_reset()) return false;
    bank_ask_bench_request(1, MONEY_BANK_REQUESTED, 0);
    bank_ask_bench_request(2, MONEY_BANK_REQUESTED, 0);
    return bank_ask_bench_preset();
}

static bank_answered_requests answer_of(uint8_t outcome, uint32_t request) {
    bank_answered_requests answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = outcome;
    answered.request = request;
    return answered;
}

static bool paid_before(uint16_t tool, const char *arguments, uint32_t request, int32_t paid_day) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, request);
    answered.refusal = BANK_REFUSAL_REQUEST_PAID;
    answered.paid_day = paid_day;
    return bench_requests_is(tool, arguments, &answered, "");
}

static bool cancelled_before(uint16_t tool, const char *arguments, uint32_t request) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, request);
    answered.refusal = BANK_REFUSAL_REQUEST_CANCELLED;
    return bench_requests_is(tool, arguments, &answered, "");
}

static bool listed_as(const char *arguments, uint8_t status, uint32_t request, uint32_t offset) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_READ, request);
    answered.status = status;
    answered.offset = offset;
    return bench_requests_is(LIST, arguments, &answered, "");
}

static void t_mark_paid_defaults_to_today_and_shows_the_request(ctest_t *test) {
    CHECK(test, story());
    bench_set_now(bench_local_us("2026-11-30", 15, 0));
    CHECK(test, bench_mark_is("{\"request_id\":1}", 1, bank_ask_bench_day("2026-11-30")));
    CHECK(test, bench_mark_is("{\"request_id\":2,\"paid_date\":\"2026-11-28\"}", 2, bank_ask_bench_day("2026-11-28")));
}

static void t_a_closed_request_is_refused_without_submitting(ctest_t *test) {
    int32_t paid = bank_ask_bench_day("2026-11-30");
    CHECK(test, story());
    bank_ask_bench_request(1, MONEY_BANK_PAID, paid);
    bank_ask_bench_request(2, MONEY_BANK_CANCELLED, 0);
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, paid_before(MARK, "{\"request_id\":1}", 1, paid));
    CHECK(test, paid_before(CANCEL, "{\"request_id\":1}", 1, paid));
    CHECK(test, cancelled_before(MARK, "{\"request_id\":2}", 2));
    CHECK(test, cancelled_before(CANCEL, "{\"request_id\":2}", 2));
}

static void t_cancel_shows_the_cancelled_request(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, bench_cancel_is("{\"request_id\":2}", 2));
}

static void t_one_request_shows_what_to_enter_while_open(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, listed_as("{\"request_id\":1,\"status\":\"paid\"}", BANK_LIST_PAID, 1, 0));
    CHECK(test, listed_as("{\"request_id\":1}", BANK_LIST_OPEN, 1, 0));
}

static void t_lists_filter_by_status_with_counted_headers(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, listed_as("{}", BANK_LIST_OPEN, 0, 0));
    CHECK(test, listed_as("{\"status\":\"open\"}", BANK_LIST_OPEN, 0, 0));
    CHECK(test, listed_as("{\"status\":\"paid\"}", BANK_LIST_PAID, 0, 0));
    CHECK(test, listed_as("{\"status\":\"cancelled\"}", BANK_LIST_CANCELLED, 0, 0));
    CHECK(test, listed_as("{\"status\":\"all\"}", BANK_LIST_ALL, 0, 0));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"status\":\"Open\"}", "status: give open, paid, cancelled or all."));
}

static void t_a_long_list_pages_by_fifty(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, listed_as("{\"offset\":50}", BANK_LIST_OPEN, 0, 50));
    CHECK(test, listed_as("{\"status\":\"all\",\"offset\":0}", BANK_LIST_ALL, 0, 0));
}

static void t_with_request_id_status_and_offset_are_still_checked(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":1,\"status\":\"x\"}", "status: give open, paid, cancelled or all."));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":1,\"offset\":-1}", "offset: give a whole number from 0 to 2048."));
    CHECK(test, listed_as("{\"request_id\":2,\"offset\":7}", BANK_LIST_OPEN, 2, 7));
}

static void t_a_request_beyond_the_count_is_not_found(ctest_t *test) {
    CHECK(test, story());
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":3}", "request_id: no request 3."));
    CHECK(test, bank_ask_bench_refused(CANCEL, "{\"request_id\":2048}", "request_id: no request 2048."));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":3}", "request_id: no request 3."));
}

static void t_the_paid_date_window_follows_the_call_time(ctest_t *test) {
    CHECK(test, story());
    bench_set_now(bench_local_us("2026-12-01", 0, 30));
    CHECK(test, bench_mark_is("{\"request_id\":1,\"paid_date\":\"2026-12-01\"}", 1, bank_ask_bench_day("2026-12-01")));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1,\"paid_date\":\"2025-11-29\"}",
                              "paid_date: give a date from 2025-11-30 to today."));
    bench_set_now(bench_local_us("2026-11-30", 23, 59));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1,\"paid_date\":\"2026-12-01\"}",
                              "paid_date: give a date from 2025-11-29 to today."));
}

static void t_a_default_paid_day_outside_the_days_is_not_valid(ctest_t *test) {
    bank_answered_requests answered = answer_of(BANK_OUTCOME_REFUSED, 1);
    answered.refusal = BANK_REFUSAL_NOT_VALID;
    answered.module_reason = BANK_PAYREQ_REJECT_BAD_DATE;
    CHECK(test, story());
    bench_set_now(INT64_MIN);
    CHECK(test, bench_requests_is(MARK, "{\"request_id\":1}", &answered, ""));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1,\"paid_date\":\"2026-11-30\"}",
                              "paid_date: give a date from 1970-01-01 to today."));
    bench_set_now(bench_local_us("2100-01-01", 12, 0));
    CHECK(test, bench_requests_is(MARK, "{\"request_id\":1}", &answered, ""));
    CHECK(test, bench_cancel_is("{\"request_id\":1}", 1));
}

CTEST_SUITE("bank_ask_close",
            {"mark_paid_defaults_to_today_and_shows_the_request", t_mark_paid_defaults_to_today_and_shows_the_request},
            {"a_closed_request_is_refused_without_submitting", t_a_closed_request_is_refused_without_submitting},
            {"cancel_shows_the_cancelled_request", t_cancel_shows_the_cancelled_request},
            {"one_request_shows_what_to_enter_while_open", t_one_request_shows_what_to_enter_while_open},
            {"lists_filter_by_status_with_counted_headers", t_lists_filter_by_status_with_counted_headers},
            {"a_long_list_pages_by_fifty", t_a_long_list_pages_by_fifty},
            {"with_request_id_status_and_offset_are_still_checked",
             t_with_request_id_status_and_offset_are_still_checked},
            {"a_request_beyond_the_count_is_not_found", t_a_request_beyond_the_count_is_not_found},
            {"the_paid_date_window_follows_the_call_time", t_the_paid_date_window_follows_the_call_time},
            {"a_default_paid_day_outside_the_days_is_not_valid", t_a_default_paid_day_outside_the_days_is_not_valid})
