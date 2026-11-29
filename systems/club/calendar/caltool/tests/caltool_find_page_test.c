#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/caltool/tests/cthub.h"

enum { DEC_04_2000 = 1796407200, DEC_05_0600 = 1796443200, MANY = 101, LONG_NAME = 56, TEXT_BUDGET = 24000 };

static const char long_series[] = "Long Series Name Example Long Series Name Example Long S";
static const char head_101[] = "101 events on the night of 2026-12-04 (local time).\n";

static void long_name(char out[LONG_NAME + 1], unsigned n) {
    snprintf(out, LONG_NAME + 1, "Event %03u with a long invented name to fill the field ab", n);
}

static bool many_events(unsigned count, bool long_text) {
    unsigned i;
    bool ok = cth_open() && cth_brand(1, "Party Hall") && cth_series(1, long_series);
    for (i = 0; ok && i < count; i++) {
        char name[LONG_NAME + 1];
        cth_event_t e = {i + 1, DEC_04_2000 + (int64_t)i * 60, DEC_05_0600, 1, 0, 1};
        long_name(name, i + 1);
        ok = cth_event(&e) && (long_text ? cth_name(i + 1, name, LONG_NAME) && cth_in_series(i + 1, 1)
                                         : cth_name(i + 1, "Short", 5));
    }
    return ok;
}

static size_t count_lines(const char *text) {
    size_t n = 0;
    for (; *text != '\0'; text++) {
        if (*text == '\n') n++;
    }
    return n;
}

static const char *last_line(const char *text) {
    size_t len = strlen(text);
    const char *p = text + (len > 0 ? len - 1 : 0);
    while (p > text && p[-1] != '\n') p--;
    return p;
}

static bool call_find(const char *args_json) {
    bool is_error = true;
    return cth_call(CTH_FIND, args_json, CTH_TEXT_CAP, &is_error) && !is_error;
}

static void t_more_than_a_hundred_events_show_a_hundred_and_a_closing_line(ctest_t *t) {
    CHECK(t, many_events(MANY, false));
    CHECK(t, call_find("{\"date\":\"2026-12-04\"}"));
    CHECK(t, strncmp(cth_text(), head_101, sizeof head_101 - 1) == 0);
    CHECK_EQ_U64(t, count_lines(cth_text()), 1 + CALTOOL_FIND_SHOWN_MAX + 1);
    CHECK_EQ_STR(t, last_line(cth_text()), "1 more event not shown; call find_events again with offset 100.\n");
    CHECK(t, strstr(cth_text(), "e1000000-0000-0000-0000-000000000064\n") != NULL);
    CHECK(t, strstr(cth_text(), "e1000000-0000-0000-0000-000000000065\n") == NULL);
}

static void t_the_offset_of_the_closing_line_shows_the_rest(ctest_t *t) {
    CHECK(t, many_events(MANY, false));
    CHECK(t, call_find("{\"date\":\"2026-12-04\",\"offset\":100}"));
    CHECK_EQ_STR(t, cth_text(),
                 "101 events on the night of 2026-12-04 (local time); showing from offset 100.\n"
                 "2026-12-04 21:40-06:00 Short | series: none | status: published | id: "
                 "e1000000-0000-0000-0000-000000000065\n");
}

static void t_an_offset_past_the_end_shows_only_the_count(ctest_t *t) {
    CHECK(t, many_events(3, false));
    CHECK(t, call_find("{\"date\":\"2026-12-04\",\"offset\":3}"));
    CHECK_EQ_STR(t, cth_text(), "3 events on the night of 2026-12-04 (local time); showing from offset 3.\n");
    CHECK(t, call_find("{\"date\":\"2026-12-04\",\"offset\":9000000000000000000}"));
    CHECK_EQ_STR(t, cth_text(),
                 "3 events on the night of 2026-12-04 (local time); showing from offset 9000000000000000000.\n");
}

static void t_an_offset_inside_the_list_starts_there(ctest_t *t) {
    CHECK(t, many_events(3, false));
    CHECK(t, call_find("{\"date\":\"2026-12-04\",\"offset\":1}"));
    CHECK_EQ_STR(t, cth_text(),
                 "3 events on the night of 2026-12-04 (local time); showing from offset 1.\n"
                 "2026-12-04 20:01-06:00 Short | series: none | status: published | id: "
                 "e1000000-0000-0000-0000-000000000002\n"
                 "2026-12-04 20:02-06:00 Short | series: none | status: published | id: "
                 "e1000000-0000-0000-0000-000000000003\n");
}

static void t_long_lines_stop_at_the_text_budget_with_a_closing_line(ctest_t *t) {
    CHECK(t, many_events(CALTOOL_FIND_SHOWN_MAX, true));
    CHECK(t, call_find("{\"date\":\"2026-12-04\"}"));
    CHECK(t, cth_text_len() <= TEXT_BUDGET);
    CHECK_EQ_U64(t, count_lines(cth_text()), 1 + 95 + 1);
    CHECK_EQ_STR(t, last_line(cth_text()), "5 more events not shown; call find_events again with offset 95.\n");
    CHECK(t, strstr(cth_text(), "Event 095 with a long invented name") != NULL);
    CHECK(t, strstr(cth_text(), "Event 096 with a long invented name") == NULL);
}

static void t_the_budget_closing_offset_continues_without_a_gap(ctest_t *t) {
    char name[LONG_NAME + 1];
    CHECK(t, many_events(CALTOOL_FIND_SHOWN_MAX, true));
    CHECK(t, call_find("{\"date\":\"2026-12-04\",\"offset\":95}"));
    CHECK_EQ_U64(t, count_lines(cth_text()), 1 + 5);
    long_name(name, 96);
    CHECK(t, strstr(cth_text(), name) != NULL);
    CHECK_EQ_STR(t, last_line(cth_text()),
                 "2026-12-04 21:39-06:00 Event 100 with a long invented name to fill the field ab | series: Long "
                 "Series Name Example Long Series Name Example Long S (5e000000-0000-0000-0000-000000000001) | "
                 "status: published | id: e1000000-0000-0000-0000-000000000064\n");
}

CTEST_SUITE("caltool_find_page",
            { "more_than_a_hundred_events_show_a_hundred_and_a_closing_line",
              t_more_than_a_hundred_events_show_a_hundred_and_a_closing_line },
            { "the_offset_of_the_closing_line_shows_the_rest", t_the_offset_of_the_closing_line_shows_the_rest },
            { "an_offset_past_the_end_shows_only_the_count", t_an_offset_past_the_end_shows_only_the_count },
            { "an_offset_inside_the_list_starts_there", t_an_offset_inside_the_list_starts_there },
            { "long_lines_stop_at_the_text_budget_with_a_closing_line",
              t_long_lines_stop_at_the_text_budget_with_a_closing_line },
            { "the_budget_closing_offset_continues_without_a_gap",
              t_the_budget_closing_offset_continues_without_a_gap })
