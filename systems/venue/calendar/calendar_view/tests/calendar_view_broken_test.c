#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

static const char unavailable[] = "the calendar is not available";

static vb_direct_run run;

static bool broken_is(const calendar_answered *answered, const char *tail) {
    vb_reply reply = {.is_error = true, .text = unavailable};
    return vb_stored_reply_is(answered, tail, &reply);
}

static bool seeded(void) {
    return vb_standard() && vb_series(1, "Monthly Example") && vb_published(1, 1796414400, 1796443200, "Example Night") &&
           calendar_view_vb_publish() == EVTEST_OK;
}

static void t_an_unknown_outcome_is_broken(ctest_t *test) {
    CHECK(test, seeded());
    for (uint32_t outcome = 0; outcome <= UINT8_MAX; outcome++) {
        calendar_answered answered = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_UPCOMING, (uint8_t)outcome);
        answered.limit = 5;
        if (outcome >= CALENDAR_OUTCOME_UPCOMING && outcome <= CALENDAR_OUTCOME_FOUND_RANGE) continue;
        CHECK(test, broken_is(&answered, ""));
    }
}

static void t_an_unknown_tool_is_broken(ctest_t *test) {
    calendar_answered limit = calendar_view_vb_answered(CALL_TOOL_MAX, CALENDAR_OUTCOME_UPCOMING);
    CHECK(test, seeded());
    for (uint16_t tool = CALENDAR_TOOLS; tool < CALENDAR_TOOLS + 3u; tool++) {
        calendar_answered answered = calendar_view_vb_answered(tool, CALENDAR_OUTCOME_SERIES);
        CHECK(test, broken_is(&answered, ""));
        answered.outcome = CALENDAR_OUTCOME_BAD_ARGUMENTS;
        CHECK(test, broken_is(&answered, "limit must be an integer from 1 to 50"));
    }
    limit.limit = 5;
    CHECK(test, broken_is(&limit, ""));
}

static bool outcome_of_another_tool_is_broken(uint16_t tool, uint8_t outcome) {
    static const uint16_t tools[] = {0, CALENDAR_VIEW_TOOL_UPCOMING, CALENDAR_VIEW_TOOL_FIND, CALENDAR_VIEW_TOOL_SERIES, 0, 0,
                                     CALENDAR_VIEW_TOOL_FIND};
    calendar_answered answered = vb_find("2026-12-04", "2026-12-05");
    if (tools[outcome] == tool) return true;
    answered.call.ticket.tool = tool;
    answered.outcome = outcome;
    answered.limit = 5;
    if (outcome == CALENDAR_OUTCOME_FOUND) answered.last_night = answered.first_night;
    return broken_is(&answered, "");
}

static void t_an_outcome_the_tool_cannot_give_is_broken(ctest_t *test) {
    static const uint8_t outcomes[] = {CALENDAR_OUTCOME_UPCOMING, CALENDAR_OUTCOME_FOUND, CALENDAR_OUTCOME_SERIES,
                                       CALENDAR_OUTCOME_FOUND_RANGE};
    CHECK(test, seeded());
    for (uint16_t tool = 0; tool < CALENDAR_TOOLS; tool++) {
        for (size_t index = 0; index < sizeof outcomes; index++) CHECK(test, outcome_of_another_tool_is_broken(tool, outcomes[index]));
    }
}

static bool upcoming_limit_is_broken(uint32_t limit) {
    calendar_answered answered = vb_upcoming((uint8_t)limit, 0);
    return broken_is(&answered, "");
}

static void t_an_upcoming_limit_out_of_its_range_is_broken(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, upcoming_limit_is_broken(0));
    for (uint32_t limit = CALENDAR_VIEW_LIMIT_MAX + 1u; limit <= UINT8_MAX; limit++) CHECK(test, upcoming_limit_is_broken(limit));
}

static void t_nights_the_ask_cannot_give_are_broken(ctest_t *test) {
    calendar_answered date = vb_date("2026-12-04");
    calendar_answered backwards = vb_find("2026-12-05", "2026-12-04");
    calendar_answered wide = vb_find("2026-12-01", "2027-02-01");
    CHECK(test, seeded());
    date.last_night = date.first_night + 1;
    CHECK(test, broken_is(&date, ""));
    CHECK(test, broken_is(&backwards, ""));
    CHECK(test, broken_is(&wide, ""));
}

static void t_sixty_two_nights_are_shown_and_sixty_three_are_not(ctest_t *test) {
    calendar_answered edge = vb_find("2026-12-01", "2027-01-31");
    calendar_answered over = vb_find("2026-12-01", "2027-02-01");
    CHECK(test, seeded());
    CHECK(test, vb_shows(&edge) && !vb_is_error() && vb_has("2026-12-01 to 2027-01-31 (local time)."));
    CHECK(test, broken_is(&over, ""));
}

static void t_a_broken_answer_says_its_own_text_whatever_it_carries(ctest_t *test) {
    calendar_answered answered = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_FIND, CALENDAR_OUTCOME_BROKEN);
    CHECK(test, seeded());
    CHECK(test, broken_is(&answered, "something else"));
    CHECK(test, broken_is(&answered, ""));
}

static bool direct_is_broken(const calendar_answered *answered, const char *tail, uint32_t tail_bytes) {
    core_str_t text;
    bool is_error = false;
    calendar_view_vb_direct(answered, tail, tail_bytes, &run);
    return calendar_view_vb_direct_text(&run, &text, &is_error) && is_error && text.len == strlen(unavailable) &&
           memcmp(text.ptr, unavailable, text.len) == 0;
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    calendar_answered answered = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_SERIES, CALENDAR_OUTCOME_SERIES);
    CHECK(test, seeded());
    answered.text_bytes = 3;
    memset(&run, 0, sizeof run);
    CHECK(test, direct_is_broken(&answered, "", 0));
    answered.outcome = CALENDAR_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = 1;
    CHECK(test, direct_is_broken(&answered, "abc", 3));
    answered.text_bytes = 0;
    CHECK(test, direct_is_broken(&answered, "abc", 3));
}

static calendar_answered answered_for(uint16_t tool) {
    calendar_answered answered = calendar_view_vb_answered(tool, CALENDAR_OUTCOME_SERIES);
    if (tool == CALENDAR_VIEW_TOOL_UPCOMING) answered = vb_upcoming(3, 0);
    if (tool == CALENDAR_VIEW_TOOL_FIND) answered = vb_date("2026-12-04");
    return answered;
}

static void t_a_context_without_calendar_or_call_is_unavailable_for_every_tool(ctest_t *test) {
    CHECK(test, seeded());
    for (uint16_t tool = 0; tool < CALENDAR_TOOLS; tool++) {
        calendar_answered answered = answered_for(tool);
        memset(&run, 0, sizeof run);
        CHECK(test, !direct_is_broken(&answered, "", 0));
        memset(&run, 0, sizeof run);
        run.without_state = true;
        CHECK(test, direct_is_broken(&answered, "", 0));
    }
}

static void t_a_missing_or_short_scratch_is_unavailable_for_every_tool(ctest_t *test) {
    CHECK(test, seeded());
    for (uint16_t tool = 0; tool < CALENDAR_TOOLS; tool++) {
        calendar_answered answered = answered_for(tool);
        memset(&run, 0, sizeof run);
        run.without_scratch = true;
        CHECK(test, direct_is_broken(&answered, "", 0));
        memset(&run, 0, sizeof run);
        run.scratch_bytes = VB_SCRATCH_BYTES - 1u;
        CHECK(test, direct_is_broken(&answered, "", 0));
    }
}

CTEST_SUITE("calendar_view_broken",
            {"an_unknown_outcome_is_broken", t_an_unknown_outcome_is_broken},
            {"an_unknown_tool_is_broken", t_an_unknown_tool_is_broken},
            {"an_outcome_the_tool_cannot_give_is_broken", t_an_outcome_the_tool_cannot_give_is_broken},
            {"an_upcoming_limit_out_of_its_range_is_broken", t_an_upcoming_limit_out_of_its_range_is_broken},
            {"nights_the_ask_cannot_give_are_broken", t_nights_the_ask_cannot_give_are_broken},
            {"sixty_two_nights_are_shown_and_sixty_three_are_not", t_sixty_two_nights_are_shown_and_sixty_three_are_not},
            {"a_broken_answer_says_its_own_text_whatever_it_carries", t_a_broken_answer_says_its_own_text_whatever_it_carries},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_context_without_calendar_or_call_is_unavailable_for_every_tool",
             t_a_context_without_calendar_or_call_is_unavailable_for_every_tool},
            {"a_missing_or_short_scratch_is_unavailable_for_every_tool", t_a_missing_or_short_scratch_is_unavailable_for_every_tool})
