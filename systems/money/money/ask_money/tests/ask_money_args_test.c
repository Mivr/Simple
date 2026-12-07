#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { GET = MONEY_TOOL_GET_NIGHT_INCOME, LIST = MONEY_TOOL_LIST_INCOME, SET = MONEY_TOOL_SET_NIGHT_FORECAST };

static const char night_error[] = ": give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";

static bench_book book;

static void check_error(ctest_t *test, uint16_t tool, const char *arguments, const char *message) {
    CHECK(test, ask_money_bench_refused(tool, arguments, message));
    CHECK(test, strchr(message, '\n') == NULL);
}

static void check_night_error(ctest_t *test, uint16_t tool, const char *arguments, const char *name) {
    static char expected[160];
    strcpy(expected, name);
    strcat(expected, night_error);
    check_error(test, tool, arguments, expected);
}

static void t_get_needs_exactly_one_of_date_and_event_id(ctest_t *test) {
    CHECK(test, bench_example());
    check_error(test, GET, "{}", "give either date or event_id.");
    check_error(test, GET, "{\"date\":\"2026-12-05\",\"event_id\":\"3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10\"}",
                "give either date or event_id.");
    check_error(test, GET, "{\"date\":null,\"event_id\":null}", "give either date or event_id.");
}

static void t_get_refuses_bad_dates(ctest_t *test) {
    CHECK(test, bench_example());
    check_night_error(test, GET, "{\"date\":\"2026-12-5\"}", "date");
    check_night_error(test, GET, "{\"date\":\"1999-12-31\"}", "date");
    check_night_error(test, GET, "{\"date\":\"2100-01-01\"}", "date");
    check_night_error(test, GET, "{\"date\":\"2026-02-30\"}", "date");
    check_night_error(test, GET, "{\"date\":20261205}", "date");
    check_night_error(test, GET, "{\"date\":\"2026-12-05 \"}", "date");
}

static void t_get_refuses_bad_and_unknown_events(ctest_t *test) {
    CHECK(test, bench_example());
    check_error(test, GET, "{\"event_id\":\"3f1e9a527c4b4d2e9a610b5c8d7e2f10\"}", "event_id: not a UUID.");
    check_error(test, GET, "{\"event_id\":7}", "event_id: not a UUID.");
    check_error(test, GET, "{\"event_id\":\"3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f11\"}",
                "event_id: no event with this id in the calendar.");
    check_error(test, GET, "{\"event_id\":\"99999999-2222-4333-8444-555555555555\"}",
                "event_id: no event with this id in the calendar.");
    check_error(test, GET, "{\"event_id\":\"11111111-2222-4333-8444-555555555555\"}",
                "event_id: the event's night is not between 2000-01-01 and 2099-12-31.");
}

static void t_every_tool_names_an_unknown_argument(ctest_t *test) {
    CHECK(test, bench_example());
    check_error(test, GET, "{\"date\":\"2026-12-05\",\"night\":1}", "unknown argument: night.");
    check_error(test, LIST, "{\"from\":\"2026-12-05\",\"to_date\":\"2026-12-05\"}", "unknown argument: from.");
    check_error(test, SET, "{\"date\":\"2026-12-05\",\"expected\":1,\"source\":2}", "unknown argument: source.");
    check_error(test, GET,
                "{\"x\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
                "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
                "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\":1}",
                "unknown argument: x\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
                "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
                "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9.");
}

static void t_an_unknown_key_keeps_its_control_bytes(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_refused(GET, "{\"a\\u0001b\":1}", "unknown argument: a\x01" "b."));
    CHECK(test, ask_money_bench_refused(LIST, "{\"line\\u0007\":1,\"to_date\":1}", "unknown argument: line\x07."));
    CHECK(test, ask_money_bench_refused(SET, "{\"date\":1,\"\\u007f\":1}", "unknown argument: \x7f."));
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *test) {
    CHECK(test, bench_example());
    CHECK(test, bench_broken(GET, "[1]"));
    CHECK(test, bench_broken(LIST, "\"x\""));
    CHECK(test, bench_broken(SET, "null"));
}

static void t_list_needs_both_dates_in_order(ctest_t *test) {
    CHECK(test, bench_example());
    check_error(test, LIST, "{}", "from_date: required.");
    check_error(test, LIST, "{\"to_date\":\"2026-12-05\"}", "from_date: required.");
    check_error(test, LIST, "{\"from_date\":\"2026-12-05\"}", "to_date: required.");
    check_night_error(test, LIST, "{\"from_date\":\"2026-13-05\",\"to_date\":\"2026-12-05\"}", "from_date");
    check_night_error(test, LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2100-01-01\"}", "to_date");
    check_error(test, LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
                "to_date: must not be before from_date.");
    check_error(test, LIST, "{\"from_date\":\"2000-01-01\",\"to_date\":\"2099-12-31\"}",
                "from_date, to_date: the range holds 36525 nights; at most 62.");
}

static void t_list_offset_is_a_whole_number_up_to_the_range_limit(ctest_t *test) {
    static const char message[] = "offset: give a whole number from 0 to 62.";
    int32_t night = ask_money_bench_night("2026-12-05");
    CHECK(test, bench_example());
    check_error(test, LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":-1}", message);
    check_error(test, LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":63}", message);
    check_error(test, LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":1.0}", message);
    check_error(test, LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":\"1\"}", message);
    CHECK(test, bench_range_is("{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":62}", night, night,
                               62));
    CHECK(test, bench_range_is("{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":1}", night, night,
                               1));
    CHECK(test, bench_range_is("{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"offset\":-0}", night, night,
                               0));
}

static void t_set_needs_date_and_expected(ctest_t *test) {
    CHECK(test, bench_example());
    check_error(test, SET, "{}", "date: required.");
    check_error(test, SET, "{\"expected\":10}", "date: required.");
    check_error(test, SET, "{\"date\":\"2026-12-05\"}", "expected: required.");
    check_night_error(test, SET, "{\"date\":\"05.12.2026\",\"expected\":10}", "date");
}

static void t_bind_needs_every_slice_and_a_call(ctest_t *test) {
    static const char arguments[] = "{\"date\":\"2026-12-05\"}";
    call_request call = ask_money_bench_call(GET, sizeof arguments - 1u);
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                         .scratch_bytes = sizeof(ask_money_scratch), .venue = NULL};
    money_answered_money answered;
    CHECK(test, bench_example());
    book.without_state = true;
    ask_money_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_kind, MONEY_ANSWERED_MONEY);
    memcpy(&answered, book.bytes, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_BROKEN);
    CHECK(test, book.reserved_bytes == sizeof answered + 32u);
    CHECK(test, memcmp(book.bytes + sizeof answered, "the money data is not available.", 32) == 0);
    book.without_state = false;
    ask_money_bench_direct(&scene, &call, &book);
    memcpy(&answered, book.bytes, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_READ);
    CHECK(test, bench_broken(GET, ""));
}

CTEST_SUITE("ask_money_args",
            {"get_needs_exactly_one_of_date_and_event_id", t_get_needs_exactly_one_of_date_and_event_id},
            {"get_refuses_bad_dates", t_get_refuses_bad_dates},
            {"get_refuses_bad_and_unknown_events", t_get_refuses_bad_and_unknown_events},
            {"every_tool_names_an_unknown_argument", t_every_tool_names_an_unknown_argument},
            {"an_unknown_key_keeps_its_control_bytes", t_an_unknown_key_keeps_its_control_bytes},
            {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
            {"list_needs_both_dates_in_order", t_list_needs_both_dates_in_order},
            {"list_offset_is_a_whole_number_up_to_the_range_limit",
             t_list_offset_is_a_whole_number_up_to_the_range_limit},
            {"set_needs_date_and_expected", t_set_needs_date_and_expected},
            {"bind_needs_every_slice_and_a_call", t_bind_needs_every_slice_and_a_call})
