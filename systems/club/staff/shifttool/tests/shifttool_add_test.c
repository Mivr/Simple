#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_sun_header[] =
    "2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n";

static const char k_fri_header[] =
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n";

static char g_expected[4096];

static const char *joined(const char *first, const char *second, const char *third) {
    strcpy(g_expected, first);
    strcat(g_expected, second);
    strcat(g_expected, third);
    return g_expected;
}

static const char *add(const char *arguments, bool *is_error) {
    return stfx_call("add_shift", arguments, is_error);
}

static const char *removed(const char *arguments, bool *is_error) {
    return stfx_call("remove_shift", arguments, is_error);
}

static void t_an_event_without_series_is_built_by_hand(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, add("{\"date\":\"2026-12-06\",\"position\":\"door\"}", &is_error),
                 joined("Added door 1.\n", k_sun_header, "  door 1 | 18:00-22:00 | OPEN | EUR 60.00 | added\n"));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 1u);
    CHECK_EQ_U64(t, stfx_log_type(mark), SHIFTS_ROW_SET);
    CHECK_EQ_STR(t,
                 add("{\"date\":\"2026-12-06\",\"position\":\"barman\",\"person\":1,\"start_time\":\"17:30\","
                     "\"end_time\":\"22:30\",\"note\":\"keys at the bar\"}",
                     &is_error),
                 joined("Added barman 1.\nNote set.\n", k_sun_header,
                        "  barman 1 | 17:30-22:30 | Alex Example (#1) | EUR 70.00 | note: keys at the bar | added\n"
                        "  door 1 | 18:00-22:00 | OPEN | EUR 60.00 | added\n"));
    CHECK_EQ_STR(t, add("{\"date\":\"2026-12-06\",\"position\":\"door\",\"pay_cents\":3500}", &is_error),
                 joined("Added door 2.\n", k_sun_header,
                        "  barman 1 | 17:30-22:30 | Alex Example (#1) | EUR 70.00 | note: keys at the bar | added\n"
                        "  door 1 | 18:00-22:00 | OPEN | EUR 60.00 | added\n"
                        "  door 2 | 18:00-22:00 | OPEN | EUR 35.00 | added\n"));
}

static void t_an_added_and_a_removed_shift_on_one_event(ctest_t *t) {
    static const uint16_t facts[] = {SHIFTS_ROW_SET, SHIFTS_ROW_DROPPED, SHIFTS_ROW_SET};
    bool is_error = true;
    size_t mark, i;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, add("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\"}", &is_error),
                 joined("Added barman 3.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 3 | 21:00-06:00 | OPEN | EUR 70.00 | added\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK_EQ_STR(t, removed("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\"}", &is_error),
                 joined("Removed barman 3.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK_EQ_STR(t,
                 removed("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"slot\":1}",
                         &is_error),
                 joined("Removed host 1.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 3u);
    for (i = 0; i < 3; i++) CHECK_EQ_U64(t, stfx_log_type(mark + i), facts[i]);
}

static void t_a_shift_with_a_person_is_not_removed(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_scene());
    stfx_call("assign_shift",
              "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":3}", &is_error);
    CHECK_EQ_STR(t,
                 removed("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"slot\":1}",
                         &is_error),
                 "Refused: Kim Sample (#3) is on host 1; unassign it first.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, removed("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\"}", &is_error),
                 "no open host shift on this event; give slot, or use add_shift\n");
    CHECK_EQ_STR(t,
                 removed("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"slot\":4}",
                         &is_error),
                 "Refused: this event has no host 4.\n");
}

static void t_an_event_holds_sixteen_shifts(ctest_t *t) {
    bool is_error = true;
    int i;
    CHECK(t, stfx_scene());
    for (i = 0; i < 12; i++) {
        add("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"door\"}", &is_error);
        CHECK(t, !is_error);
    }
    CHECK_EQ_STR(t, add("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"door\"}", &is_error),
                 "Refused: this event has 16 shifts already.\n");
    CHECK(t, is_error);
}

static void t_add_takes_the_times_of_the_position_in_the_defaults(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK(t, strstr(add("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\","
                        "\"end_time\":\"06:00\"}",
                        &is_error),
                    "  host 2 | 21:30-06:00 | OPEN | EUR 65.00 | added\n") != NULL);
    CHECK(t, strstr(add("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"dj\"}", &is_error),
                    "  dj 1 | 22:00-05:00 | OPEN | EUR 90.00 | added\n") != NULL);
    CHECK(t, !is_error);
}

CTEST_SUITE("shifttool_add", {"an_event_without_series_is_built_by_hand", t_an_event_without_series_is_built_by_hand},
            {"an_added_and_a_removed_shift_on_one_event", t_an_added_and_a_removed_shift_on_one_event},
            {"a_shift_with_a_person_is_not_removed", t_a_shift_with_a_person_is_not_removed},
            {"an_event_holds_sixteen_shifts", t_an_event_holds_sixteen_shifts},
            {"add_takes_the_times_of_the_position_in_the_defaults",
             t_add_takes_the_times_of_the_position_in_the_defaults})
