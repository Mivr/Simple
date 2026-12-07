#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { DEC_04_2200 = 1796414400, DEC_05_0600 = 1796443200, DAY = 86400 };

static bool series_staged(void) {
    return vb_standard() && vb_series(3, "Workshop Example") && vb_series(1, "Monthly Example") &&
           vb_series(2, "Monthly Example");
}

static bool events_staged(void) {
    venue_calendar_entry *draft;
    if (!vb_published(1, DEC_04_2200, DEC_05_0600, "First") || !vb_link(1, 1)) return false;
    if (!vb_published(2, DEC_04_2200 + DAY, DEC_05_0600 + DAY, "Second") || !vb_link(2, 1)) return false;
    draft = vb_event(4, DEC_04_2200 + 2 * DAY, DEC_05_0600 + 2 * DAY, "Draft");
    if (draft == NULL) return false;
    draft->core.status = 0;
    return vb_link(4, 1) && vb_published(5, DEC_04_2200, DEC_05_0600, "Third") && vb_link(5, 3);
}

static bool three_series(void) {
    return series_staged() && events_staged() && calendar_view_vb_publish() == EVTEST_OK;
}

static bool shows_text(const char *text) {
    calendar_answered answered = vb_list_series();
    return vb_shows(&answered) && !vb_is_error() && vb_text_is(text);
}

static void t_series_are_listed_by_name_then_id_with_upcoming_counts(ctest_t *test) {
    CHECK(test, three_series());
    vb_set_now(DEC_04_2200);
    CHECK(test, shows_text("3 series.\n"
                           "Monthly Example | upcoming: 2 | id: 5e000000-0000-0000-0000-000000000001\n"
                           "Monthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"
                           "Workshop Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000003\n"));
}

static void t_an_event_that_ended_is_no_longer_upcoming(ctest_t *test) {
    CHECK(test, three_series());
    vb_set_now(DEC_05_0600 + 1);
    CHECK(test, shows_text("3 series.\n"
                           "Monthly Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000001\n"
                           "Monthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"
                           "Workshop Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000003\n"));
    vb_set_now(DEC_05_0600);
    CHECK(test, shows_text("3 series.\n"
                           "Monthly Example | upcoming: 2 | id: 5e000000-0000-0000-0000-000000000001\n"
                           "Monthly Example | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"
                           "Workshop Example | upcoming: 1 | id: 5e000000-0000-0000-0000-000000000003\n"));
}

static void t_no_series_is_an_empty_list(ctest_t *test) {
    CHECK(test, vb_open() && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_text("0 series.\n"));
}

static void t_one_series_and_an_empty_name(ctest_t *test) {
    CHECK(test, vb_open() && vb_series(9, "") && vb_series(8, "Tab\tName") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_text("2 series.\n"
                           "(no name) | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000009\n"
                           "Tab Name | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000008\n"));
    memset(&vb_staged()->series[0], 0, sizeof vb_staged()->series[0]);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_text("1 series.\nTab Name | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000008\n"));
}

static void t_an_invalid_series_name_is_an_error(ctest_t *test) {
    calendar_answered answered = vb_list_series();
    vb_reply reply = {.is_error = true, .text = "the calendar holds text that is not valid UTF-8"};
    CHECK(test, three_series());
    memcpy(vb_staged()->series[0].name, "W\xE2\x82", 4);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_reply_is(&answered, "", &reply));
}

static void t_a_series_stored_twice_is_listed_once(ctest_t *test) {
    CHECK(test, vb_open() && vb_series(1, "First Name") && vb_series(2, "Other") && vb_series(1, "Second Name"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, shows_text("2 series.\n"
                           "First Name | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000001\n"
                           "Other | upcoming: 0 | id: 5e000000-0000-0000-0000-000000000002\n"));
}

static void t_a_full_series_table_fits_the_budget(ctest_t *test) {
    char name[VENUE_CALENDAR_TEXT + 1];
    calendar_answered answered = vb_list_series();
    CHECK(test, vb_open());
    memset(name, 'n', VENUE_CALENDAR_TEXT);
    name[VENUE_CALENDAR_TEXT] = '\0';
    for (unsigned number = 1; number <= VENUE_CALENDAR_SERIES_CAP; number++) CHECK(test, vb_series(number, name));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows(&answered));
    CHECK_EQ_U64(test, vb_lines(), 65);
    CHECK(test, vb_text_bytes() < CALENDAR_VIEW_TEXT_BUDGET && !vb_is_error());
}

CTEST_SUITE("calendar_view_series",
            {"series_are_listed_by_name_then_id_with_upcoming_counts",
             t_series_are_listed_by_name_then_id_with_upcoming_counts},
            {"an_event_that_ended_is_no_longer_upcoming", t_an_event_that_ended_is_no_longer_upcoming},
            {"no_series_is_an_empty_list", t_no_series_is_an_empty_list},
            {"one_series_and_an_empty_name", t_one_series_and_an_empty_name},
            {"an_invalid_series_name_is_an_error", t_an_invalid_series_name_is_an_error},
            {"a_series_stored_twice_is_listed_once", t_a_series_stored_twice_is_listed_once},
            {"a_full_series_table_fits_the_budget", t_a_full_series_table_fits_the_budget})
