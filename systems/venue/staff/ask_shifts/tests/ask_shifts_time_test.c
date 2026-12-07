#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

static const char spring[] = "a1000000-0000-4000-8000-000000000001";
static const char autumn[] = "a1000000-0000-4000-8000-000000000002";
static const char long_weekend[] = "a1000000-0000-4000-8000-000000000003";
static const char autumn_noon[] = "a1000000-0000-4000-8000-000000000004";

static bool with_event(const char *uuid, const char *date, int32_t minute, int32_t minutes_long) {
    bench_event_spec spec = {uuid, date, minute, minutes_long, "Time Night", NULL};
    return ask_shifts_bench_scene() && ask_shifts_bench_event(&spec) && bench_commit();
}

typedef struct offsets_t {
    int16_t start;
    int16_t end;
} offsets_t;

static staff_put_shift timed(uint16_t tool, const char *event, uint8_t position, offsets_t offsets) {
    staff_put_shift put = ask_shifts_bench_put(tool, event, position, tool == STAFF_TOOL_ADD_SHIFT ? 0u : 1u);
    put.fix = STAFF_FIX_TIMES;
    put.start_offset = offsets.start;
    put.end_offset = offsets.end;
    return put;
}

static void t_an_evening_time_is_on_the_night_and_a_morning_time_the_day_after(ctest_t *test) {
    const char *fri = bench_uuid_of(BENCH_FRI);
    staff_put_shift put = timed(STAFF_TOOL_ASSIGN_SHIFT, fri, BENCH_BARMAN, (offsets_t){-120, 390});
    put.person = BENCH_ALEX;
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_put_is(STAFF_TOOL_ASSIGN_SHIFT,
                             "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                             "\"person\":1,\"start_time\":\"20:00\",\"end_time\":\"11:30\"}",
                             &put, NULL));
    put = timed(STAFF_TOOL_ASSIGN_SHIFT, fri, BENCH_BARMAN, (offsets_t){180, 60});
    put.person = BENCH_SAM;
    CHECK(test, bench_put_is(STAFF_TOOL_ASSIGN_SHIFT,
                             "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                             "\"person\":2,\"start_time\":\"01:00\"}",
                             &put, NULL));
}

static void t_the_spring_change_keeps_wall_clock_times(ctest_t *test) {
    staff_put_shift put = timed(STAFF_TOOL_ADD_SHIFT, spring, BENCH_BARMAN, (offsets_t){-60, 0});
    CHECK(test, with_event(spring, "2027-03-27", 1320, 420));
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT,
                             "{\"date\":\"2027-03-27\",\"position\":\"barman\",\"start_time\":\"21:00\","
                             "\"end_time\":\"06:00\"}",
                             &put, NULL));
}

static void t_the_autumn_change_takes_the_first_of_a_repeated_hour(ctest_t *test) {
    staff_put_shift put = timed(STAFF_TOOL_ADD_SHIFT, autumn, BENCH_DOOR, (offsets_t){330, 0});
    CHECK(test, with_event(autumn, "2027-10-30", 1320, 540));
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT,
                             "{\"date\":\"2027-10-30\",\"position\":\"door\",\"start_time\":\"03:30\","
                             "\"end_time\":\"06:00\"}",
                             &put, NULL));
}

static void t_a_time_more_than_a_day_from_the_event_is_an_argument_error(ctest_t *test) {
    staff_put_shift put = timed(STAFF_TOOL_ADD_SHIFT, long_weekend, BENCH_DJ, (offsets_t){1380, 0});
    CHECK(test, with_event(long_weekend, "2026-12-20", 720, 4320));
    CHECK(test, bench_refused(STAFF_TOOL_ADD_SHIFT,
                              "{\"date\":\"2026-12-20\",\"position\":\"dj\",\"end_time\":\"12:00\"}",
                              "end_time must lie within a day of the event\n"));
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-20\",\"position\":\"dj\",\"start_time\":\"11:00\"}",
                             &put, NULL));
}

static void t_a_start_time_past_a_day_from_the_start_is_refused(ctest_t *test) {
    staff_put_shift put = timed(STAFF_TOOL_ADD_SHIFT, autumn_noon, BENCH_DJ, (offsets_t){1440, 0});
    CHECK(test, with_event(autumn_noon, "2027-10-30", 720, 60));
    CHECK(test, bench_refused(STAFF_TOOL_ADD_SHIFT,
                              "{\"date\":\"2027-10-30\",\"position\":\"dj\",\"start_time\":\"11:30\"}",
                              "start_time must lie within a day of the event\n"));
    CHECK(test, bench_refused(STAFF_TOOL_ASSIGN_SHIFT,
                              "{\"date\":\"2027-10-30\",\"position\":\"dj\",\"slot\":1,\"person\":1,"
                              "\"start_time\":\"11:01\"}",
                              "start_time must lie within a day of the event\n"));
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2027-10-30\",\"position\":\"dj\",\"start_time\":\"11:00\"}",
                             &put, NULL));
}

static void t_add_takes_the_times_of_the_position_in_the_defaults(ctest_t *test) {
    staff_put_shift put = timed(STAFF_TOOL_ADD_SHIFT, bench_uuid_of(BENCH_FRI), BENCH_HOST, (offsets_t){-30, 60});
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT,
                             "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\","
                             "\"end_time\":\"06:00\"}",
                             &put, NULL));
    put = ask_shifts_bench_put(STAFF_TOOL_ADD_SHIFT, bench_uuid_of(BENCH_FRI), BENCH_DJ, 0);
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT,
                             "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"dj\"}", &put, NULL));
}

CTEST_SUITE("ask_shifts_time",
            {"an_evening_time_is_on_the_night_and_a_morning_time_the_day_after",
             t_an_evening_time_is_on_the_night_and_a_morning_time_the_day_after},
            {"the_spring_change_keeps_wall_clock_times", t_the_spring_change_keeps_wall_clock_times},
            {"the_autumn_change_takes_the_first_of_a_repeated_hour",
             t_the_autumn_change_takes_the_first_of_a_repeated_hour},
            {"a_time_more_than_a_day_from_the_event_is_an_argument_error",
             t_a_time_more_than_a_day_from_the_event_is_an_argument_error},
            {"a_start_time_past_a_day_from_the_start_is_refused", t_a_start_time_past_a_day_from_the_start_is_refused},
            {"add_takes_the_times_of_the_position_in_the_defaults",
             t_add_takes_the_times_of_the_position_in_the_defaults})
