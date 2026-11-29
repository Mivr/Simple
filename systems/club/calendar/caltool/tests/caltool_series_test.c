#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/caltool/tests/cthub.h"

enum { DEC_04_2200 = 1796414400, DEC_05_0600 = 1796443200, DAY = 86400 };

static bool three_series(void) {
    cth_event_t draft = {4, DEC_04_2200 + 2 * DAY, DEC_05_0600 + 2 * DAY, 1, 0, 0};
    return cth_open() && cth_brand(1, "Party Hall") && cth_series(3, "Workshop Example") &&
           cth_series(1, "Monthly Example") && cth_series(2, "Monthly Example") &&
           cth_published(1, DEC_04_2200, DEC_05_0600, "First") && cth_in_series(1, 1) &&
           cth_published(2, DEC_04_2200 + DAY, DEC_05_0600 + DAY, "Second") && cth_in_series(2, 1) &&
           cth_event(&draft) && cth_in_series(4, 1) && cth_published(5, DEC_04_2200, DEC_05_0600, "Third") &&
           cth_in_series(5, 3);
}

static void expect_text(ctest_t *t, const char *args_json, const char *text) {
    bool is_error = true;
    CHECK(t, cth_call(CTH_SERIES, args_json, CTH_TEXT_CAP, &is_error));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, cth_text(), text);
}

static void expect_error(ctest_t *t, const char *args_json, const char *message) {
    bool is_error = false;
    CHECK(t, cth_call(CTH_SERIES, args_json, CTH_TEXT_CAP, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, cth_text(), message);
}

static void t_series_are_listed_by_name_then_id_with_upcoming_counts(ctest_t *t) {
    CHECK(t, three_series());
    cth_set_now(DEC_04_2200);
    expect_text(t, NULL,
                "3 series.\n"
                "Monthly Example | upcoming: 2 | id: 5e000000-0000-0000-0000-000000000001\n"
                "Monthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"
                "Workshop Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000003\n");
}

static void t_an_event_that_ended_is_no_longer_upcoming(ctest_t *t) {
    CHECK(t, three_series());
    cth_set_now(DEC_05_0600 + 1);
    expect_text(t, "{}",
                "3 series.\n"
                "Monthly Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000001\n"
                "Monthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"
                "Workshop Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000003\n");
    cth_set_now(DEC_05_0600);
    expect_text(t, "{}",
                "3 series.\n"
                "Monthly Example | upcoming: 2 | id: 5e000000-0000-0000-0000-000000000001\n"
                "Monthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"
                "Workshop Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000003\n");
}

static void t_no_series_is_an_empty_list(ctest_t *t) {
    CHECK(t, cth_open());
    expect_text(t, NULL, "0 series.\n");
}

static void t_one_series_and_an_empty_name(ctest_t *t) {
    CHECK(t, cth_open() && cth_series(9, "") && cth_series(8, "Tab\tName"));
    expect_text(t, NULL,
                "2 series.\n"
                "(no name) | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000009\n"
                "Tab Name | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000008\n");
    CHECK(t, cth_submit(CAL_DROP_SERIES, &(cal_series_id_t){{CTH_SERIES_TAG, [15] = 9}}, sizeof(cal_series_id_t)));
    expect_text(t, NULL, "1 series.\nTab Name | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000008\n");
}

static void t_arguments_are_refused(ctest_t *t) {
    CHECK(t, three_series());
    expect_error(t, "[1]", "arguments must be an object");
    expect_error(t, "null", "arguments must be an object");
    expect_error(t, "{\"x\":1}", "list_series takes no arguments");
    expect_error(t, "{\"date\":\"2026-12-04\"}", "list_series takes no arguments");
}

static void t_an_invalid_series_name_is_an_error(ctest_t *t) {
    cal_series_t bad;
    CHECK(t, three_series());
    memset(&bad, 0, sizeof bad);
    cth_id(bad.id, CTH_SERIES_TAG, 3);
    memcpy(bad.name, "W\xE2\x82", 3);
    CHECK(t, cth_replay(CAL_SERIES_SET, &bad, sizeof bad));
    expect_error(t, NULL, "the calendar holds text that is not valid UTF-8");
}

static void t_a_text_too_small_returns_false(ctest_t *t) {
    bool is_error = false;
    CHECK(t, three_series());
    CHECK(t, !cth_call(CTH_SERIES, NULL, 40, &is_error));
    CHECK(t, !cth_call(CTH_SERIES, "{\"x\":1}", 10, &is_error));
}

CTEST_SUITE("caltool_series",
            { "series_are_listed_by_name_then_id_with_upcoming_counts",
              t_series_are_listed_by_name_then_id_with_upcoming_counts },
            { "an_event_that_ended_is_no_longer_upcoming", t_an_event_that_ended_is_no_longer_upcoming },
            { "no_series_is_an_empty_list", t_no_series_is_an_empty_list },
            { "one_series_and_an_empty_name", t_one_series_and_an_empty_name },
            { "arguments_are_refused", t_arguments_are_refused },
            { "an_invalid_series_name_is_an_error", t_an_invalid_series_name_is_an_error },
            { "a_text_too_small_returns_false", t_a_text_too_small_returns_false })
