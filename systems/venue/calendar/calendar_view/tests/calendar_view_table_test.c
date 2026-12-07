#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

typedef struct table_row {
    uint16_t tool;
    const char *text;
} table_row;

static const table_row table_rows[] = {
    {CALENDAR_VIEW_TOOL_UPCOMING, "unknown argument; the arguments are limit and brand"},
    {CALENDAR_VIEW_TOOL_UPCOMING, "limit must be an integer from 1 to 50"},
    {CALENDAR_VIEW_TOOL_UPCOMING, "brand must be a string"},
    {CALENDAR_VIEW_TOOL_UPCOMING, "unknown brand"},
    {CALENDAR_VIEW_TOOL_FIND, "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset"},
    {CALENDAR_VIEW_TOOL_FIND, "give either date or from_date and to_date, not both"},
    {CALENDAR_VIEW_TOOL_FIND, "give date, or from_date and to_date"},
    {CALENDAR_VIEW_TOOL_FIND, "from_date and to_date go together"},
    {CALENDAR_VIEW_TOOL_FIND, "date must be a date as YYYY-MM-DD"},
    {CALENDAR_VIEW_TOOL_FIND, "from_date must be a date as YYYY-MM-DD"},
    {CALENDAR_VIEW_TOOL_FIND, "to_date must be a date as YYYY-MM-DD"},
    {CALENDAR_VIEW_TOOL_FIND, "to_date must not be before from_date"},
    {CALENDAR_VIEW_TOOL_FIND, "the range is at most 62 nights"},
    {CALENDAR_VIEW_TOOL_FIND, "brand must be a string"},
    {CALENDAR_VIEW_TOOL_FIND, "unknown brand"},
    {CALENDAR_VIEW_TOOL_FIND, "series_id must be a string"},
    {CALENDAR_VIEW_TOOL_FIND, "unknown series"},
    {CALENDAR_VIEW_TOOL_FIND, "more than one series has that name; give its id"},
    {CALENDAR_VIEW_TOOL_FIND, "offset must be an integer, 0 or more"},
    {CALENDAR_VIEW_TOOL_SERIES, "list_series takes no arguments"},
};

static bool row_renders(const table_row *row) {
    calendar_answered answered = calendar_view_vb_answered(row->tool, CALENDAR_OUTCOME_BAD_ARGUMENTS);
    vb_reply reply = {.is_error = true, .text = row->text};
    return vb_reply_is(&answered, row->text, &reply);
}

static void t_every_argument_text_of_the_ask_is_written_as_it_came(ctest_t *test) {
    CHECK(test, vb_standard() && calendar_view_vb_publish() == EVTEST_OK);
    for (size_t index = 0; index < sizeof table_rows / sizeof table_rows[0]; index++) CHECK(test, row_renders(&table_rows[index]));
}

static void t_an_argument_text_has_no_newline_added(ctest_t *test) {
    calendar_answered answered = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_FIND, CALENDAR_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, vb_standard() && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, calendar_view_vb_deliver(&answered, "unknown brand", false) == EVTEST_OK);
    CHECK(test, vb_text_is("unknown brand") && vb_is_error());
    CHECK(test, calendar_view_vb_deliver(&answered, "", false) == EVTEST_OK && vb_text_is("") && vb_is_error());
}

static void t_the_unavailable_text_is_the_same_for_every_tool(ctest_t *test) {
    CHECK(test, vb_standard() && calendar_view_vb_publish() == EVTEST_OK);
    for (uint16_t tool = 0; tool < CALENDAR_TOOLS; tool++) {
        calendar_answered answered = calendar_view_vb_answered(tool, CALENDAR_OUTCOME_BROKEN);
        vb_reply reply = {.is_error = true, .text = "the calendar is not available"};
        CHECK(test, vb_reply_is(&answered, "the calendar is not available", &reply));
    }
}

CTEST_SUITE("calendar_view_table",
            {"every_argument_text_of_the_ask_is_written_as_it_came", t_every_argument_text_of_the_ask_is_written_as_it_came},
            {"an_argument_text_has_no_newline_added", t_an_argument_text_has_no_newline_added},
            {"the_unavailable_text_is_the_same_for_every_tool", t_the_unavailable_text_is_the_same_for_every_tool})
