#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { DEC_04_2000 = 1796407200, DEC_05_0600 = 1796443200, MANY = 101, LONG_NAME = 56 };

static const char long_series[] = "Long Series Name Example Long Series Name Example Long S";
static const char head_101[] = "101 events on the night of 2026-12-04 (local time).\n";

static void long_name(char out[LONG_NAME + 1], unsigned number) {
    snprintf(out, LONG_NAME + 1, "Event %03u with a long invented name to fill the field ab", number);
}

static bool many_events(unsigned count, bool long_text) {
    bool opened = vb_standard() && vb_series(1, long_series);
    for (unsigned index = 0; opened && index < count; index++) {
        char name[LONG_NAME + 1];
        venue_calendar_entry *entry;
        long_name(name, index + 1);
        entry = vb_event(index + 1, DEC_04_2000 + (int64_t)index * 60, DEC_05_0600, long_text ? name : "Short");
        opened = entry != NULL && (!long_text || vb_link(index + 1, 1));
    }
    return opened && calendar_view_vb_publish() == EVTEST_OK;
}

static bool call_find(uint64_t offset) {
    calendar_answered answered = vb_date("2026-12-04");
    answered.offset = (int64_t)offset;
    return vb_shows(&answered) && !vb_is_error();
}

static void t_more_than_a_hundred_events_show_a_hundred_and_a_closing_line(ctest_t *test) {
    CHECK(test, many_events(MANY, false));
    CHECK(test, call_find(0));
    CHECK(test, strncmp(calendar_view_vb_text(), head_101, sizeof head_101 - 1) == 0);
    CHECK_EQ_U64(test, vb_lines(), 1 + CALENDAR_VIEW_SHOWN_MAX + 1);
    CHECK_EQ_STR(test, vb_last_line(), "1 more event not shown; call find_events again with offset 100.\n");
    CHECK(test, vb_has("e1000000-0000-0000-0000-000000000064\n"));
    CHECK(test, !vb_has("e1000000-0000-0000-0000-000000000065\n"));
}

static void t_the_offset_of_the_closing_line_shows_the_rest(ctest_t *test) {
    CHECK(test, many_events(MANY, false));
    CHECK(test, call_find(100));
    CHECK(test, vb_text_is("101 events on the night of 2026-12-04 (local time); showing from offset 100.\n"
                           "2026-12-04 21:40-06:00 Short | series: none | status: published | id: "
                           "e1000000-0000-0000-0000-000000000065\n"));
}

static void t_an_offset_past_the_end_shows_only_the_count(ctest_t *test) {
    CHECK(test, many_events(3, false));
    CHECK(test, call_find(3));
    CHECK(test, vb_text_is("3 events on the night of 2026-12-04 (local time); showing from offset 3.\n"));
    CHECK(test, call_find(9000000000000000000u));
    CHECK(test, vb_text_is("3 events on the night of 2026-12-04 (local time); showing from offset 9000000000000000000.\n"));
}

static void t_an_offset_inside_the_list_starts_there(ctest_t *test) {
    CHECK(test, many_events(3, false));
    CHECK(test, call_find(1));
    CHECK(test, vb_text_is("3 events on the night of 2026-12-04 (local time); showing from offset 1.\n"
                           "2026-12-04 20:01-06:00 Short | series: none | status: published | id: "
                           "e1000000-0000-0000-0000-000000000002\n"
                           "2026-12-04 20:02-06:00 Short | series: none | status: published | id: "
                           "e1000000-0000-0000-0000-000000000003\n"));
}

static void t_long_lines_stop_at_the_text_budget_with_a_closing_line(ctest_t *test) {
    CHECK(test, many_events(CALENDAR_VIEW_SHOWN_MAX, true));
    CHECK(test, call_find(0));
    CHECK(test, vb_text_bytes() <= CALENDAR_VIEW_TEXT_BUDGET);
    CHECK_EQ_U64(test, vb_lines(), 1 + 95 + 1);
    CHECK_EQ_STR(test, vb_last_line(), "5 more events not shown; call find_events again with offset 95.\n");
    CHECK(test, vb_has("Event 095 with a long invented name"));
    CHECK(test, !vb_has("Event 096 with a long invented name"));
}

static void t_the_budget_closing_offset_continues_without_a_gap(ctest_t *test) {
    char name[LONG_NAME + 1];
    CHECK(test, many_events(CALENDAR_VIEW_SHOWN_MAX, true));
    CHECK(test, call_find(95));
    CHECK_EQ_U64(test, vb_lines(), 1 + 5);
    long_name(name, 96);
    CHECK(test, vb_has(name));
    CHECK_EQ_STR(test, vb_last_line(),
                 "2026-12-04 21:39-06:00 Event 100 with a long invented name to fill the field ab | series: Long "
                 "Series Name Example Long Series Name Example Long S (5e000000-0000-0000-0000-000000000001) | "
                 "status: published | id: e1000000-0000-0000-0000-000000000064\n");
}

static size_t second_line_bytes(void) {
    const char *first_end = strchr(calendar_view_vb_text(), '\n');
    const char *second_end = first_end == NULL ? NULL : strchr(first_end + 1, '\n');
    return second_end == NULL ? 0 : (size_t)(second_end - first_end);
}

static void t_the_budget_line_appears_at_the_old_place(ctest_t *test) {
    const size_t limit = CALENDAR_VIEW_TEXT_BUDGET - CALENDAR_VIEW_CLOSING_RESERVE;
    size_t next_line;
    size_t shown;
    CHECK(test, many_events(CALENDAR_VIEW_SHOWN_MAX, true));
    CHECK(test, call_find(95));
    next_line = second_line_bytes();
    CHECK(test, call_find(0));
    shown = vb_text_bytes() - strlen(vb_last_line());
    CHECK(test, next_line > 0 && shown <= limit && shown + next_line > limit);
}

static bool plain_events(unsigned count, const unsigned *lengths) {
    char name[LONG_NAME + 1];
    bool staged = vb_standard() && vb_series(1, long_series);
    for (unsigned index = 0; staged && index < count; index++) {
        memset(name, 'x', LONG_NAME);
        name[lengths == NULL ? LONG_NAME : lengths[index]] = '\0';
        staged = vb_event(index + 1, DEC_04_2000 + (int64_t)index * 60, DEC_05_0600, name) != NULL && vb_link(index + 1, 1);
    }
    return staged && calendar_view_vb_publish() == EVTEST_OK;
}

static bool measured(size_t *head, size_t *line) {
    const char *first_end;
    const char *second_end;
    if (!plain_events(CALENDAR_VIEW_SHOWN_MAX, NULL) || !call_find(0)) return false;
    first_end = strchr(calendar_view_vb_text(), '\n');
    second_end = first_end == NULL ? NULL : strchr(first_end + 1, '\n');
    if (second_end == NULL) return false;
    *head = (size_t)(first_end - calendar_view_vb_text()) + 1;
    *line = (size_t)(second_end - first_end);
    return true;
}

static bool shown_lines_for(size_t target, size_t *wanted) {
    static unsigned lengths[CALENDAR_VIEW_SHOWN_MAX];
    size_t head = 0;
    size_t line = 0;
    size_t fits;
    size_t diff;
    if (!measured(&head, &line)) return false;
    fits = (target - head + line - 1) / line;
    diff = head + fits * line - target;
    for (unsigned index = 0; index < CALENDAR_VIEW_SHOWN_MAX; index++) lengths[index] = LONG_NAME;
    for (size_t index = fits; index > 0 && diff > 0; index--) {
        size_t cut = diff < LONG_NAME - 1 ? diff : LONG_NAME - 1;
        lengths[index - 1] = (unsigned)(LONG_NAME - cut);
        diff -= cut;
    }
    *wanted = fits;
    return diff == 0 && plain_events(CALENDAR_VIEW_SHOWN_MAX, lengths) && call_find(0);
}

static void t_a_line_that_ends_exactly_at_the_limit_is_shown(ctest_t *test) {
    const size_t limit = CALENDAR_VIEW_TEXT_BUDGET - CALENDAR_VIEW_CLOSING_RESERVE;
    size_t fits = 0;
    CHECK(test, shown_lines_for(limit, &fits));
    CHECK_EQ_U64(test, vb_lines(), 1 + fits + 1);
    CHECK(test, vb_text_bytes() - strlen(vb_last_line()) == limit);
}

static void t_a_line_that_ends_one_byte_past_the_limit_is_not_shown(ctest_t *test) {
    const size_t limit = CALENDAR_VIEW_TEXT_BUDGET - CALENDAR_VIEW_CLOSING_RESERVE;
    size_t fits = 0;
    CHECK(test, shown_lines_for(limit + 1, &fits));
    CHECK_EQ_U64(test, vb_lines(), 1 + (fits - 1) + 1);
    CHECK(test, vb_text_bytes() - strlen(vb_last_line()) <= limit);
}

CTEST_SUITE("calendar_view_page",
            {"more_than_a_hundred_events_show_a_hundred_and_a_closing_line",
             t_more_than_a_hundred_events_show_a_hundred_and_a_closing_line},
            {"the_offset_of_the_closing_line_shows_the_rest", t_the_offset_of_the_closing_line_shows_the_rest},
            {"an_offset_past_the_end_shows_only_the_count", t_an_offset_past_the_end_shows_only_the_count},
            {"an_offset_inside_the_list_starts_there", t_an_offset_inside_the_list_starts_there},
            {"long_lines_stop_at_the_text_budget_with_a_closing_line",
             t_long_lines_stop_at_the_text_budget_with_a_closing_line},
            {"the_budget_closing_offset_continues_without_a_gap", t_the_budget_closing_offset_continues_without_a_gap},
            {"the_budget_line_appears_at_the_old_place", t_the_budget_line_appears_at_the_old_place},
            {"a_line_that_ends_exactly_at_the_limit_is_shown", t_a_line_that_ends_exactly_at_the_limit_is_shown},
            {"a_line_that_ends_one_byte_past_the_limit_is_not_shown", t_a_line_that_ends_one_byte_past_the_limit_is_not_shown})
