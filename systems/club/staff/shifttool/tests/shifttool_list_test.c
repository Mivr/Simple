#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_fri_open[] =
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
    "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
    "  security 1 | 21:45-05:00 | OPEN | no pay\n";

static const char k_lounge_empty[] =
    "2026-12-04 Fri 23:00-03:00 | Late Lounge | series none | event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\n"
    "  no shifts\n";

static const char k_sunday_empty[] =
    "2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n"
    "  no shifts\n";

static char g_expected[8192];

static const char *joined(const char *first, const char *second, const char *third, const char *fourth) {
    strcpy(g_expected, first);
    strcat(g_expected, second);
    strcat(g_expected, third);
    strcat(g_expected, fourth);
    return g_expected;
}

static const char *list(const char *arguments, bool *is_error) {
    return stfx_call("list_shifts", arguments, is_error);
}

static void t_no_arguments_plan_tonight_and_the_next_six_nights(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, list(NULL, &is_error),
                 joined("3 events from 2026-12-01 to 2026-12-07, 4 shifts, 4 open.\n", k_fri_open, k_lounge_empty,
                        k_sunday_empty));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, list("{}", &is_error), g_expected);
}

static void t_a_range_plans_its_nights_with_open_slots(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, list("{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-11\"}", &is_error),
                 joined("2 events from 2026-12-05 to 2026-12-11, 4 shifts, 4 open.\n", k_sunday_empty,
                        "2026-12-11 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights "
                        "(9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\n",
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(t, !is_error);
}

static void t_a_date_lists_every_event_of_that_night(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, list("{\"date\":\"2026-12-04\"}", &is_error),
                 joined("2 events on 2026-12-04, 4 shifts, 4 open.\n", k_fri_open, k_lounge_empty, ""));
    CHECK(t, !is_error);
}

static void t_an_event_id_lists_that_event_only(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, list("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}", &is_error),
                 joined("1 event, 4 shifts, 4 open.\n", k_fri_open, "", ""));
    CHECK(t, !is_error);
}

static void t_a_night_without_events_is_an_empty_list(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, list("{\"date\":\"2026-12-02\"}", &is_error), "0 events on 2026-12-02, 0 shifts, 0 open.\n");
    CHECK(t, !is_error);
}

CTEST_SUITE("shifttool_list", {"no_arguments_plan_tonight_and_the_next_six_nights",
                               t_no_arguments_plan_tonight_and_the_next_six_nights},
            {"a_range_plans_its_nights_with_open_slots", t_a_range_plans_its_nights_with_open_slots},
            {"a_date_lists_every_event_of_that_night", t_a_date_lists_every_event_of_that_night},
            {"an_event_id_lists_that_event_only", t_an_event_id_lists_that_event_only},
            {"a_night_without_events_is_an_empty_list", t_a_night_without_events_is_an_empty_list})
