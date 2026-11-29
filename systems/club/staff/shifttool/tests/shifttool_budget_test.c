#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

enum { NIGHTS = 31, ADDED_PER_NIGHT = 12 };

static char g_first[STFX_TEXT_CAP];

static void event_uuid(int night, char *out, size_t cap) {
    snprintf(out, cap, "b2000000-0000-4000-8000-0000000000%02d", night);
}

static bool add_doors(const char *text) {
    shifts_put_t put;
    int i;
    memset(&put, 0, sizeof put);
    if (!club_id_from_uuid_text(put.event, text, strlen(text))) return false;
    put.position = STFX_DOOR;
    for (i = 0; i < ADDED_PER_NIGHT; i++) {
        if (!stfx_submit(SHIFTS_ADD, &put, sizeof put)) return false;
    }
    return true;
}

static bool full_month(void) {
    char text[40], date[16];
    int night;
    if (!stfx_scene()) return false;
    for (night = 1; night <= NIGHTS; night++) {
        event_uuid(night, text, sizeof text);
        snprintf(date, sizeof date, "2027-01-%02d", night);
        if (!stfx_event(text, date, 22, 0, 420, "Velvet Night", STFX_VELVET) || !add_doors(text)) return false;
    }
    return true;
}

static const char *first_line(const char *text) {
    static char line[256];
    size_t n = strcspn(text, "\n");
    if (n >= sizeof line) n = sizeof line - 1u;
    memcpy(line, text, n);
    line[n] = 0;
    return line;
}

static size_t count_of(const char *text, const char *needle) {
    size_t n = 0;
    const char *at = strstr(text, needle);
    while (at != NULL) {
        n++;
        at = strstr(at + 1, needle);
    }
    return n;
}

static void t_a_month_of_nights_is_cut_at_a_whole_event_with_its_offset(ctest_t *t) {
    bool is_error = true;
    size_t shown, more = 0, next = 0;
    const char *last;
    char arguments[128];
    CHECK(t, full_month());
    strcpy(g_first, stfx_call("list_shifts", "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-31\"}", &is_error));
    CHECK(t, !is_error);
    CHECK(t, strlen(g_first) <= STFX_TEXT_BUDGET);
    CHECK_EQ_STR(t, first_line(g_first), "31 events from 2027-01-01 to 2027-01-31, 496 shifts, 496 open.");
    last = strstr(g_first, "More not shown: ");
    CHECK(t, last != NULL);
    CHECK(t, last != NULL && sscanf(last, "More not shown: %zu events; call again with offset %zu.\n", &more, &next) == 2);
    shown = count_of(g_first, "| event ");
    CHECK_EQ_U64(t, shown, next);
    CHECK_EQ_U64(t, more + next, NIGHTS);
    CHECK_EQ_U64(t, count_of(g_first, "  door 12 |"), shown);
    snprintf(arguments, sizeof arguments, "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-31\",\"offset\":%zu}", next);
    last = stfx_call("list_shifts", arguments, &is_error);
    CHECK_EQ_STR(t, first_line(last), "31 events from 2027-01-01 to 2027-01-31, 496 shifts, 496 open.");
    CHECK_EQ_U64(t, count_of(last, "| event "), more);
    CHECK(t, strstr(last, "More not shown") == NULL);
    CHECK(t, strstr(last, "2027-01-31 Sun 22:00-05:00 | Velvet Night") != NULL);
}

static void t_an_offset_past_the_end_shows_only_the_count(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"offset\":3}", &is_error),
                 "3 events from 2026-12-01 to 2026-12-07, 4 shifts, 4 open.\n");
    CHECK_EQ_STR(t, stfx_call("list_default_shifts", "{\"offset\":1}", &is_error), "1 series with default shifts.\n");
    CHECK(t, !is_error);
}

static void t_a_list_of_series_is_cut_and_continued(ctest_t *t) {
    bool is_error = true;
    char series[40], name[32];
    size_t more = 0, next = 0;
    const char *last;
    int n;
    static const shifts_line_t lines[] = {{1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0},
                                          {1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0},
                                          {1, 1, 0, 0}, {2, 1, 0, 0}};
    CHECK(t, stfx_scene());
    for (n = 0; n < 60; n++) {
        snprintf(series, sizeof series, "e5000000-0000-4000-8000-0000000000%02d", n);
        snprintf(name, sizeof name, "Invented Series %02d", n);
        CHECK(t, stfx_series(series, name) && stfx_defaults(series, lines, 12));
    }
    strcpy(g_first, stfx_call("list_default_shifts", NULL, &is_error));
    CHECK(t, strlen(g_first) <= STFX_TEXT_BUDGET);
    CHECK(t, !strncmp(g_first, "61 series with default shifts.\n", 31));
    last = strstr(g_first, "More not shown: ");
    CHECK(t, last != NULL && sscanf(last, "More not shown: %zu series; call again with offset %zu.\n", &more, &next) == 2);
    CHECK_EQ_U64(t, more + next, 61);
    CHECK_EQ_U64(t, count_of(g_first, "| since "), next);
}

CTEST_SUITE("shifttool_budget",
            {"a_month_of_nights_is_cut_at_a_whole_event_with_its_offset",
             t_a_month_of_nights_is_cut_at_a_whole_event_with_its_offset},
            {"an_offset_past_the_end_shows_only_the_count", t_an_offset_past_the_end_shows_only_the_count},
            {"a_list_of_series_is_cut_and_continued", t_a_list_of_series_is_cut_and_continued})
