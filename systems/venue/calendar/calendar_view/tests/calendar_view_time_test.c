#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

static bool shows_times(int64_t start, int64_t end, const char *iso_start, const char *iso_end) {
    calendar_answered answered = vb_upcoming(20, 0);
    char want_start[40] = "\"start_utc\":\"";
    char want_end[40] = "\"end_utc\":\"";
    strcat(want_start, iso_start);
    strcat(want_start, "\"");
    strcat(want_end, iso_end);
    strcat(want_end, "\"");
    if (!vb_open() || !vb_brand(1, "Invented Brand", "") || !vb_published(1, start, end, "Time check")) return false;
    if (calendar_view_vb_publish() != EVTEST_OK || !vb_shows(&answered)) return false;
    return !vb_is_error() && vb_has(want_start) && vb_has(want_end);
}

static bool shows_now(int64_t now, const char *iso) {
    calendar_answered answered = vb_upcoming(20, 0);
    char want[48] = "\"now_utc\":\"";
    strcat(want, iso);
    strcat(want, "\"");
    if (!vb_open() || calendar_view_vb_publish() != EVTEST_OK) return false;
    vb_set_now(now);
    return vb_shows(&answered) && vb_has(want);
}

static void t_unix_epoch(ctest_t *test) {
    CHECK(test, shows_times(0, 0, "1970-01-01T00:00:00Z", "1970-01-01T00:00:00Z"));
}

static void t_leap_day_of_a_century_year(ctest_t *test) {
    CHECK(test, shows_times(951782400, 951782400, "2000-02-29T00:00:00Z", "2000-02-29T00:00:00Z"));
}

static void t_last_second_of_a_leap_day_and_the_next_second(ctest_t *test) {
    CHECK(test, shows_times(1709251199, 1709251200, "2024-02-29T23:59:59Z", "2024-03-01T00:00:00Z"));
}

static void t_last_second_of_a_year(ctest_t *test) {
    CHECK(test, shows_times(1767225599, 1767225600, "2025-12-31T23:59:59Z", "2026-01-01T00:00:00Z"));
}

static void t_century_year_that_is_not_a_leap_year(ctest_t *test) {
    CHECK(test, shows_times(4102444800, 4107542400, "2100-01-01T00:00:00Z", "2100-03-01T00:00:00Z"));
}

static void t_far_future_last_second_of_year_9999(ctest_t *test) {
    CHECK(test, shows_times(253402300799, 253402300799, "9999-12-31T23:59:59Z", "9999-12-31T23:59:59Z"));
}

static void t_example_from_the_contract(ctest_t *test) {
    CHECK(test, shows_times(1796500800, 1796504400, "2026-12-05T20:00:00Z", "2026-12-05T21:00:00Z"));
}

static void t_now_utc_uses_the_same_conversion(ctest_t *test) {
    CHECK(test, shows_now(0, "1970-01-01T00:00:00Z"));
    CHECK(test, shows_now(1709251199, "2024-02-29T23:59:59Z"));
    CHECK(test, shows_now(253402300799, "9999-12-31T23:59:59Z"));
}

static void t_times_before_1970_show_as_1970(ctest_t *test) {
    CHECK(test, shows_now(-1, "1970-01-01T00:00:00Z"));
}

static void t_times_after_year_9999_show_as_the_last_second(ctest_t *test) {
    CHECK(test, shows_now(253402300800, "9999-12-31T23:59:59Z"));
    CHECK(test, shows_times(INT64_MAX, INT64_MAX, "9999-12-31T23:59:59Z", "9999-12-31T23:59:59Z"));
    CHECK(test, shows_times(INT64_MIN, 0, "1970-01-01T00:00:00Z", "1970-01-01T00:00:00Z"));
}

static bool two_upcoming_staged(void) {
    return vb_open() && vb_brand(1, "Party Hall", "") && vb_published(1, 100, 900, "Early") &&
           vb_published(2, 1000, 2000, "Late") && calendar_view_vb_publish() == EVTEST_OK;
}

static void t_the_call_is_admitted_at_the_time_of_its_step(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    CHECK(test, two_upcoming_staged());
    vb_set_now(900);
    CHECK(test, vb_shows(&answered));
    CHECK(test, vb_has("\"count\":2,"));
    CHECK(test, vb_has("\"now_utc\":\"1970-01-01T00:15:00Z\""));
    vb_set_now(901);
    CHECK(test, vb_shows(&answered));
    CHECK(test, vb_has("\"count\":1,"));
    CHECK(test, !vb_has("Early"));
}

static void t_an_unknown_admission_time_counts_from_the_epoch(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    CHECK(test, vb_open() && vb_brand(1, "Party Hall", "") && vb_published(1, 0, 5, "Old one"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    vb_set_time_us(INT64_MIN);
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK(test, vb_has("\"now_utc\":\"1970-01-01T00:00:00Z\",\"count\":1,"));
}

CTEST_SUITE("calendar_view_time",
            {"unix_epoch", t_unix_epoch},
            {"leap_day_of_a_century_year", t_leap_day_of_a_century_year},
            {"last_second_of_a_leap_day_and_the_next_second", t_last_second_of_a_leap_day_and_the_next_second},
            {"last_second_of_a_year", t_last_second_of_a_year},
            {"century_year_that_is_not_a_leap_year", t_century_year_that_is_not_a_leap_year},
            {"far_future_last_second_of_year_9999", t_far_future_last_second_of_year_9999},
            {"example_from_the_contract", t_example_from_the_contract},
            {"now_utc_uses_the_same_conversion", t_now_utc_uses_the_same_conversion},
            {"times_before_1970_show_as_1970", t_times_before_1970_show_as_1970},
            {"times_after_year_9999_show_as_the_last_second", t_times_after_year_9999_show_as_the_last_second},
            {"the_call_is_admitted_at_the_time_of_its_step", t_the_call_is_admitted_at_the_time_of_its_step},
            {"an_unknown_admission_time_counts_from_the_epoch", t_an_unknown_admission_time_counts_from_the_epoch})
