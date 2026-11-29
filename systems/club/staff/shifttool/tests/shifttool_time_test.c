#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_spring[] = "a1000000-0000-4000-8000-000000000001";
static const char k_autumn[] = "a1000000-0000-4000-8000-000000000002";
static const char k_long[] = "a1000000-0000-4000-8000-000000000003";

static bool last_row(shifts_row_t *row) {
    shifts_row_set_t set;
    size_t at = stfx_log_len();
    if (at == 0 || stfx_log_type(at - 1u) != SHIFTS_ROW_SET || !stfx_log_get(at - 1u, &set, sizeof set)) return false;
    *row = set.row;
    return true;
}

static void check_offsets(ctest_t *t, int16_t start, int16_t end) {
    shifts_row_t row;
    memset(&row, 0, sizeof row);
    CHECK(t, last_row(&row));
    CHECK_EQ_I64(t, row.start_offset, start);
    CHECK_EQ_I64(t, row.end_offset, end);
    CHECK_EQ_U64(t, row.flags & SHIFTS_ROW_TIMES_FIXED, SHIFTS_ROW_TIMES_FIXED);
}

static void t_an_evening_time_is_on_the_night_and_a_morning_time_the_day_after(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK(t, strstr(stfx_call("assign_shift",
                              "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                              "\"person\":1,\"start_time\":\"20:00\",\"end_time\":\"11:30\"}",
                              &is_error),
                    "  barman 1 | 20:00-11:30 | Alex Example (#1) | EUR 70.00\n") != NULL);
    CHECK(t, !is_error);
    check_offsets(t, -120, 390);
    CHECK(t, strstr(stfx_call("assign_shift",
                              "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                              "\"person\":2,\"start_time\":\"01:00\"}",
                              &is_error),
                    "  barman 2 | 01:00-06:00 | Sam Sample (#2) | EUR 70.00\n") != NULL);
    check_offsets(t, 180, 60);
}

static void t_the_spring_change_keeps_wall_clock_times(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK(t, stfx_event(k_spring, "2027-03-27", 22, 0, 420, "Spring Forward", NULL));
    CHECK_EQ_STR(t,
                 stfx_call("add_shift",
                           "{\"date\":\"2027-03-27\",\"position\":\"barman\",\"start_time\":\"21:00\",\"end_time\":\"06:00\"}",
                           &is_error),
                 "Added barman 1.\n"
                 "2027-03-27 Sat 22:00-06:00 | Spring Forward | series none | event a1000000-0000-4000-8000-000000000001\n"
                 "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00 | added\n");
    CHECK(t, !is_error);
    check_offsets(t, -60, 0);
}

static void t_the_autumn_change_takes_the_first_of_a_repeated_hour(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK(t, stfx_event(k_autumn, "2027-10-30", 22, 0, 540, "Fall Back", NULL));
    CHECK_EQ_STR(t,
                 stfx_call("add_shift",
                           "{\"date\":\"2027-10-30\",\"position\":\"door\",\"start_time\":\"03:30\",\"end_time\":\"06:00\"}",
                           &is_error),
                 "Added door 1.\n"
                 "2027-10-30 Sat 22:00-06:00 | Fall Back | series none | event a1000000-0000-4000-8000-000000000002\n"
                 "  door 1 | 03:30-06:00 | OPEN | EUR 60.00 | added\n");
    check_offsets(t, 330, 0);
}

static void t_a_time_more_than_a_day_from_the_event_is_an_argument_error(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, stfx_scene());
    CHECK(t, stfx_event(k_long, "2026-12-20", 12, 0, 4320, "Long Weekend", NULL));
    mark = stfx_log_len();
    CHECK_EQ_STR(t, stfx_call("add_shift", "{\"date\":\"2026-12-20\",\"position\":\"dj\",\"end_time\":\"12:00\"}", &is_error),
                 "end_time must lie within a day of the event\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
    CHECK(t, strstr(stfx_call("add_shift", "{\"date\":\"2026-12-20\",\"position\":\"dj\",\"start_time\":\"11:00\"}",
                              &is_error),
                    "  dj 1 | 11:00-12:00 | OPEN | EUR 90.00 | added\n") != NULL);
    check_offsets(t, 1380, 0);
}

CTEST_SUITE("shifttool_time",
            {"an_evening_time_is_on_the_night_and_a_morning_time_the_day_after",
             t_an_evening_time_is_on_the_night_and_a_morning_time_the_day_after},
            {"the_spring_change_keeps_wall_clock_times", t_the_spring_change_keeps_wall_clock_times},
            {"the_autumn_change_takes_the_first_of_a_repeated_hour",
             t_the_autumn_change_takes_the_first_of_a_repeated_hour},
            {"a_time_more_than_a_day_from_the_event_is_an_argument_error",
             t_a_time_more_than_a_day_from_the_event_is_an_argument_error})
