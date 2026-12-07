#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

enum {
    DEC_04_2026 = 20791,
    JAN_01_2026 = 20454,
    MAR_03_2026 = 20515,
    NOV_01_2026 = 20758,
    JAN_01_2027 = 20819
};

static const char unknown_argument[] =
    "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset";

static void expect_error(ctest_t *test, const char *arguments, const char *message) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_FIND, arguments, message));
}

static void expect_found(ctest_t *test, const char *arguments, int32_t first_night, int32_t last_night) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, ask_bench_found_range(arguments, first_night, last_night));
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *test) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, ask_bench_broken(CALENDAR_ASK_FIND, "[1]"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_FIND, "null"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_FIND, "\"2026-12-04\""));
}

static void t_an_unknown_argument_names_the_six_arguments(ctest_t *test) {
    expect_error(test, "{\"day\":\"2026-12-04\"}", unknown_argument);
    expect_error(test, "{\"date\":\"2026-12-04\",\"series\":\"Twin\"}", unknown_argument);
    expect_error(test, "{\"day\":1,\"date\":\"bad\"}", unknown_argument);
}

static void t_date_with_a_range_argument_is_refused(ctest_t *test) {
    expect_error(test, "{\"date\":\"2026-12-04\",\"to_date\":\"2026-12-05\"}",
                 "give either date or from_date and to_date, not both");
    expect_error(test, "{\"date\":\"2026-12-04\",\"from_date\":\"2026-12-05\"}",
                 "give either date or from_date and to_date, not both");
    expect_error(test, "{\"date\":7,\"from_date\":\"x\",\"to_date\":\"y\"}",
                 "give either date or from_date and to_date, not both");
}

static void t_no_night_at_all_is_refused(ctest_t *test) {
    expect_error(test, "{}", "give date, or from_date and to_date");
    expect_error(test, "{\"brand\":\"Party Hall\"}", "give date, or from_date and to_date");
}

static void t_half_a_range_is_refused(ctest_t *test) {
    expect_error(test, "{\"from_date\":\"2026-12-04\"}", "from_date and to_date go together");
    expect_error(test, "{\"to_date\":\"2026-12-04\"}", "from_date and to_date go together");
}

static void t_a_date_that_is_not_a_date_is_refused(ctest_t *test) {
    expect_error(test, "{\"date\":\"4.12.2026\"}", "date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"date\":\"2026-02-29\"}", "date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"date\":20261204}", "date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"date\":null}", "date must be a date as YYYY-MM-DD");
}

static void t_range_dates_are_checked_from_date_first(ctest_t *test) {
    expect_error(test, "{\"from_date\":\"2026-13-01\",\"to_date\":\"2026-12-05\"}",
                 "from_date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"from_date\":\"2026-13-01\",\"to_date\":\"bad\"}", "from_date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"from_date\":\"2026-12-04\",\"to_date\":\"12/05\"}", "to_date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"from_date\":\"2026-12-04\",\"to_date\":5}", "to_date must be a date as YYYY-MM-DD");
}

static void t_a_range_that_ends_before_it_starts_is_refused(ctest_t *test) {
    expect_error(test, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
                 "to_date must not be before from_date");
}

static void t_sixty_two_nights_are_accepted_and_sixty_three_refused(ctest_t *test) {
    expect_error(test, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-04\"}", "the range is at most 62 nights");
    expect_found(test, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-03\"}", JAN_01_2026, MAR_03_2026);
    expect_found(test, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-01\"}", NOV_01_2026, JAN_01_2027);
    expect_error(test, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-02\"}", "the range is at most 62 nights");
}

static void t_a_bad_brand_is_refused(ctest_t *test) {
    expect_error(test, "{\"date\":\"2026-12-04\",\"brand\":3}", "brand must be a string");
    expect_error(test, "{\"date\":\"2026-12-04\",\"brand\":\"Nobody\"}", "unknown brand");
    expect_error(test, "{\"date\":\"2026-12-04\",\"brand\":\"\"}", "unknown brand");
}

static void t_a_bad_series_is_refused(ctest_t *test) {
    expect_error(test, "{\"date\":\"2026-12-04\",\"series_id\":7}", "series_id must be a string");
    expect_error(test, "{\"date\":\"2026-12-04\",\"series_id\":\"Nothing\"}", "unknown series");
    expect_error(test, "{\"date\":\"2026-12-04\",\"series_id\":\"\"}", "unknown series");
    expect_error(test, "{\"date\":\"2026-12-04\",\"series_id\":\"5e000000-0000-0000-0000-00000000000\"}",
                 "unknown series");
}

static void t_a_name_that_two_series_share_needs_the_id(ctest_t *test) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_FOUND, .first_night = DEC_04_2026,
                                  .last_night = DEC_04_2026, .series_given = 1};
    ask_bench_series_id(answered.series_id, 1);
    expect_error(test, "{\"date\":\"2026-12-04\",\"series_id\":\"TWIN\"}",
                 "more than one series has that name; give its id");
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_FIND,
                                  "{\"date\":\"2026-12-04\",\"series_id\":\"5e000000-0000-0000-0000-000000000001\"}",
                                  &answered));
}

static void t_a_bad_offset_is_refused(ctest_t *test) {
    expect_error(test, "{\"date\":\"2026-12-04\",\"offset\":-1}", "offset must be an integer, 0 or more");
    expect_error(test, "{\"date\":\"2026-12-04\",\"offset\":1.5}", "offset must be an integer, 0 or more");
    expect_error(test, "{\"date\":\"2026-12-04\",\"offset\":\"2\"}", "offset must be an integer, 0 or more");
    expect_error(test, "{\"date\":\"2026-12-04\",\"offset\":null}", "offset must be an integer, 0 or more");
}

static void t_checks_run_nights_then_brand_then_series_then_offset(ctest_t *test) {
    expect_error(test, "{\"date\":\"bad\",\"brand\":\"Nobody\"}", "date must be a date as YYYY-MM-DD");
    expect_error(test, "{\"date\":\"2026-12-04\",\"brand\":\"Nobody\",\"series_id\":7}", "unknown brand");
    expect_error(test, "{\"date\":\"2026-12-04\",\"series_id\":\"Nothing\",\"offset\":-1}", "unknown series");
}

static void t_presence_rules_run_before_formats(ctest_t *test) {
    expect_error(test, "{\"date\":1,\"from_date\":\"x\"}", "give either date or from_date and to_date, not both");
    expect_error(test, "{\"date\":null,\"to_date\":null}", "give either date or from_date and to_date, not both");
    expect_error(test, "{\"from_date\":5}", "from_date and to_date go together");
    expect_error(test, "{\"to_date\":\"not a date\",\"offset\":-1}", "from_date and to_date go together");
    expect_error(test, "{\"brand\":7,\"series_id\":8,\"offset\":\"x\"}", "give date, or from_date and to_date");
    expect_error(test, "{\"from_date\":\"bad\",\"to_date\":\"bad\"}", "from_date must be a date as YYYY-MM-DD");
}

CTEST_SUITE("calendar_ask_find",
            {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
            {"an_unknown_argument_names_the_six_arguments", t_an_unknown_argument_names_the_six_arguments},
            {"date_with_a_range_argument_is_refused", t_date_with_a_range_argument_is_refused},
            {"no_night_at_all_is_refused", t_no_night_at_all_is_refused},
            {"half_a_range_is_refused", t_half_a_range_is_refused},
            {"a_date_that_is_not_a_date_is_refused", t_a_date_that_is_not_a_date_is_refused},
            {"range_dates_are_checked_from_date_first", t_range_dates_are_checked_from_date_first},
            {"a_range_that_ends_before_it_starts_is_refused", t_a_range_that_ends_before_it_starts_is_refused},
            {"sixty_two_nights_are_accepted_and_sixty_three_refused",
             t_sixty_two_nights_are_accepted_and_sixty_three_refused},
            {"a_bad_brand_is_refused", t_a_bad_brand_is_refused}, {"a_bad_series_is_refused", t_a_bad_series_is_refused},
            {"a_name_that_two_series_share_needs_the_id", t_a_name_that_two_series_share_needs_the_id},
            {"a_bad_offset_is_refused", t_a_bad_offset_is_refused},
            {"checks_run_nights_then_brand_then_series_then_offset",
             t_checks_run_nights_then_brand_then_series_then_offset},
            {"presence_rules_run_before_formats", t_presence_rules_run_before_formats})
