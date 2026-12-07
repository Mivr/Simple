#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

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
    HOUR = 3600,
    WANT_BYTES = 2048
};

static const char line_example[] =
    "2026-12-04 22:00-06:00 Example Night | series: Monthly Example (5e000000-0000-0000-0000-000000000001) | "
    "status: published | id: e1000000-0000-0000-0000-000000000001\n";
static const char line_second[] =
    "2026-12-05 23:00-07:00 Second Example | series: none | status: cancelled | id: "
    "e1000000-0000-0000-0000-000000000002\n";

static bool two_events(void) {
    venue_calendar_entry *second;
    if (!vb_standard() || !vb_series(1, "Monthly Example")) return false;
    if (!vb_published(1, DEC_04_2200, DEC_05_0600, "Example Night") || !vb_link(1, 1)) return false;
    second = vb_event(2, DEC_05_2300, DEC_06_0700, "Second Example");
    if (second == NULL) return false;
    second->core.status = 3;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool shows_text(const calendar_answered *answered, const char *text) {
    return vb_shows(answered) && !vb_is_error() && vb_text_is(text);
}

static bool shows_two(const calendar_answered *answered, const char *head, const char *first, const char *second) {
    static char want[WANT_BYTES];
    snprintf(want, sizeof want, "%s%s%s", head, first, second);
    return shows_text(answered, want);
}

static bool shows_one(const calendar_answered *answered, const char *head, const char *line) {
    return shows_two(answered, head, line, "");
}

static void t_one_night_gives_its_event_in_local_time(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, two_events());
    CHECK(test, shows_one(&answered, "1 event on the night of 2026-12-04 (local time).\n", line_example));
}

static void t_a_range_gives_every_event_in_order(ctest_t *test) {
    calendar_answered answered = vb_find("2026-12-04", "2026-12-05");
    CHECK(test, two_events());
    CHECK(test, shows_two(&answered, "2 events on the nights 2026-12-04 to 2026-12-05 (local time).\n", line_example,
                          line_second));
}

static void t_a_range_of_one_night_keeps_the_range_form(ctest_t *test) {
    calendar_answered answered = vb_find("2026-12-05", "2026-12-05");
    CHECK(test, two_events());
    CHECK(test, shows_one(&answered, "1 event on the nights 2026-12-05 to 2026-12-05 (local time).\n", line_second));
}

static void t_no_event_is_an_empty_list_not_an_error(ctest_t *test) {
    calendar_answered later = vb_date("2027-01-01");
    calendar_answered other = vb_date("2026-12-04");
    other.brand = 2;
    CHECK(test, two_events());
    CHECK(test, shows_text(&later, "0 events on the night of 2027-01-01 (local time).\n"));
    CHECK(test, shows_text(&other, "0 events on the night of 2026-12-04 (local time).\n"));
}

static void t_an_event_after_midnight_belongs_to_the_night_before(ctest_t *test) {
    calendar_answered fourth = vb_date("2026-12-04");
    calendar_answered fifth = vb_date("2026-12-05");
    CHECK(test, two_events());
    CHECK(test, vb_published(3, DEC_05_0100, DEC_05_0100 + 2 * HOUR, "Late Example") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_two(&fourth, "2 events on the night of 2026-12-04 (local time).\n", line_example,
                          "2026-12-04 01:00-03:00 Late Example | series: none | status: published | id: "
                          "e1000000-0000-0000-0000-000000000003\n"));
    CHECK(test, shows_one(&fifth, "1 event on the night of 2026-12-05 (local time).\n", line_second));
}

static void t_an_end_two_days_later_shows_its_date_and_spans_both_nights(ctest_t *test) {
    static const char line[] = "2026-12-05 23:00-2026-12-07 04:00 Long Example | series: none | status: published | "
                               "id: e1000000-0000-0000-0000-000000000003\n";
    calendar_answered sixth = vb_date("2026-12-06");
    calendar_answered seventh = vb_date("2026-12-07");
    CHECK(test, vb_standard() && vb_published(3, DEC_05_2300, DEC_07_0400, "Long Example"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_one(&sixth, "1 event on the night of 2026-12-06 (local time).\n", line));
    CHECK(test, shows_text(&seventh, "0 events on the night of 2026-12-07 (local time).\n"));
}

static bool summer_time_events(void) {
    return vb_standard() && vb_published(1, MAR_28_2200, MAR_29_0600, "Spring Example") &&
           vb_published(2, OCT_24_2200, OCT_25_0600, "Autumn Example") &&
           vb_published(3, MAR_29_1200 - 2 * HOUR, MAR_29_1200, "Morning Example") &&
           vb_published(4, OCT_25_1200, OCT_25_1200 + HOUR, "Noon Example") && calendar_view_vb_publish() == EVTEST_OK;
}

static void t_local_time_follows_both_changes_of_summer_time(ctest_t *test) {
    calendar_answered march = vb_date("2026-03-28");
    calendar_answered after = vb_date("2026-03-29");
    calendar_answered autumn = vb_date("2026-10-24");
    calendar_answered noon = vb_date("2026-10-25");
    CHECK(test, summer_time_events());
    CHECK(test, shows_two(&march, "2 events on the night of 2026-03-28 (local time).\n",
                          "2026-03-28 22:00-06:00 Spring Example | series: none | status: published | id: "
                          "e1000000-0000-0000-0000-000000000001\n",
                          "2026-03-28 10:00-12:00 Morning Example | series: none | status: published | id: "
                          "e1000000-0000-0000-0000-000000000003\n"));
    CHECK(test, shows_text(&after, "0 events on the night of 2026-03-29 (local time).\n"));
    CHECK(test, shows_one(&autumn, "1 event on the night of 2026-10-24 (local time).\n",
                          "2026-10-24 22:00-06:00 Autumn Example | series: none | status: published | id: "
                          "e1000000-0000-0000-0000-000000000002\n"));
    CHECK(test, shows_one(&noon, "1 event on the night of 2026-10-25 (local time).\n",
                          "2026-10-25 12:00-13:00 Noon Example | series: none | status: published | id: "
                          "e1000000-0000-0000-0000-000000000004\n"));
}

static void t_brand_matches_organizer_and_co_organizer(ctest_t *test) {
    static const char line[] = "2026-12-04 23:00-07:00 Shared Example | series: none | status: published | id: "
                               "e1000000-0000-0000-0000-000000000003\n";
    calendar_answered party = vb_date("2026-12-04");
    calendar_answered garden = vb_date("2026-12-04");
    venue_calendar_entry *shared;
    CHECK(test, two_events());
    shared = vb_event(3, DEC_04_2200 + HOUR, DEC_05_0600 + HOUR, "Shared Example");
    CHECK(test, shared != NULL);
    shared->core.brand = 2;
    shared->core.extra_brands = 1;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    party.brand = 1;
    garden.brand = 2;
    CHECK(test, shows_two(&party, "2 events on the night of 2026-12-04 (local time).\n", line_example, line));
    CHECK(test, shows_one(&garden, "1 event on the night of 2026-12-04 (local time).\n", line));
}

static void t_series_matches_by_id_or_by_name_in_any_case(ctest_t *test) {
    static const char head[] = "1 event on the nights 2026-12-04 to 2026-12-05 (local time).\n";
    calendar_answered known = vb_find("2026-12-04", "2026-12-05");
    calendar_answered other = vb_find("2026-12-04", "2026-12-05");
    CHECK(test, two_events());
    known.series_given = 1;
    vb_series_id(known.series_id, 1);
    other.series_given = 1;
    vb_series_id(other.series_id, 9);
    CHECK(test, shows_one(&known, head, line_example));
    CHECK(test, shows_text(&other, "0 events on the nights 2026-12-04 to 2026-12-05 (local time).\n"));
}

static void t_a_series_without_a_name_or_not_in_the_table_shows_its_id(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, vb_standard() && vb_series(2, "") && vb_published(3, DEC_04_2200, DEC_05_0600, ""));
    CHECK(test, vb_published(4, DEC_04_2200, DEC_05_0600, "") && vb_link(3, 2) && vb_link(4, 7));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_two(&answered, "2 events on the night of 2026-12-04 (local time).\n",
                          "2026-12-04 22:00-06:00 (no name) | series: 5e000000-0000-0000-0000-000000000002 | status: published "
                          "| id: e1000000-0000-0000-0000-000000000003\n",
                          "2026-12-04 22:00-06:00 (no name) | series: 5e000000-0000-0000-0000-000000000007 | status: published "
                          "| id: e1000000-0000-0000-0000-000000000004\n"));
}

static bool statuses_staged(void) {
    if (!vb_standard()) return false;
    for (unsigned index = 0; index < 6; index++) {
        venue_calendar_entry *entry = vb_event(index + 1, DEC_04_2200 + (int64_t)(index + 1) * 60, DEC_05_0600, "S");
        if (entry == NULL) return false;
        entry->core.status = (uint8_t)(index == 5 ? 9 : index);
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool status_word_shown(const char *word) {
    char want[64] = "| status: ";
    strcat(want, word);
    strcat(want, " |");
    return vb_has(want);
}

static void t_every_status_has_its_word(ctest_t *test) {
    static const char *const words[] = {"draft", "published", "completed", "cancelled", "hidden", "unknown"};
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, statuses_staged());
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    for (unsigned index = 0; index < 6; index++) CHECK(test, status_word_shown(words[index]));
    CHECK(test, strncmp(calendar_view_vb_text(), "6 events on the night of 2026-12-04", 35) == 0);
}

static void t_control_bytes_in_a_name_are_shown_as_spaces(ctest_t *test) {
    static const char name[] = "Tab\tNight\x01X\x7F\xC3\xA9";
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, vb_standard() && vb_published(1, DEC_04_2200, DEC_05_0600, name) && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_one(&answered, "1 event on the night of 2026-12-04 (local time).\n",
                          "2026-12-04 22:00-06:00 Tab Night X \xC3\xA9 | series: none | status: published | id: "
                          "e1000000-0000-0000-0000-000000000001\n"));
}

static bool shows_invalid(const calendar_answered *answered) {
    vb_reply reply = {.is_error = true, .text = "the calendar holds text that is not valid UTF-8"};
    return vb_reply_is(answered, "", &reply);
}

static void t_invalid_utf8_in_a_shown_name_or_series_is_an_error(ctest_t *test) {
    calendar_answered fourth = vb_date("2026-12-04");
    calendar_answered fifth = vb_date("2026-12-05");
    CHECK(test, two_events());
    memcpy(vb_staged()->events[1].name, "Bad \xC3(", 6);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_one(&fourth, "1 event on the night of 2026-12-04 (local time).\n", line_example));
    CHECK(test, shows_invalid(&fifth));
    memcpy(vb_staged()->series[0].name, "\xFF", 2);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_invalid(&fourth));
}

static bool comes_before(const char *first, const char *second) {
    const char *first_at = strstr(calendar_view_vb_text(), first);
    const char *second_at = strstr(calendar_view_vb_text(), second);
    return first_at != NULL && second_at != NULL && first_at < second_at;
}

static bool ordered_events_staged(void) {
    if (!two_events() || !vb_published(5, DEC_04_2200, DEC_05_0600, "Tie Example")) return false;
    return vb_published(3, DEC_04_2200 - HOUR, DEC_04_2200, "Early Example") && calendar_view_vb_publish() == EVTEST_OK;
}

static void t_lines_follow_the_selector_order(ctest_t *test) {
    calendar_answered answered = vb_find("2026-12-04", "2026-12-05");
    CHECK(test, ordered_events_staged());
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK(test, strncmp(calendar_view_vb_text(), "4 events on the nights", 22) == 0);
    CHECK(test, comes_before("21:00-22:00 Early Example", "22:00-06:00 Example Night"));
    CHECK(test, comes_before("Example Night", "Tie Example"));
    CHECK(test, comes_before("Tie Example", "Second Example"));
}

static void t_an_event_that_ends_where_it_starts_belongs_to_its_own_night(ctest_t *test) {
    calendar_answered before = vb_date("2026-12-03");
    calendar_answered own = vb_date("2026-12-04");
    CHECK(test, vb_standard() && vb_published(1, VB_NOON_DEC_4, VB_NOON_DEC_4, "Point") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows(&before) && vb_text_is("0 events on the night of 2026-12-03 (local time).\n"));
    CHECK(test, vb_shows(&own) && vb_has("1 event on the night of 2026-12-04") && vb_has("2026-12-04 12:00-12:00 Point"));
}

static void t_an_event_that_ends_before_it_starts_belongs_to_its_own_night(ctest_t *test) {
    calendar_answered before = vb_date("2026-12-03");
    calendar_answered own = vb_date("2026-12-04");
    CHECK(test, vb_standard() && vb_published(1, VB_NOON_DEC_4, VB_NOON_DEC_4 - VB_DAY, "Back") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows(&before) && vb_has("0 events on the night of 2026-12-03"));
    CHECK(test, vb_shows(&own) && vb_has("1 event on the night of 2026-12-04"));
}

CTEST_SUITE("calendar_view_find",
            {"one_night_gives_its_event_in_local_time", t_one_night_gives_its_event_in_local_time},
            {"a_range_gives_every_event_in_order", t_a_range_gives_every_event_in_order},
            {"a_range_of_one_night_keeps_the_range_form", t_a_range_of_one_night_keeps_the_range_form},
            {"no_event_is_an_empty_list_not_an_error", t_no_event_is_an_empty_list_not_an_error},
            {"an_event_after_midnight_belongs_to_the_night_before", t_an_event_after_midnight_belongs_to_the_night_before},
            {"an_end_two_days_later_shows_its_date_and_spans_both_nights",
             t_an_end_two_days_later_shows_its_date_and_spans_both_nights},
            {"local_time_follows_both_changes_of_summer_time", t_local_time_follows_both_changes_of_summer_time},
            {"brand_matches_organizer_and_co_organizer", t_brand_matches_organizer_and_co_organizer},
            {"series_matches_by_id_or_by_name_in_any_case", t_series_matches_by_id_or_by_name_in_any_case},
            {"a_series_without_a_name_or_not_in_the_table_shows_its_id",
             t_a_series_without_a_name_or_not_in_the_table_shows_its_id},
            {"every_status_has_its_word", t_every_status_has_its_word},
            {"control_bytes_in_a_name_are_shown_as_spaces", t_control_bytes_in_a_name_are_shown_as_spaces},
            {"invalid_utf8_in_a_shown_name_or_series_is_an_error", t_invalid_utf8_in_a_shown_name_or_series_is_an_error},
            {"lines_follow_the_selector_order", t_lines_follow_the_selector_order},
            {"an_event_that_ends_where_it_starts_belongs_to_its_own_night",
             t_an_event_that_ends_where_it_starts_belongs_to_its_own_night},
            {"an_event_that_ends_before_it_starts_belongs_to_its_own_night",
             t_an_event_that_ends_before_it_starts_belongs_to_its_own_night})
