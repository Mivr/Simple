#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/caltool/tests/cthub.h"

enum { EVENT_START = 1796414400, EVENT_END = 1796443200 };

static const char unknown_argument[] =
    "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset";

static bool setup(void) {
    return cth_open() && cth_brand(1, "Party Hall") && cth_brand(2, "Garden Stage") && cth_series(1, "Twin") &&
           cth_series(2, "twin") && cth_series(3, "Monthly Example") &&
           cth_published(1, EVENT_START, EVENT_END, "Example Night") && cth_in_series(1, 3);
}

static void expect_error(ctest_t *t, const char *args_json, const char *message) {
    bool is_error = false;
    CHECK(t, setup());
    CHECK(t, cth_call(CTH_FIND, args_json, CTH_TEXT_CAP, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, cth_text(), message);
}

static void expect_found(ctest_t *t, const char *args_json, const char *first_line) {
    bool is_error = true;
    CHECK(t, setup());
    CHECK(t, cth_call(CTH_FIND, args_json, CTH_TEXT_CAP, &is_error));
    CHECK(t, !is_error);
    CHECK(t, strncmp(cth_text(), first_line, strlen(first_line)) == 0);
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *t) {
    expect_error(t, "[1]", "arguments must be an object");
    expect_error(t, "null", "arguments must be an object");
    expect_error(t, "\"2026-12-04\"", "arguments must be an object");
}

static void t_an_unknown_argument_names_the_six_arguments(ctest_t *t) {
    expect_error(t, "{\"day\":\"2026-12-04\"}", unknown_argument);
    expect_error(t, "{\"date\":\"2026-12-04\",\"series\":\"Twin\"}", unknown_argument);
    expect_error(t, "{\"day\":1,\"date\":\"bad\"}", unknown_argument);
}

static void t_date_with_a_range_argument_is_refused(ctest_t *t) {
    expect_error(t, "{\"date\":\"2026-12-04\",\"to_date\":\"2026-12-05\"}",
                 "give either date or from_date and to_date, not both");
    expect_error(t, "{\"date\":\"2026-12-04\",\"from_date\":\"2026-12-05\"}",
                 "give either date or from_date and to_date, not both");
    expect_error(t, "{\"date\":7,\"from_date\":\"x\",\"to_date\":\"y\"}",
                 "give either date or from_date and to_date, not both");
}

static void t_no_night_at_all_is_refused(ctest_t *t) {
    expect_error(t, "{}", "give date, or from_date and to_date");
    expect_error(t, NULL, "give date, or from_date and to_date");
    expect_error(t, "{\"brand\":\"Party Hall\"}", "give date, or from_date and to_date");
}

static void t_half_a_range_is_refused(ctest_t *t) {
    expect_error(t, "{\"from_date\":\"2026-12-04\"}", "from_date and to_date go together");
    expect_error(t, "{\"to_date\":\"2026-12-04\"}", "from_date and to_date go together");
}

static void t_a_date_that_is_not_a_date_is_refused(ctest_t *t) {
    expect_error(t, "{\"date\":\"4.12.2026\"}", "date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"date\":\"2026-02-29\"}", "date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"date\":20261204}", "date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"date\":null}", "date must be a date as YYYY-MM-DD");
}

static void t_range_dates_are_checked_from_date_first(ctest_t *t) {
    expect_error(t, "{\"from_date\":\"2026-13-01\",\"to_date\":\"2026-12-05\"}",
                 "from_date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"from_date\":\"2026-13-01\",\"to_date\":\"bad\"}", "from_date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"from_date\":\"2026-12-04\",\"to_date\":\"12/05\"}", "to_date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"from_date\":\"2026-12-04\",\"to_date\":5}", "to_date must be a date as YYYY-MM-DD");
}

static void t_a_range_that_ends_before_it_starts_is_refused(ctest_t *t) {
    expect_error(t, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
                 "to_date must not be before from_date");
}

static void t_sixty_two_nights_are_accepted_and_sixty_three_refused(ctest_t *t) {
    expect_error(t, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-04\"}", "the range is at most 62 nights");
    expect_found(t, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-03\"}",
                 "0 events on the nights 2026-01-01 to 2026-03-03 (local time).\n");
    expect_found(t, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-01\"}",
                 "1 event on the nights 2026-11-01 to 2027-01-01 (local time).\n");
    expect_error(t, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-02\"}", "the range is at most 62 nights");
}

static void t_a_bad_brand_is_refused(ctest_t *t) {
    expect_error(t, "{\"date\":\"2026-12-04\",\"brand\":3}", "brand must be a string");
    expect_error(t, "{\"date\":\"2026-12-04\",\"brand\":\"Nobody\"}", "unknown brand");
    expect_error(t, "{\"date\":\"2026-12-04\",\"brand\":\"\"}", "unknown brand");
}

static void t_a_bad_series_is_refused(ctest_t *t) {
    expect_error(t, "{\"date\":\"2026-12-04\",\"series_id\":7}", "series_id must be a string");
    expect_error(t, "{\"date\":\"2026-12-04\",\"series_id\":\"Nothing\"}", "unknown series");
    expect_error(t, "{\"date\":\"2026-12-04\",\"series_id\":\"\"}", "unknown series");
    expect_error(t, "{\"date\":\"2026-12-04\",\"series_id\":\"5e000000-0000-0000-0000-00000000000\"}",
                 "unknown series");
}

static void t_a_name_that_two_series_share_needs_the_id(ctest_t *t) {
    expect_error(t, "{\"date\":\"2026-12-04\",\"series_id\":\"TWIN\"}",
                 "more than one series has that name; give its id");
    expect_found(t, "{\"date\":\"2026-12-04\",\"series_id\":\"5e000000-0000-0000-0000-000000000001\"}",
                 "0 events on the night of 2026-12-04 (local time).\n");
}

static void t_a_bad_offset_is_refused(ctest_t *t) {
    expect_error(t, "{\"date\":\"2026-12-04\",\"offset\":-1}", "offset must be an integer, 0 or more");
    expect_error(t, "{\"date\":\"2026-12-04\",\"offset\":1.5}", "offset must be an integer, 0 or more");
    expect_error(t, "{\"date\":\"2026-12-04\",\"offset\":\"2\"}", "offset must be an integer, 0 or more");
    expect_error(t, "{\"date\":\"2026-12-04\",\"offset\":null}", "offset must be an integer, 0 or more");
}

static void t_checks_run_nights_then_brand_then_series_then_offset(ctest_t *t) {
    expect_error(t, "{\"date\":\"bad\",\"brand\":\"Nobody\"}", "date must be a date as YYYY-MM-DD");
    expect_error(t, "{\"date\":\"2026-12-04\",\"brand\":\"Nobody\",\"series_id\":7}", "unknown brand");
    expect_error(t, "{\"date\":\"2026-12-04\",\"series_id\":\"Nothing\",\"offset\":-1}", "unknown series");
}

static void t_an_error_message_that_does_not_fit_returns_false(ctest_t *t) {
    bool is_error = false;
    CHECK(t, setup());
    CHECK(t, !cth_call(CTH_FIND, "{}", 10, &is_error));
    CHECK(t, cth_call(CTH_FIND, "{}", sizeof "give date, or from_date and to_date", &is_error));
    CHECK(t, is_error);
}

CTEST_SUITE("caltool_find_args",
            { "arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused },
            { "an_unknown_argument_names_the_six_arguments", t_an_unknown_argument_names_the_six_arguments },
            { "date_with_a_range_argument_is_refused", t_date_with_a_range_argument_is_refused },
            { "no_night_at_all_is_refused", t_no_night_at_all_is_refused },
            { "half_a_range_is_refused", t_half_a_range_is_refused },
            { "a_date_that_is_not_a_date_is_refused", t_a_date_that_is_not_a_date_is_refused },
            { "range_dates_are_checked_from_date_first", t_range_dates_are_checked_from_date_first },
            { "a_range_that_ends_before_it_starts_is_refused", t_a_range_that_ends_before_it_starts_is_refused },
            { "sixty_two_nights_are_accepted_and_sixty_three_refused",
              t_sixty_two_nights_are_accepted_and_sixty_three_refused },
            { "a_bad_brand_is_refused", t_a_bad_brand_is_refused },
            { "a_bad_series_is_refused", t_a_bad_series_is_refused },
            { "a_name_that_two_series_share_needs_the_id", t_a_name_that_two_series_share_needs_the_id },
            { "a_bad_offset_is_refused", t_a_bad_offset_is_refused },
            { "checks_run_nights_then_brand_then_series_then_offset",
              t_checks_run_nights_then_brand_then_series_then_offset },
            { "an_error_message_that_does_not_fit_returns_false", t_an_error_message_that_does_not_fit_returns_false })
