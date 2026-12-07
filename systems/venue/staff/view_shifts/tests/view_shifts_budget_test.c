#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { NIGHTS = 31, ADDED_PER_NIGHT = 12 };

static char first[VB_TEXT_MAX * 8];

static bool full_month(void) {
    char text[40];
    char date[16];
    if (!vb_scene()) return false;
    for (int night = 1; night <= NIGHTS; night++) {
        vb_event_spec event = {text, date, 22, 0, 420, "Velvet Night", VB_VELVET, 0};
        (void)snprintf(text, sizeof text, "b2000000-0000-4000-8000-0000000000%02d", night);
        (void)snprintf(date, sizeof date, "2027-01-%02d", night);
        if (!view_shifts_vb_event(&event) || !vb_add_doors(text, ADDED_PER_NIGHT)) return false;
    }
    return vb_publish();
}

static const char *first_line(const char *text) {
    static char line[256];
    size_t length = strcspn(text, "\n");
    if (length >= sizeof line) length = sizeof line - 1u;
    memcpy(line, text, length);
    line[length] = 0;
    return line;
}

static size_t count_of(const char *text, const char *needle) {
    size_t found = 0;
    const char *cursor = strstr(text, needle);
    while (cursor != NULL) {
        found++;
        cursor = strstr(cursor + 1, needle);
    }
    return found;
}

static staff_answered_shifts month_list(uint32_t offset) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.target = STAFF_TARGET_RANGE;
    answered.from_night = vb_day("2027-01-01");
    answered.to_night = vb_day("2027-01-31");
    answered.offset = offset;
    return answered;
}

static void t_a_month_of_nights_is_cut_at_a_whole_event_with_its_offset(ctest_t *test) {
    staff_answered_shifts answered = month_list(0);
    bool is_error = true;
    size_t more = 0;
    size_t next = 0;
    const char *last;
    CHECK(test, full_month());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    strcpy(first, vb_text(&is_error));
    CHECK(test, !is_error && strlen(first) <= 24000u);
    CHECK_EQ_STR(test, first_line(first), "31 events from 2027-01-01 to 2027-01-31, 496 shifts, 496 open.");
    last = strstr(first, "More not shown: ");
    CHECK(test, last != NULL && sscanf(last, "More not shown: %zu events; call again with offset %zu.\n", &more, &next) == 2);
    CHECK_EQ_U64(test, count_of(first, "| event "), next);
    CHECK_EQ_U64(test, more + next, NIGHTS);
    CHECK_EQ_U64(test, count_of(first, "  door 12 |"), next);
    answered = month_list((uint32_t)next);
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    last = vb_text(&is_error);
    CHECK_EQ_U64(test, count_of(last, "| event "), more);
    CHECK(test, strstr(last, "More not shown") == NULL);
    CHECK(test, strstr(last, "2027-01-31 Sun 22:00-05:00 | Velvet Night") != NULL);
}

static void t_the_budget_line_appears_at_the_old_place(ctest_t *test) {
    staff_answered_shifts answered = month_list(0);
    bool is_error = true;
    const char *text;
    const char *line;
    size_t head;
    size_t shown_blocks;
    size_t block;
    CHECK(test, full_month());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    text = vb_text(&is_error);
    line = strstr(text, "More not shown: ");
    CHECK(test, line != NULL);
    head = strlen(first_line(text)) + 1u;
    shown_blocks = count_of(text, "| event ");
    block = ((size_t)(line - text) - head) / shown_blocks;
    CHECK(test, head + shown_blocks * block <= 24000u - 256u);
    CHECK(test, head + (shown_blocks + 1u) * block > 24000u - 256u);
}

static void t_an_offset_past_the_end_shows_only_the_count(ctest_t *test) {
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts defaults = vb_answered(STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_OUTCOME_READ);
    listed.offset = 3;
    defaults.offset = 1;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&listed, "", "3 events from 2026-12-01 to 2026-12-07, 4 shifts, 4 open.\n"));
    CHECK(test, vb_says(&defaults, "", "1 series with default shifts.\n"));
}

static void t_a_list_of_series_is_cut_and_continued(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_OUTCOME_READ);
    bool is_error = true;
    size_t more = 0;
    size_t next = 0;
    const char *last;
    CHECK(test, vb_scene() && vb_series_with_defaults(60) && vb_publish());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    strcpy(first, vb_text(&is_error));
    CHECK(test, strlen(first) <= 24000u);
    CHECK(test, strncmp(first, "61 series with default shifts.\n", 31) == 0);
    last = strstr(first, "More not shown: ");
    CHECK(test, last != NULL && sscanf(last, "More not shown: %zu series; call again with offset %zu.\n", &more, &next) == 2);
    CHECK_EQ_U64(test, more + next, 61);
    CHECK_EQ_U64(test, count_of(first, "| since "), next);
}

static void t_every_overlap_of_a_person_is_listed(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_row_spec own = {VB_SUN, VB_DJ, 1, STAFF_ROW_ADDED, VB_SAM};
    char text[40];
    CHECK(test, vb_scene() && vb_row(&own));
    for (int night = 1; night <= 20; night++) {
        vb_event_spec event = {text, "2026-12-06", 18, 0, 240, "Overlap Night", NULL, 0};
        vb_row_spec row = {text, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
        (void)snprintf(text, sizeof text, "c1000000-0000-4000-8000-0000000000%02d", night);
        CHECK(test, view_shifts_vb_event(&event) && vb_row(&row));
    }
    CHECK(test, vb_publish());
    vb_on_event(&answered, VB_SUN);
    vb_on_shift(&answered, VB_DJ, 1, VB_SAM);
    CHECK(test, vb_contains(&answered, "Overlap: Sam Sample (#2) is also on door 1 18:00-22:00 at Overlap Night on 2026-12-06"));
    CHECK_EQ_U64(test, count_of(vb_text(&(bool){false}), "Overlap: "), 20);
}

CTEST_SUITE("view_shifts_budget",
            {"a_month_of_nights_is_cut_at_a_whole_event_with_its_offset",
             t_a_month_of_nights_is_cut_at_a_whole_event_with_its_offset},
            {"the_budget_line_appears_at_the_old_place", t_the_budget_line_appears_at_the_old_place},
            {"an_offset_past_the_end_shows_only_the_count", t_an_offset_past_the_end_shows_only_the_count},
            {"a_list_of_series_is_cut_and_continued", t_a_list_of_series_is_cut_and_continued},
            {"every_overlap_of_a_person_is_listed", t_every_overlap_of_a_person_is_listed})
