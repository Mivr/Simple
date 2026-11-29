#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_velvet_block[] =
    "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 3 lines, 4 shifts | since 2026-12-01\n"
    "  barman x2 | start -60 | end +60 | EUR 70.00\n"
    "  host x1 | start -30 | end +0 | EUR 65.00\n"
    "  security x1 | start -15 | end +0 | no pay\n";

static const char k_quiet_set[] =
    "{\"series_id\":\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\",\"shifts\":[{\"position\":\"barman\",\"start_offset_min\":"
    "-60,\"end_offset_min\":60},{\"position\":\"Security\",\"count\":2,\"start_offset_min\":-15}]}";

static const char k_quiet_block[] =
    "Quiet Sundays | series 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f | 2 lines, 3 shifts | since 2026-12-01\n"
    "  barman x1 | start -60 | end +60 | EUR 70.00\n"
    "  security x2 | start -15 | end +0 | no pay\n";

static char g_expected[4096];

static const char *joined(const char *first, const char *second, const char *third) {
    strcpy(g_expected, first);
    strcat(g_expected, second);
    strcat(g_expected, third);
    return g_expected;
}

static void check_log(ctest_t *t, size_t from, const uint16_t *types, size_t n) {
    size_t i;
    CHECK_EQ_U64(t, stfx_log_len() - from, n);
    for (i = 0; i < n; i++) CHECK_EQ_U64(t, stfx_log_type(from + i), types[i]);
}

static void t_a_set_is_staged_then_committed_and_listed(ctest_t *t) {
    static const uint16_t facts[] = {SHIFTS_DEFAULTS_STAGED, SHIFTS_DEFAULTS_SET};
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, stfx_call("set_default_shifts", k_quiet_set, &is_error),
                 joined("Set the default shifts of Quiet Sundays (series 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f).\n",
                        k_quiet_block, "0 planned events of this series follow it.\n"));
    CHECK(t, !is_error);
    check_log(t, mark, facts, 2);
    CHECK_EQ_STR(t, stfx_call("list_default_shifts", NULL, &is_error),
                 joined("2 series with default shifts.\n", k_quiet_block, k_velvet_block));
    CHECK(t, !is_error);
}

static const char k_ten_lines[] =
    "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"shifts\":[{\"position\":\"barman\"},{\"position\":"
    "\"host\"},{\"position\":\"security\"},{\"position\":\"door\"},{\"position\":\"dj\"},{\"position\":\"barman\"},"
    "{\"position\":\"host\"},{\"position\":\"security\"},{\"position\":\"door\"},{\"position\":\"dj\",\"count\":3,"
    "\"end_offset_min\":-30}]}";

static void t_ten_lines_take_two_stages_and_one_commit(ctest_t *t) {
    static const uint16_t facts[] = {SHIFTS_DEFAULTS_STAGED, SHIFTS_DEFAULTS_STAGED, SHIFTS_DEFAULTS_SET};
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, stfx_call("set_default_shifts", k_ten_lines, &is_error),
                 "Set the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                 "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 10 lines, 12 shifts | since 2026-12-01\n"
                 "  barman x1 | start +0 | end +0 | EUR 70.00\n"
                 "  host x1 | start +0 | end +0 | EUR 65.00\n"
                 "  security x1 | start +0 | end +0 | no pay\n"
                 "  door x1 | start +0 | end +0 | EUR 60.00\n"
                 "  dj x1 | start +0 | end +0 | EUR 90.00\n"
                 "  barman x1 | start +0 | end +0 | EUR 70.00\n"
                 "  host x1 | start +0 | end +0 | EUR 65.00\n"
                 "  security x1 | start +0 | end +0 | no pay\n"
                 "  door x1 | start +0 | end +0 | EUR 60.00\n"
                 "  dj x3 | start +0 | end -30 | EUR 90.00\n"
                 "2 planned events of this series follow it.\n");
    CHECK(t, !is_error);
    check_log(t, mark, facts, 3);
}

static void t_the_same_set_again_is_unchanged_and_writes_nothing(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t,
                 stfx_call("set_default_shifts",
                           "{\"date\":\"2026-12-11\",\"shifts\":[{\"position\":\"barman\",\"count\":2,"
                           "\"start_offset_min\":-60,\"end_offset_min\":60},{\"position\":\"host\",\"start_offset_min\":"
                           "-30},{\"position\":\"security\",\"start_offset_min\":-15}]}",
                           &is_error),
                 joined("Unchanged: the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) "
                        "are already these.\n",
                        k_velvet_block, "2 planned events of this series follow it.\n"));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_an_empty_list_clears_and_clearing_again_is_unchanged(ctest_t *t) {
    static const uint16_t facts[] = {SHIFTS_DEFAULTS_SET};
    static const char args[] = "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[]}";
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, stfx_call("set_default_shifts", args, &is_error),
                 "Cleared the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                 "2 planned events of this series follow it.\n");
    CHECK(t, !is_error);
    check_log(t, mark, facts, 1);
    CHECK_EQ_STR(t, stfx_call("set_default_shifts", args, &is_error),
                 "Unchanged: Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) has no default shifts.\n"
                 "2 planned events of this series follow it.\n");
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}", &is_error),
                 "1 event, 0 shifts, 0 open.\n"
                 "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights "
                 "(9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                 "  no shifts\n");
}

static const char k_smaller_set[] =
    "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"barman\",\"start_offset_min\":"
    "-60,\"end_offset_min\":60},{\"position\":\"security\",\"count\":2,\"start_offset_min\":-15}]}";

static void t_a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    stfx_call("assign_shift", "{\"date\":\"2026-12-11\",\"position\":\"barman\",\"slot\":2,\"person\":2}", &is_error);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, stfx_call("set_default_shifts", k_smaller_set, &is_error),
                 "Set the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                 "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 2 lines, 3 shifts | since 2026-12-01\n"
                 "  barman x1 | start -60 | end +60 | EUR 70.00\n"
                 "  security x2 | start -15 | end +0 | no pay\n"
                 "2 planned events of this series follow it.\n"
                 "Kept outside the set:\n"
                 "  2026-12-11 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | barman 2 | Sam Sample (#2)\n");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"date\":\"2026-12-11\"}", &is_error),
                 "1 event on 2026-12-11, 4 shifts, 3 open.\n"
                 "2026-12-11 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights "
                 "(9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\n"
                 "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                 "  barman 2 | 21:00-06:00 | Sam Sample (#2) | EUR 70.00 | kept\n"
                 "  security 1 | 21:45-05:00 | OPEN | no pay\n"
                 "  security 2 | 21:45-05:00 | OPEN | no pay\n");
}

static void t_defaults_are_listed_by_series_event_or_date(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, stfx_call("list_default_shifts", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}", &is_error),
                 joined("1 series with default shifts.\n", k_velvet_block, ""));
    CHECK_EQ_STR(t, stfx_call("list_default_shifts", "{\"date\":\"2026-12-11\"}", &is_error), g_expected);
    CHECK_EQ_STR(t, stfx_call("list_default_shifts", "{\"series_id\":\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\"}", &is_error),
                 "0 series with default shifts: Quiet Sundays (series 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f) has none.\n");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, stfx_call("list_default_shifts", "{\"date\":\"2026-12-06\"}", &is_error), "the event has no series\n");
    CHECK(t, is_error);
}

static void t_a_series_the_calendar_does_not_know_is_refused(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t,
                 stfx_call("set_default_shifts",
                           "{\"series_id\":\"00000000-0000-4000-8000-000000000001\",\"shifts\":[{\"position\":\"dj\"}]}",
                           &is_error),
                 "Refused: the series is not in the calendar.\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_log_type(stfx_log_len() - 1u), SHIFTS_REJECTED);
    CHECK(t, stfx_log_len() > mark);
}

CTEST_SUITE("shifttool_defaults",
            {"a_set_is_staged_then_committed_and_listed", t_a_set_is_staged_then_committed_and_listed},
            {"ten_lines_take_two_stages_and_one_commit", t_ten_lines_take_two_stages_and_one_commit},
            {"the_same_set_again_is_unchanged_and_writes_nothing", t_the_same_set_again_is_unchanged_and_writes_nothing},
            {"an_empty_list_clears_and_clearing_again_is_unchanged",
             t_an_empty_list_clears_and_clearing_again_is_unchanged},
            {"a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed",
             t_a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed},
            {"defaults_are_listed_by_series_event_or_date", t_defaults_are_listed_by_series_event_or_date},
            {"a_series_the_calendar_does_not_know_is_refused", t_a_series_the_calendar_does_not_know_is_refused})
