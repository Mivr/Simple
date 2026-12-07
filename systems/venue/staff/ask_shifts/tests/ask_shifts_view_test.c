#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

static int32_t day_of(const char *date) {
    int32_t day = 0;
    (void)eutime_day_from_text(core_str_from_cstr(date), &day);
    return day;
}

static staff_answered_shifts nights(uint8_t target, const char *from, const char *until, uint32_t person) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.target = target;
    answered.from_night = day_of(from);
    answered.to_night = day_of(until);
    answered.person = person;
    return answered;
}

static void t_list_shifts_names_its_target_and_its_offset(ctest_t *test) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{}", &answered));
    answered.offset = UINT32_MAX;
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"offset\":99999999999}", &answered));
    answered = nights(STAFF_TARGET_NIGHT, "2026-12-04", "2026-12-04", 0);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"date\":\"2026-12-04\"}", &answered));
    answered = nights(STAFF_TARGET_RANGE, "2026-12-05", "2026-12-11", 0);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-11\"}", &answered));
    answered = nights(STAFF_TARGET_RANGE, "2026-12-01", "2026-12-31", 0);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-31\"}", &answered));
    memset(&answered, 0, sizeof answered);
    answered.target = STAFF_TARGET_EVENT;
    answered.offset = 3;
    CHECK(test, bench_uuid(bench_uuid_of(BENCH_FRI), answered.event));
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"offset\":3}",
                           &answered));
}

static void t_list_shifts_by_person_alone_by_night_and_by_range(ctest_t *test) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.person = BENCH_SAM;
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"person\":\"sam@example.com\"}", &answered));
    answered = nights(STAFF_TARGET_NIGHT, "2026-12-04", "2026-12-04", BENCH_SAM);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"person\":2,\"date\":\"2026-12-04\"}", &answered));
    answered = nights(STAFF_TARGET_RANGE, "2026-12-05", "2026-12-11", BENCH_ALEX);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"person\":1,\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-11\"}",
                           &answered));
    memset(&answered, 0, sizeof answered);
    answered.person = 99;
    answered.offset = 1;
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_SHIFTS, "{\"person\":99,\"offset\":1}", &answered));
}

static void t_my_shifts_answers_each_caller_with_their_own(ctest_t *test) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.person = BENCH_PERSON;
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_MY_SHIFTS, "{}", &answered));
    answered.offset = 2;
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_MY_SHIFTS, "{\"offset\":2}", &answered));
}

static void t_my_shifts_needs_a_person(ctest_t *test) {
    static const char text[] = "you are not signed in as a person";
    call_request call = ask_shifts_bench_call(STAFF_TOOL_MY_SHIFTS, 2);
    staff_answered_shifts answered;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint16_t kind = 0;
    call.ticket.person = 0;
    call.ticket.caller = CALL_CALLER_LOGGED;
    CHECK(test, ask_shifts_bench_scene());
    CHECK_EQ_I64(test, ask_shifts_bench_send(&call, "{}", 2, false), EVTEST_OK);
    CHECK_EQ_U64(test, ask_shifts_bench_outputs(), 1);
    CHECK(test, ask_shifts_bench_output(0, &kind, &payload, &bytes));
    CHECK_EQ_U64(test, kind, STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_U64(test, bytes, STAFF_ANSWERED_SHIFTS_BYTES + sizeof text - 1u);
    memcpy(&answered, payload, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, memcmp(payload + sizeof answered, text, sizeof text - 1u) == 0);
}

static staff_answered_shifts one_series(bench_name series, bench_name event) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.target = STAFF_TARGET_EVENT;
    (void)bench_uuid(bench_uuid_of(series), answered.series);
    if (event != BENCH_NAMES) (void)bench_uuid(bench_uuid_of(event), answered.event);
    return answered;
}

static void t_defaults_are_listed_by_series_event_or_date(ctest_t *test) {
    staff_answered_shifts answered = one_series(BENCH_VELVET, BENCH_FRI);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}",
                           &answered));
    answered = one_series(BENCH_VELVET, BENCH_FRI2);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"date\":\"2026-12-11\"}", &answered));
    answered = one_series(BENCH_QUIET, BENCH_NAMES);
    answered.offset = 4;
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_DEFAULT_SHIFTS,
                           "{\"series_id\":\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\",\"offset\":4}", &answered));
    CHECK(test, bench_refused(STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"date\":\"2026-12-06\"}", "the event has no series\n"));
    memset(&answered, 0, sizeof answered);
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{}", &answered));
    answered.offset = 7;
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"offset\":7}", &answered));
}

static void t_positions_are_listed_by_id(ctest_t *test) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_POSITIONS, "{}", &answered));
    CHECK(test, ask_shifts_bench_open() && bench_commit());
    CHECK(test, ask_shifts_bench_read(STAFF_TOOL_LIST_POSITIONS, "{}", &answered));
}

CTEST_SUITE("ask_shifts_view",
            {"list_shifts_names_its_target_and_its_offset", t_list_shifts_names_its_target_and_its_offset},
            {"list_shifts_by_person_alone_by_night_and_by_range", t_list_shifts_by_person_alone_by_night_and_by_range},
            {"my_shifts_answers_each_caller_with_their_own", t_my_shifts_answers_each_caller_with_their_own},
            {"my_shifts_needs_a_person", t_my_shifts_needs_a_person},
            {"defaults_are_listed_by_series_event_or_date", t_defaults_are_listed_by_series_event_or_date},
            {"positions_are_listed_by_id", t_positions_are_listed_by_id})
