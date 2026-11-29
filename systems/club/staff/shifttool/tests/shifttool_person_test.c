#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static bool put(const char *tool, const char *arguments) {
    bool is_error = true;
    stfx_call(tool, arguments, &is_error);
    return !is_error;
}

static bool crew(void) {
    return stfx_scene() &&
           put("assign_shift", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",\"person\":1}") &&
           put("assign_shift", "{\"event_id\":\"7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\",\"position\":\"barman\",\"person\":1}") &&
           put("assign_shift", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":2,"
                               "\"note\":\"guest list\"}") &&
           put("add_shift", "{\"event_id\":\"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\",\"position\":\"door\",\"person\":2}");
}

static const char k_alex_lines[] =
    "2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 70.00\n"
    "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | EUR 70.00\n";

static const char k_sam_lines[] =
    "2026-12-04 Fri 21:30-05:00 | host 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 65.00 | "
    "note: guest list | overlaps\n"
    "2026-12-04 Fri 23:00-03:00 | door 1 | Late Lounge | event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 | EUR 60.00 | "
    "overlaps\n";

static char g_expected[4096];

static const char *joined(const char *first, const char *second) {
    strcpy(g_expected, first);
    strcat(g_expected, second);
    return g_expected;
}

static void t_my_shifts_answers_each_caller_with_their_own(ctest_t *t) {
    bool is_error = true;
    CHECK(t, crew());
    stfx_set_caller(STFX_ALEX);
    CHECK_EQ_STR(t, stfx_call("my_shifts", NULL, &is_error),
                 joined("2 upcoming shifts for Alex Example (#1).\n", k_alex_lines));
    CHECK(t, !is_error);
    stfx_set_caller(STFX_SAM);
    CHECK_EQ_STR(t, stfx_call("my_shifts", "{}", &is_error),
                 joined("2 upcoming shifts for Sam Sample (#2).\n", k_sam_lines));
    stfx_set_caller(STFX_KIM);
    CHECK_EQ_STR(t, stfx_call("my_shifts", NULL, &is_error), "0 upcoming shifts for Kim Sample (#3).\n");
    CHECK(t, !is_error);
}

static void t_my_shifts_needs_a_person(ctest_t *t) {
    bool is_error = false;
    CHECK(t, crew());
    stfx_set_caller(0);
    CHECK_EQ_STR(t, stfx_call("my_shifts", NULL, &is_error), "you are not signed in as a person\n");
    CHECK(t, is_error);
}

static void t_past_shifts_are_not_upcoming(ctest_t *t) {
    bool is_error = true;
    CHECK(t, crew());
    stfx_set_now(stfx_local("2026-12-05", 6, 0));
    stfx_set_caller(STFX_ALEX);
    CHECK_EQ_STR(t, stfx_call("my_shifts", NULL, &is_error),
                 "1 upcoming shift for Alex Example (#1).\n"
                 "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                 "EUR 70.00\n");
}

static void t_list_shifts_by_person_alone_by_night_and_by_range(ctest_t *t) {
    bool is_error = true;
    CHECK(t, crew());
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"person\":\"sam@example.com\"}", &is_error),
                 joined("2 upcoming shifts of Sam Sample (#2).\n", k_sam_lines));
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"person\":2,\"date\":\"2026-12-04\"}", &is_error),
                 joined("2 shifts of Sam Sample (#2) on 2026-12-04.\n", k_sam_lines));
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"person\":2,\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-11\"}",
                              &is_error),
                 "0 shifts of Sam Sample (#2) from 2026-12-05 to 2026-12-11.\n");
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"person\":1,\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-11\"}",
                              &is_error),
                 "1 shift of Alex Example (#1) from 2026-12-05 to 2026-12-11.\n"
                 "2026-12-11 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                 "EUR 70.00\n");
    CHECK(t, !is_error);
}

static void t_shifts_on_events_gone_from_the_calendar_come_last(ctest_t *t) {
    bool is_error = true;
    CHECK(t, crew());
    CHECK(t, stfx_drop_event(STFX_FRI2));
    stfx_set_caller(STFX_ALEX);
    CHECK_EQ_STR(t, stfx_call("my_shifts", NULL, &is_error),
                 "1 upcoming shift for Alex Example (#1).\n"
                 "2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | "
                 "EUR 70.00\n"
                 "1 more on events no longer in the calendar:\n"
                 "(no date) | barman 1 | (removed from the calendar) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                 "EUR 70.00\n");
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"person\":1,\"offset\":1}", &is_error),
                 "1 upcoming shift of Alex Example (#1).\n"
                 "1 more on events no longer in the calendar:\n"
                 "(no date) | barman 1 | (removed from the calendar) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | "
                 "EUR 70.00\n");
    CHECK(t, !is_error);
}

CTEST_SUITE("shifttool_person",
            {"my_shifts_answers_each_caller_with_their_own", t_my_shifts_answers_each_caller_with_their_own},
            {"my_shifts_needs_a_person", t_my_shifts_needs_a_person},
            {"past_shifts_are_not_upcoming", t_past_shifts_are_not_upcoming},
            {"list_shifts_by_person_alone_by_night_and_by_range", t_list_shifts_by_person_alone_by_night_and_by_range},
            {"shifts_on_events_gone_from_the_calendar_come_last", t_shifts_on_events_gone_from_the_calendar_come_last})
