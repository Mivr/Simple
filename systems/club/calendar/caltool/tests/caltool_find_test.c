#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/calendar/caltool/tests/cthub.h"

enum {
    DEC_04_2200 = 1796414400,
    DEC_05_0100 = 1796425200,
    DEC_05_0600 = 1796443200,
    DEC_05_2300 = 1796504400,
    DEC_06_0700 = 1796533200,
    DEC_07_0400 = 1796608800,
    MAR_28_2200 = 1774728000,
    MAR_29_0600 = 1774753200,
    MAR_29_1200 = 1774774800,
    OCT_24_2200 = 1792868400,
    OCT_25_0600 = 1792900800,
    OCT_25_1200 = 1792922400,
    HOUR = 3600
};

static const char line_example[] =
    "2026-12-04 22:00-06:00 Example Night | series: Monthly Example (5e000000-0000-0000-0000-000000000001) | "
    "status: published | id: e1000000-0000-0000-0000-000000000001\n";
static const char line_second[] =
    "2026-12-05 23:00-07:00 Second Example | series: none | status: cancelled | id: "
    "e1000000-0000-0000-0000-000000000002\n";

static bool two_events(void) {
    cth_event_t second = {2, DEC_05_2300, DEC_06_0700, 1, 0, 3};
    return cth_open() && cth_brand(1, "Party Hall") && cth_brand(2, "Garden Stage") &&
           cth_series(1, "Monthly Example") && cth_published(1, DEC_04_2200, DEC_05_0600, "Example Night") &&
           cth_in_series(1, 1) && cth_event(&second) && cth_name(2, "Second Example", 14);
}

static void expect_text(ctest_t *t, const char *args_json, const char *text) {
    bool is_error = true;
    CHECK(t, cth_call(CTH_FIND, args_json, CTH_TEXT_CAP, &is_error));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, cth_text(), text);
}

static void expect_two(ctest_t *t, const char *args_json, const char *head, const char *a, const char *b) {
    static char want[1024];
    size_t n = strlen(head), na = strlen(a), nb = strlen(b);
    memcpy(want, head, n);
    memcpy(want + n, a, na);
    memcpy(want + n + na, b, nb + 1);
    expect_text(t, args_json, want);
}

static void expect_one(ctest_t *t, const char *args_json, const char *head, const char *line) {
    expect_two(t, args_json, head, line, "");
}

static void t_one_night_gives_its_event_in_local_time(ctest_t *t) {
    CHECK(t, two_events());
    expect_one(t, "{\"date\":\"2026-12-04\"}", "1 event on the night of 2026-12-04 (local time).\n", line_example);
}

static void t_a_range_gives_every_event_in_order(ctest_t *t) {
    CHECK(t, two_events());
    expect_two(t, "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\"}",
               "2 events on the nights 2026-12-04 to 2026-12-05 (local time).\n", line_example, line_second);
}

static void t_a_range_of_one_night_keeps_the_range_form(ctest_t *t) {
    CHECK(t, two_events());
    expect_one(t, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\"}",
               "1 event on the nights 2026-12-05 to 2026-12-05 (local time).\n", line_second);
}

static void t_no_event_is_an_empty_list_not_an_error(ctest_t *t) {
    CHECK(t, two_events());
    expect_text(t, "{\"date\":\"2027-01-01\"}", "0 events on the night of 2027-01-01 (local time).\n");
    expect_text(t, "{\"date\":\"2026-12-04\",\"brand\":\"Garden Stage\"}",
                "0 events on the night of 2026-12-04 (local time).\n");
}

static void t_an_event_after_midnight_belongs_to_the_night_before(ctest_t *t) {
    cth_event_t late = {3, DEC_05_0100, DEC_05_0100 + 2 * HOUR, 1, 0, 1};
    CHECK(t, two_events() && cth_event(&late) && cth_name(3, "Late Example", 12));
    expect_two(t, "{\"date\":\"2026-12-04\"}", "2 events on the night of 2026-12-04 (local time).\n", line_example,
               "2026-12-04 01:00-03:00 Late Example | series: none | status: published | id: "
               "e1000000-0000-0000-0000-000000000003\n");
    expect_one(t, "{\"date\":\"2026-12-05\"}", "1 event on the night of 2026-12-05 (local time).\n", line_second);
}

static void t_an_end_two_days_later_shows_its_date_and_spans_both_nights(ctest_t *t) {
    static const char line[] = "2026-12-05 23:00-2026-12-07 04:00 Long Example | series: none | status: published | "
                               "id: e1000000-0000-0000-0000-000000000003\n";
    CHECK(t, cth_open() && cth_brand(1, "Party Hall") && cth_published(3, DEC_05_2300, DEC_07_0400, "Long Example"));
    expect_one(t, "{\"date\":\"2026-12-06\"}", "1 event on the night of 2026-12-06 (local time).\n", line);
    expect_text(t, "{\"date\":\"2026-12-07\"}", "0 events on the night of 2026-12-07 (local time).\n");
}

static void t_local_time_follows_both_changes_of_summer_time(ctest_t *t) {
    CHECK(t, cth_open() && cth_brand(1, "Party Hall") && cth_published(1, MAR_28_2200, MAR_29_0600, "Spring Example") &&
             cth_published(2, OCT_24_2200, OCT_25_0600, "Autumn Example") &&
             cth_published(3, MAR_29_1200 - 2 * HOUR, MAR_29_1200, "Morning Example") &&
             cth_published(4, OCT_25_1200, OCT_25_1200 + HOUR, "Noon Example"));
    expect_two(t, "{\"date\":\"2026-03-28\"}", "2 events on the night of 2026-03-28 (local time).\n",
               "2026-03-28 22:00-06:00 Spring Example | series: none | status: published | id: "
               "e1000000-0000-0000-0000-000000000001\n",
               "2026-03-28 10:00-12:00 Morning Example | series: none | status: published | id: "
               "e1000000-0000-0000-0000-000000000003\n");
    expect_text(t, "{\"date\":\"2026-03-29\"}", "0 events on the night of 2026-03-29 (local time).\n");
    expect_one(t, "{\"date\":\"2026-10-24\"}", "1 event on the night of 2026-10-24 (local time).\n",
               "2026-10-24 22:00-06:00 Autumn Example | series: none | status: published | id: "
               "e1000000-0000-0000-0000-000000000002\n");
    expect_one(t, "{\"date\":\"2026-10-25\"}", "1 event on the night of 2026-10-25 (local time).\n",
               "2026-10-25 12:00-13:00 Noon Example | series: none | status: published | id: "
               "e1000000-0000-0000-0000-000000000004\n");
}

static void t_brand_matches_organizer_and_co_organizer(ctest_t *t) {
    static const char line[] = "2026-12-04 23:00-07:00 Shared Example | series: none | status: published | id: "
                               "e1000000-0000-0000-0000-000000000003\n";
    cth_event_t shared = {3, DEC_04_2200 + HOUR, DEC_05_0600 + HOUR, 2, 1, 1};
    CHECK(t, two_events() && cth_event(&shared) && cth_name(3, "Shared Example", 14));
    expect_two(t, "{\"date\":\"2026-12-04\",\"brand\":\"party HALL\"}",
               "2 events on the night of 2026-12-04 (local time).\n", line_example, line);
    expect_one(t, "{\"date\":\"2026-12-04\",\"brand\":\"Garden Stage\"}",
               "1 event on the night of 2026-12-04 (local time).\n", line);
}

static void t_series_matches_by_id_or_by_name_in_any_case(ctest_t *t) {
    static const char *const head = "1 event on the nights 2026-12-04 to 2026-12-05 (local time).\n";
    CHECK(t, two_events());
    expect_one(t, "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\",\"series_id\":\"monthly EXAMPLE\"}", head,
               line_example);
    expect_one(t,
               "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\","
               "\"series_id\":\"5E000000-0000-0000-0000-000000000001\"}",
               head, line_example);
    expect_text(t,
                "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\","
                "\"series_id\":\"5e000000-0000-0000-0000-000000000009\"}",
                "0 events on the nights 2026-12-04 to 2026-12-05 (local time).\n");
}

static void t_a_series_without_a_name_or_not_in_the_table_shows_its_id(ctest_t *t) {
    cth_event_t a = {3, DEC_04_2200, DEC_05_0600, 1, 0, 1}, b = {4, DEC_04_2200, DEC_05_0600, 1, 0, 1};
    CHECK(t, cth_open() && cth_brand(1, "Party Hall") && cth_series(2, "") && cth_event(&a) && cth_in_series(3, 2) &&
             cth_event(&b) && cth_in_series(4, 7));
    expect_two(t, "{\"date\":\"2026-12-04\"}", "2 events on the night of 2026-12-04 (local time).\n",
               "2026-12-04 22:00-06:00 (no name) | series: 5e000000-0000-0000-0000-000000000002 | status: published "
               "| id: e1000000-0000-0000-0000-000000000003\n",
               "2026-12-04 22:00-06:00 (no name) | series: 5e000000-0000-0000-0000-000000000007 | status: published "
               "| id: e1000000-0000-0000-0000-000000000004\n");
}

static bool status_event(unsigned n, uint8_t status) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    cth_id(c.id, CTH_EVENT_TAG, n);
    c.start_utc = DEC_04_2200 + (int64_t)n * 60;
    c.end_utc = DEC_05_0600;
    c.brand = 1;
    c.status = status;
    return status > 4 ? cth_replay(CAL_EVENT_SET, &c, sizeof c) : cth_submit(CAL_PUT_EVENT, &c, sizeof c);
}

static void t_every_status_has_its_word(ctest_t *t) {
    static const char *const words[] = {"draft", "published", "completed", "cancelled", "hidden", "unknown"};
    unsigned i;
    CHECK(t, cth_open() && cth_brand(1, "Party Hall"));
    for (i = 0; i < 6; i++) CHECK(t, status_event(i + 1, (uint8_t)(i == 5 ? 9 : i)));
    CHECK(t, cth_call(CTH_FIND, "{\"date\":\"2026-12-04\"}", CTH_TEXT_CAP, &(bool){true}));
    for (i = 0; i < 6; i++) {
        char want[64] = "| status: ";
        strcat(want, words[i]);
        strcat(want, " |");
        CHECK(t, strstr(cth_text(), want) != NULL);
    }
    CHECK(t, strncmp(cth_text(), "6 events on the night of 2026-12-04", 35) == 0);
}

static void t_control_bytes_in_a_name_are_shown_as_spaces(ctest_t *t) {
    static const char name[] = "Tab\tNight\x01X\x7F\xC3\xA9";
    cth_event_t e = {1, DEC_04_2200, DEC_05_0600, 1, 0, 1};
    CHECK(t, cth_open() && cth_brand(1, "Party Hall") && cth_event(&e) && cth_name(1, name, sizeof name - 1));
    expect_one(t, "{\"date\":\"2026-12-04\"}", "1 event on the night of 2026-12-04 (local time).\n",
               "2026-12-04 22:00-06:00 Tab Night X \xC3\xA9 | series: none | status: published | id: "
               "e1000000-0000-0000-0000-000000000001\n");
}

static void expect_invalid_text(ctest_t *t, const char *args_json) {
    bool is_error = false;
    CHECK(t, cth_call(CTH_FIND, args_json, CTH_TEXT_CAP, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, cth_text(), "the calendar holds text that is not valid UTF-8");
}

static void t_invalid_utf8_in_a_shown_name_or_series_is_an_error(ctest_t *t) {
    cal_event_text_t bad_name;
    cal_series_t bad_series;
    CHECK(t, two_events());
    memset(&bad_name, 0, sizeof bad_name);
    cth_id(bad_name.id, CTH_EVENT_TAG, 2);
    memcpy(bad_name.text, "Bad \xC3\x28", 6);
    CHECK(t, cth_replay(CAL_EVENT_NAMED, &bad_name, sizeof bad_name));
    expect_one(t, "{\"date\":\"2026-12-04\"}", "1 event on the night of 2026-12-04 (local time).\n", line_example);
    expect_invalid_text(t, "{\"date\":\"2026-12-05\"}");
    memset(&bad_series, 0, sizeof bad_series);
    cth_id(bad_series.id, CTH_SERIES_TAG, 1);
    memcpy(bad_series.name, "\xFF", 1);
    CHECK(t, cth_replay(CAL_SERIES_SET, &bad_series, sizeof bad_series));
    expect_invalid_text(t, "{\"date\":\"2026-12-04\"}");
}

static void t_lines_follow_the_selector_order(ctest_t *t) {
    const cal_entry_t *order[8];
    int32_t from = 0;
    size_t n, i, at = 0;
    CHECK(t, two_events() && cth_published(5, DEC_04_2200, DEC_05_0600, "Tie Example") &&
             cth_published(3, DEC_04_2200 - HOUR, DEC_04_2200, "Early Example"));
    CHECK(t, eutime_day_from_text(core_str_from_cstr("2026-12-04"), &from));
    n = cal_events_between(cth_slice(), eutime_night_start_utc(from, CLUB_UTC_OFFSET_S),
                           eutime_night_start_utc(from + 2, CLUB_UTC_OFFSET_S), order, 8);
    CHECK_EQ_U64(t, n, 4);
    CHECK(t, cth_call(CTH_FIND, "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-05\"}", CTH_TEXT_CAP, &(bool){1}));
    for (i = 0; i < n; i++) {
        char id[40];
        const char *found;
        club_id_to_uuid_text(order[i]->core.id, id, sizeof id);
        found = strstr(cth_text() + at, id);
        CHECK(t, found != NULL);
        if (found != NULL) at = (size_t)(found - cth_text());
    }
    CHECK(t, strstr(cth_text(), "21:00-22:00 Early Example") < strstr(cth_text(), "22:00-06:00 Example Night"));
    CHECK(t, strstr(cth_text(), "Example Night") < strstr(cth_text(), "Tie Example"));
}

static void t_a_text_too_small_for_the_result_returns_false(ctest_t *t) {
    bool is_error = false;
    CHECK(t, two_events());
    CHECK(t, !cth_call(CTH_FIND, "{\"date\":\"2026-12-04\"}", 60, &is_error));
    CHECK(t, !cth_call(CTH_FIND, "{\"date\":\"2026-12-04\"}", 20, &is_error));
    CHECK(t, cth_call(CTH_FIND, "{\"date\":\"2026-12-04\"}", sizeof line_example + 60, &is_error));
}

CTEST_SUITE("caltool_find", { "one_night_gives_its_event_in_local_time", t_one_night_gives_its_event_in_local_time },
            { "a_range_gives_every_event_in_order", t_a_range_gives_every_event_in_order },
            { "a_range_of_one_night_keeps_the_range_form", t_a_range_of_one_night_keeps_the_range_form },
            { "no_event_is_an_empty_list_not_an_error", t_no_event_is_an_empty_list_not_an_error },
            { "an_event_after_midnight_belongs_to_the_night_before",
              t_an_event_after_midnight_belongs_to_the_night_before },
            { "an_end_two_days_later_shows_its_date_and_spans_both_nights",
              t_an_end_two_days_later_shows_its_date_and_spans_both_nights },
            { "local_time_follows_both_changes_of_summer_time", t_local_time_follows_both_changes_of_summer_time },
            { "brand_matches_organizer_and_co_organizer", t_brand_matches_organizer_and_co_organizer },
            { "series_matches_by_id_or_by_name_in_any_case", t_series_matches_by_id_or_by_name_in_any_case },
            { "a_series_without_a_name_or_not_in_the_table_shows_its_id",
              t_a_series_without_a_name_or_not_in_the_table_shows_its_id },
            { "every_status_has_its_word", t_every_status_has_its_word },
            { "control_bytes_in_a_name_are_shown_as_spaces", t_control_bytes_in_a_name_are_shown_as_spaces },
            { "invalid_utf8_in_a_shown_name_or_series_is_an_error",
              t_invalid_utf8_in_a_shown_name_or_series_is_an_error },
            { "lines_follow_the_selector_order", t_lines_follow_the_selector_order },
            { "a_text_too_small_for_the_result_returns_false", t_a_text_too_small_for_the_result_returns_false })
