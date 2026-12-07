#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

static shifts_roster stored_roster;
static venue_people_people stored_people;
static direct_sink sink;

static bool ends_with_answered(void) {
    return sink.commits >= 1 && sink.kinds[sink.commits - 1u] == STAFF_ANSWERED_SHIFTS;
}

static void corrupt_state(void) {
    shifts_entry *entry = &stored_roster.event[0];
    shifts_series *series = &stored_roster.series[0];
    memcpy(&stored_roster, assign_bench_roster(), sizeof stored_roster);
    memcpy(&stored_people, bench_people(), sizeof stored_people);
    assign_bench_id(entry->identity, 1);
    entry->state = SHIFTS_ENTRY_OPEN;
    entry->n_rows = UINT8_MAX;
    assign_bench_series_id(series->series, 3);
    series->n_lines = UINT8_MAX;
    series->n_heads = UINT8_MAX;
    stored_roster.n_events = UINT32_MAX;
    stored_roster.n_notes = UINT32_MAX;
    stored_people.n_people = UINT32_MAX;
}

static bool runs_to_an_answer(const direct_world *world, uint16_t kind, const void *payload, uint32_t bytes) {
    direct_call call = {.kind = kind, .payload = payload, .payload_bytes = bytes, .world = *world};
    direct_run(&call, &sink);
    return ends_with_answered();
}

static bool call_each(const direct_world *world) {
    staff_put_shift put = assign_bench_shift(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0});
    staff_shift_key key = assign_bench_key(1, BENCH_BARMAN, 1);
    bool answered = runs_to_an_answer(world, STAFF_SHIFTS_ASSIGN, &put, sizeof put);
    put.slot = 0;
    answered = runs_to_an_answer(world, STAFF_SHIFTS_ADD, &put, sizeof put) && answered;
    answered = runs_to_an_answer(world, STAFF_SHIFTS_UNASSIGN, &key, sizeof key) && answered;
    return runs_to_an_answer(world, STAFF_SHIFTS_REMOVE, &key, sizeof key) && answered;
}

static void t_stored_counts_past_the_arrays_are_not_read_by_a_handler(ctest_t *test) {
    direct_world world = {&stored_roster, bench_reader().calendar, &stored_people};
    CHECK(test, assign_bench_scene());
    corrupt_state();
    CHECK(test, call_each(&world));
    CHECK_EQ_U64(test, stored_roster.event[0].n_rows, UINT8_MAX);
}

static uint8_t fixed_times_reason(unsigned event, int16_t start_offset, int16_t end_offset) {
    staff_put_shift request = assign_bench_shift(event, &(bench_put){.position = BENCH_DOOR, .fix = STAFF_FIX_TIMES,
                                                              .start_offset = start_offset, .end_offset = end_offset});
    request.call.ticket.tool = STAFF_TOOL_ADD_SHIFT;
    if (bench_send_shift(STAFF_SHIFTS_ADD, &request, NULL) != EVTEST_OK) return 0xFE;
    return (uint8_t)bench_answer_reason(assign_bench_count() - 1u);
}

static void t_a_fixed_time_on_a_stored_start_past_the_limit_is_refused(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK(test, assign_bench_event(7, INT64_MAX - 10, INT64_MAX) && assign_bench_event(8, INT64_MIN + 10, INT64_MIN + 20));
    CHECK(test, assign_bench_commit_calendar());
    CHECK_EQ_U64(test, fixed_times_reason(7, 1440, 0), STAFF_SHIFT_REASON_BAD_TIME);
    CHECK_EQ_U64(test, fixed_times_reason(7, 0, 1440), 0);
    CHECK_EQ_U64(test, fixed_times_reason(8, 0, -1440), STAFF_SHIFT_REASON_BAD_TIME);
    CHECK_EQ_U64(test, fixed_times_reason(8, -1440, 0), 0);
}

CTEST_SUITE("assign_stored",
    {"stored_counts_past_the_arrays_are_not_read_by_a_handler", t_stored_counts_past_the_arrays_are_not_read_by_a_handler},
    {"a_fixed_time_on_a_stored_start_past_the_limit_is_refused", t_a_fixed_time_on_a_stored_start_past_the_limit_is_refused})
