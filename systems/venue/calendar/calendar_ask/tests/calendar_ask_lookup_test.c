#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

enum { DEC_04_2026 = 20791, LAST_DAY = 84005 };

static venue_calendar_calendar staged;

static calendar_answered found_on(int32_t night) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_FOUND, .first_night = night, .last_night = night};
    return answered;
}

static bool find_is(const char *arguments, const calendar_answered *answered) {
    return calendar_ask_bench_read_is(CALENDAR_ASK_FIND, arguments, answered);
}

static void t_brand_names_match_in_any_ascii_case(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING, .limit = 20, .brand = 1};
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"pARTY hALL\"}", &answered));
    answered.brand = 2;
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"GARDEN STAGE\"}", &answered));
}

static void t_bytes_above_ascii_match_only_exactly(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING, .limit = 20, .brand = 4};
    CHECK(test, calendar_ask_bench_standard() && ask_bench_brand(4, "Zala \xD0\x91"));
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"ZALA \xD0\x91\"}", &answered));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_UPCOMING, "{\"brand\":\"zala \xD0\xB1\"}", "unknown brand"));
}

static void t_a_brand_named_with_nothing_matches_an_empty_name(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING, .limit = 20, .brand = 8};
    CHECK(test, calendar_ask_bench_standard() && ask_bench_brand(8, ""));
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"\"}", &answered));
}

static void t_a_brand_name_of_28_bytes_matches_without_a_terminator(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING, .limit = 20, .brand = 3};
    CHECK(test, calendar_ask_bench_standard() && ask_bench_brand(3, "Twenty Eight Bytes Of Brand!"));
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, "{\"brand\":\"twenty eight bytes of brand!\"}", &answered));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_UPCOMING, "{\"brand\":\"Twenty Eight Bytes Of Brand\"}", "unknown brand"));
}

static void t_series_names_match_in_any_ascii_case(ctest_t *test) {
    calendar_answered answered = found_on(DEC_04_2026);
    answered.series_given = 1;
    ask_bench_series_id(answered.series_id, 3);
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, find_is("{\"date\":\"2026-12-04\",\"series_id\":\"monthly EXAMPLE\"}", &answered));
}

static void t_a_uuid_series_is_taken_as_given_even_unknown(ctest_t *test) {
    calendar_answered answered = found_on(DEC_04_2026);
    answered.series_given = 1;
    ask_bench_series_id(answered.series_id, 0xab9);
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, find_is("{\"date\":\"2026-12-04\",\"series_id\":\"5e000000-0000-0000-0000-000000000ab9\"}", &answered));
    CHECK(test, find_is("{\"date\":\"2026-12-04\",\"series_id\":\"5E000000-0000-0000-0000-000000000AB9\"}", &answered));
}

static void t_a_removed_series_is_not_matched_by_name(ctest_t *test) {
    calendar_drop_series dropped;
    ask_bench_series_id(dropped.series_id, 3);
    CHECK(test, calendar_ask_bench_standard());
    CHECK_EQ_I64(test, ask_bench_fold(CALENDAR_SERIES_REMOVED, &dropped, sizeof dropped, false), EVTEST_OK);
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_FIND, "{\"date\":\"2026-12-04\",\"series_id\":\"Monthly Example\"}",
                                  "unknown series"));
}

static void t_a_second_record_of_one_series_is_not_counted(ctest_t *test) {
    calendar_answered answered = found_on(DEC_04_2026);
    answered.series_given = 1;
    ask_bench_series_id(answered.series_id, 7);
    memset(&staged, 0, sizeof staged);
    ask_bench_series_id(staged.series[2].series_id, 7);
    ask_bench_series_id(staged.series[5].series_id, 7);
    memcpy(staged.series[2].name, "Doubled", 7);
    memcpy(staged.series[5].name, "Doubled", 7);
    memset(staged.series[9].name, 'x', VENUE_CALENDAR_TEXT);
    CHECK(test, calendar_ask_bench_open());
    CHECK_EQ_I64(test, evtest_kit_preset(calendar_ask_bench_kit(), "venue.calendar", &staged, sizeof staged), EVTEST_OK);
    CHECK(test, find_is("{\"date\":\"2026-12-04\",\"series_id\":\"doubled\"}", &answered));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_FIND, "{\"date\":\"2026-12-04\",\"series_id\":\"\"}", "unknown series"));
}

static void t_an_empty_series_name_never_matches(ctest_t *test) {
    CHECK(test, calendar_ask_bench_standard() && ask_bench_series(4, ""));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_FIND, "{\"date\":\"2026-12-04\",\"series_id\":\"\"}", "unknown series"));
}

static void t_find_carries_brand_series_and_offset(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_FOUND_RANGE, .first_night = DEC_04_2026,
                                  .last_night = DEC_04_2026 + 2, .brand = 2, .series_given = 1, .offset = 7};
    ask_bench_series_id(answered.series_id, 3);
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, find_is("{\"offset\":7,\"series_id\":\"Monthly Example\",\"brand\":\"garden stage\","
                        "\"to_date\":\"2026-12-06\",\"from_date\":\"2026-12-04\"}",
                        &answered));
    answered.offset = INT64_MAX;
    CHECK(test, find_is("{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-06\",\"brand\":\"Garden Stage\","
                        "\"series_id\":\"Monthly Example\",\"offset\":9223372036854775807}",
                        &answered));
}

static void t_the_first_and_last_days_are_accepted(ctest_t *test) {
    calendar_answered answered = found_on(0);
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, find_is("{\"date\":\"1970-01-01\"}", &answered));
    answered = found_on(LAST_DAY);
    CHECK(test, find_is("{\"date\":\"2199-12-31\"}", &answered));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_FIND, "{\"date\":\"2200-01-01\"}", "date must be a date as YYYY-MM-DD"));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_FIND, "{\"date\":\"1969-12-31\"}", "date must be a date as YYYY-MM-DD"));
}

static void t_a_date_answers_found(ctest_t *test) {
    calendar_answered answered = found_on(DEC_04_2026);
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, find_is("{\"date\":\"2026-12-04\"}", &answered));
    answered = found_on(LAST_DAY);
    answered.brand = 1;
    CHECK(test, find_is("{\"brand\":\"Party Hall\",\"date\":\"2199-12-31\"}", &answered));
}

static void t_a_range_of_one_night_answers_found_range(ctest_t *test) {
    calendar_answered answered = found_on(DEC_04_2026);
    answered.outcome = CALENDAR_OUTCOME_FOUND_RANGE;
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, find_is("{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-04\"}", &answered));
    answered.last_night = DEC_04_2026 + 61;
    CHECK(test, find_is("{\"to_date\":\"2027-02-03\",\"from_date\":\"2026-12-04\"}", &answered));
}

static void t_arguments_are_refused(ctest_t *test) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, ask_bench_broken(CALENDAR_ASK_SERIES, "[1]"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_SERIES, "null"));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_SERIES, "{\"x\":1}", "list_series takes no arguments"));
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_SERIES, "{\"date\":\"2026-12-04\"}", "list_series takes no arguments"));
}

static void t_list_series_reads_with_no_arguments(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_SERIES};
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_SERIES, "{}", &answered));
}

CTEST_SUITE("calendar_ask_lookup", {"brand_names_match_in_any_ascii_case", t_brand_names_match_in_any_ascii_case},
            {"bytes_above_ascii_match_only_exactly", t_bytes_above_ascii_match_only_exactly},
            {"a_brand_named_with_nothing_matches_an_empty_name", t_a_brand_named_with_nothing_matches_an_empty_name},
            {"a_brand_name_of_28_bytes_matches_without_a_terminator",
             t_a_brand_name_of_28_bytes_matches_without_a_terminator},
            {"series_names_match_in_any_ascii_case", t_series_names_match_in_any_ascii_case},
            {"a_uuid_series_is_taken_as_given_even_unknown", t_a_uuid_series_is_taken_as_given_even_unknown},
            {"a_removed_series_is_not_matched_by_name", t_a_removed_series_is_not_matched_by_name},
            {"a_second_record_of_one_series_is_not_counted", t_a_second_record_of_one_series_is_not_counted},
            {"an_empty_series_name_never_matches", t_an_empty_series_name_never_matches},
            {"find_carries_brand_series_and_offset", t_find_carries_brand_series_and_offset},
            {"the_first_and_last_days_are_accepted", t_the_first_and_last_days_are_accepted},
            {"a_date_answers_found", t_a_date_answers_found},
            {"a_range_of_one_night_answers_found_range", t_a_range_of_one_night_answers_found_range},
            {"arguments_are_refused", t_arguments_are_refused},
            {"list_series_reads_with_no_arguments", t_list_series_reads_with_no_arguments})
