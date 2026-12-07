#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { GET = MONEY_TOOL_GET_NIGHT_INCOME, LIST = MONEY_TOOL_LIST_INCOME };

static void t_event_id_and_date_give_the_same_night(ctest_t *test) {
    int32_t saturday = ask_money_bench_night("2026-12-05");
    CHECK(test, bench_example());
    CHECK(test, bench_night_is("{\"date\":\"2026-12-05\"}", saturday));
    CHECK(test, bench_night_is("{\"event_id\":\"3F1E9A52-7C4B-4D2E-9A61-0B5C8D7E2F10\"}", saturday));
    CHECK(test, bench_night_is("{\"event_id\":\"3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10\"}", saturday));
}

static void t_an_event_after_midnight_belongs_to_the_night_before(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event("0a000000-0000-4000-8000-000000000001", "2026-12-06", 2, 3));
    CHECK(test, ask_money_bench_event("0a000000-0000-4000-8000-000000000002", "2026-12-06", 12, 3));
    CHECK(test, bench_night_is("{\"event_id\":\"0a000000-0000-4000-8000-000000000001\"}", ask_money_bench_night("2026-12-05")));
    CHECK(test, bench_night_is("{\"event_id\":\"0a000000-0000-4000-8000-000000000002\"}", ask_money_bench_night("2026-12-06")));
}

static void t_the_first_and_last_nights_are_accepted(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event("0b000000-0000-4000-8000-000000000001", "2000-01-01", 12, 1));
    CHECK(test, ask_money_bench_event("0b000000-0000-4000-8000-000000000002", "2100-01-01", 11, 1));
    CHECK(test, ask_money_bench_event("0b000000-0000-4000-8000-000000000003", "2100-01-01", 12, 1));
    CHECK(test, bench_night_is("{\"date\":\"2000-01-01\"}", MONEY_NIGHT_MIN));
    CHECK(test, bench_night_is("{\"date\":\"2099-12-31\"}", MONEY_NIGHT_MAX));
    CHECK(test, bench_night_is("{\"event_id\":\"0b000000-0000-4000-8000-000000000001\"}", MONEY_NIGHT_MIN));
    CHECK(test, bench_night_is("{\"event_id\":\"0b000000-0000-4000-8000-000000000002\"}", MONEY_NIGHT_MAX));
    CHECK(test, ask_money_bench_refused(GET, "{\"event_id\":\"0b000000-0000-4000-8000-000000000003\"}",
                              "event_id: the event's night is not between 2000-01-01 and 2099-12-31."));
}

static void t_a_get_date_outside_the_nights_is_named(ctest_t *test) {
    static const char text[] = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_refused(GET, "{\"date\":\"1999-12-31\"}", text));
    CHECK(test, ask_money_bench_refused(GET, "{\"date\":\"2100-01-01\"}", text));
    CHECK(test, ask_money_bench_refused(GET, "{\"date\":null}", text));
    CHECK(test, ask_money_bench_refused(GET, "{\"date\":\"\"}", text));
}

static void t_a_from_date_outside_the_nights_is_named(ctest_t *test) {
    static const char text[] = "from_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":\"1999-12-31\",\"to_date\":\"2000-01-01\"}", text));
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":7}", text));
    CHECK(test, ask_money_bench_refused(LIST, "{\"to_date\":\"bad\",\"from_date\":\"2000-1-1\"}", text));
}

static void t_a_to_date_outside_the_nights_is_named(ctest_t *test) {
    static const char text[] = "to_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":\"2099-12-31\",\"to_date\":\"2100-01-01\"}", text));
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":\"2099-12-31\",\"to_date\":[]}", text));
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":\"2099-12-31\",\"to_date\":\"2099-12-31\",\"offset\":99}",
                              "offset: give a whole number from 0 to 62."));
}

static void t_sixty_two_nights_are_accepted_and_sixty_three_refused(ctest_t *test) {
    CHECK(test, bench_example());
    CHECK(test, bench_range_is("{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-01\"}", ask_money_bench_night("2026-11-01"),
                               ask_money_bench_night("2027-01-01"), 0));
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-02\"}",
                              "from_date, to_date: the range holds 63 nights; at most 62."));
}

static void t_a_list_answers_its_range_and_offset(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, bench_range_is("{\"offset\":5,\"to_date\":\"2026-12-07\",\"from_date\":\"2026-12-01\"}",
                               ask_money_bench_night("2026-12-01"), ask_money_bench_night("2026-12-07"), 5));
    CHECK(test, bench_range_is("{\"from_date\":\"2099-11-01\",\"to_date\":\"2099-12-31\"}", ask_money_bench_night("2099-11-01"),
                               MONEY_NIGHT_MAX, 0));
    CHECK(test, ask_money_bench_refused(LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\",\"offset\":-1}",
                              "to_date: must not be before from_date."));
}

static void t_a_get_carries_nothing_but_the_night(ctest_t *test) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    money_answered_money answered;
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, ask_money_bench_ask(GET, "{\"date\":\"2026-12-05\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, ask_money_bench_outputs(), 1);
    CHECK(test, bench_output_payload(0, &payload, &bytes));
    CHECK_EQ_U64(test, bytes, sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    CHECK_EQ_I64(test, answered.night, ask_money_bench_night("2026-12-05"));
    CHECK_EQ_I64(test, answered.first_night | answered.last_night | answered.offset | answered.text_bytes, 0);
    CHECK_EQ_I64(test, answered.reason | answered.replaced | answered.replaced_source, 0);
    CHECK_EQ_I64(test, answered.replaced_made_utc | answered.replaced_expected_cents, 0);
}

CTEST_SUITE("ask_money_read", {"event_id_and_date_give_the_same_night", t_event_id_and_date_give_the_same_night},
            {"an_event_after_midnight_belongs_to_the_night_before",
             t_an_event_after_midnight_belongs_to_the_night_before},
            {"the_first_and_last_nights_are_accepted", t_the_first_and_last_nights_are_accepted},
            {"a_get_date_outside_the_nights_is_named", t_a_get_date_outside_the_nights_is_named},
            {"a_from_date_outside_the_nights_is_named", t_a_from_date_outside_the_nights_is_named},
            {"a_to_date_outside_the_nights_is_named", t_a_to_date_outside_the_nights_is_named},
            {"sixty_two_nights_are_accepted_and_sixty_three_refused",
             t_sixty_two_nights_are_accepted_and_sixty_three_refused},
            {"a_list_answers_its_range_and_offset", t_a_list_answers_its_range_and_offset},
            {"a_get_carries_nothing_but_the_night", t_a_get_carries_nothing_but_the_night})
