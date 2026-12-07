#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

static uint8_t add_reason(unsigned event, const bench_put *put) {
    staff_put_shift request = assign_bench_shift(event, put);
    request.call.ticket.tool = STAFF_TOOL_ADD_SHIFT;
    if (bench_send_shift(STAFF_SHIFTS_ADD, &request, NULL) != EVTEST_OK) return 0xFE;
    return assign_bench_reason();
}

static uint8_t direct_add_reason(const staff_put_shift *request) {
    static direct_sink sink;
    direct_call call = {.kind = STAFF_SHIFTS_ADD, .payload = request, .payload_bytes = sizeof *request,
                        .world = {assign_bench_roster(), bench_reader().calendar, bench_people()}};
    staff_answered_shifts answered;
    direct_run(&call, &sink);
    if (sink.commits != 2) return 0xFE;
    memcpy(&answered, sink.bytes[1], sizeof answered);
    return answered.reason;
}

static void t_add_numbers_past_the_highest_slot_and_takes_default_times(ctest_t *test) {
    staff_shift_row row;
    CHECK(test, assign_bench_scene());
    CHECK_EQ_U64(test, add_reason(1, &(bench_put){BENCH_BARMAN, 0, 0, 0, 0, 0, 0}), 0);
    row = bench_row_at(0);
    CHECK_EQ_U64(test, row.slot, 3);
    CHECK_EQ_U64(test, row.flags, STAFF_ROW_ADDED);
    CHECK_EQ_I64(test, row.start_offset, -60);
    CHECK_EQ_I64(test, row.end_offset, 60);
    CHECK_EQ_I64(test, row.pay_cents, STAFF_PAY_NONE);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, BENCH_KIM, 0, 0, 0, 0}), 0);
    row = bench_row_at(0);
    CHECK_EQ_U64(test, row.slot, 1);
    CHECK_EQ_U64(test, row.person, BENCH_KIM);
    CHECK_EQ_I64(test, row.start_offset, 0);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, 0, STAFF_FIX_TIMES, -15, 30, 0}), 0);
    row = bench_row_at(0);
    CHECK_EQ_U64(test, row.slot, 2);
    CHECK_EQ_U64(test, row.flags, STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED);
    CHECK_EQ_I64(test, row.end_offset, 30);
}

static void t_an_answer_to_add_names_the_new_shift(ctest_t *test) {
    staff_answered_shifts answered;
    CHECK(test, assign_bench_scene());
    CHECK_EQ_U64(test, add_reason(1, &(bench_put){BENCH_BARMAN, 0, BENCH_SAM, 0, 0, 0, 0}), 0);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    answered = assign_bench_answered(1);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.position, BENCH_BARMAN);
    CHECK_EQ_U64(test, answered.slot, 3);
    CHECK_EQ_U64(test, answered.person, BENCH_SAM);
    CHECK_EQ_U64(test, answered.call.ticket.tool, STAFF_TOOL_ADD_SHIFT);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 3), BENCH_SAM);
}

static void check_malformed_adds(ctest_t *test) {
    staff_put_shift request;
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 1, 0, 0, 0, 0, 0}), STAFF_SHIFT_REASON_MALFORMED);
    request = assign_bench_shift(2, &(bench_put){BENCH_DOOR, 0, 0, 0, 0, 0, 0});
    request.fix = 8;
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ADD, &request, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_reason(), STAFF_SHIFT_REASON_MALFORMED);
    request.fix = 0;
    request.reserved[5] = 9;
    CHECK_EQ_U64(test, direct_add_reason(&request), STAFF_SHIFT_REASON_MALFORMED);
}

static void check_unknown_references(ctest_t *test) {
    CHECK_EQ_U64(test, add_reason(9, &(bench_put){9, 0, 99, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){9, 0, 99, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, BENCH_JO, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_PERSON);
}

static void check_twice_and_bad_values(ctest_t *test) {
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_HOST, 0, BENCH_SAM, 0, 0, 0, 0}), 0);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, BENCH_SAM, STAFF_FIX_TIMES, 0, 9999, 0}),
                 STAFF_SHIFT_REASON_TWICE);
    CHECK_EQ_U64(test, assign_bench_refusal(0).position, BENCH_HOST);
    CHECK_EQ_U64(test, assign_bench_refusal(0).slot, 1);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, 0, STAFF_FIX_TIMES, 0, -240, 0}), STAFF_SHIFT_REASON_BAD_TIME);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, 0, STAFF_FIX_PAY, 0, 0, -5}), STAFF_SHIFT_REASON_BAD_PAY);
}

static void t_add_rejects_in_check_order(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    check_malformed_adds(test);
    check_unknown_references(test);
    check_twice_and_bad_values(test);
    CHECK_EQ_U64(test, assign_bench_roster()->n_rejected, 8);
}

static void t_add_to_an_event_without_a_series_creates_only_rows(ctest_t *test) {
    shifts_shift shown[4];
    CHECK(test, assign_bench_scene());
    CHECK_EQ_U64(test, assign_bench_view(2, shown, 4), 0);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, 0, 0, 0, 0, 0}), 0);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, 0, 0, 0, 0, 0}), 0);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_HOST, 0, 0, 0, 0, 0, 0}), 0);
    CHECK_EQ_I64(test, assign_bench_remove(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_U64(test, add_reason(2, &(bench_put){BENCH_DOOR, 0, 0, 0, 0, 0, 0}), 0);
    CHECK_EQ_U64(test, assign_bench_view(2, shown, 4), 3);
    CHECK_EQ_U64(test, bench_code(&shown[0]), 2010 + SHIFTS_ADDED);
    CHECK_EQ_U64(test, bench_code(&shown[1]), 3020 + SHIFTS_ADDED);
    CHECK_EQ_U64(test, bench_code(&shown[2]), 3030 + SHIFTS_ADDED);
}

CTEST_SUITE("assign_add",
    {"add_numbers_past_the_highest_slot_and_takes_default_times",
     t_add_numbers_past_the_highest_slot_and_takes_default_times},
    {"an_answer_to_add_names_the_new_shift", t_an_answer_to_add_names_the_new_shift},
    {"add_rejects_in_check_order", t_add_rejects_in_check_order},
    {"add_to_an_event_without_a_series_creates_only_rows", t_add_to_an_event_without_a_series_creates_only_rows})
