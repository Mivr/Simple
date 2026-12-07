#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

static shifts_roster before;

static uint8_t assign_reason(unsigned event, const bench_put *put) {
    staff_put_shift request = assign_bench_shift(event, put);
    if (bench_send_shift(STAFF_SHIFTS_ASSIGN, &request, NULL) != EVTEST_OK) return 0xFE;
    return assign_bench_reason();
}

static uint8_t direct_reason(const staff_put_shift *request) {
    static direct_sink sink;
    direct_call call = {.kind = STAFF_SHIFTS_ASSIGN, .payload = request, .payload_bytes = sizeof *request,
                        .world = {assign_bench_roster(), bench_reader().calendar, bench_people()}};
    staff_answered_shifts answered;
    direct_run(&call, &sink);
    if (sink.commits != 2) return 0xFE;
    memcpy(&answered, sink.bytes[1], sizeof answered);
    return answered.reason;
}

static bool refusal_names(uint8_t position, uint8_t slot, uint32_t person) {
    staff_shift_refusal refusal = assign_bench_refusal(0);
    return refusal.position == position && refusal.slot == slot && refusal.person == person;
}

static void t_assign_overlays_a_default_shift_with_a_new_row(ctest_t *test) {
    staff_shift_row row;
    staff_answered_shifts answered;
    uint8_t identity[STAFF_ID_BYTES];
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 2, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    row = bench_row_at(0);
    CHECK_EQ_U64(test, row.position, BENCH_BARMAN);
    CHECK_EQ_U64(test, row.slot, 2);
    CHECK_EQ_U64(test, row.flags, 0);
    CHECK_EQ_U64(test, row.person, BENCH_SAM);
    CHECK_EQ_I64(test, row.start_offset, -60);
    CHECK_EQ_I64(test, row.pay_cents, STAFF_PAY_NONE);
    answered = assign_bench_answered(1);
    assign_bench_id(identity, 1);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.person, BENCH_SAM);
    CHECK_EQ_U64(test, answered.slot, 2);
    CHECK_EQ_U64(test, answered.call.ticket.tool, STAFF_TOOL_ASSIGN_SHIFT);
    CHECK_EQ_MEM(test, answered.event, STAFF_ID_BYTES, identity, STAFF_ID_BYTES);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 2), BENCH_SAM);
}

static void t_assign_with_fixed_times_and_pay_flags_them(ctest_t *test) {
    bench_put put = {.position = BENCH_HOST, .slot = 1, .person = BENCH_KIM, .fix = STAFF_FIX_TIMES | STAFF_FIX_PAY,
                     .start_offset = -90, .end_offset = 30, .pay_cents = 0};
    staff_shift_row row;
    CHECK(test, assign_bench_scene());
    CHECK_EQ_U64(test, assign_reason(1, &put), 0);
    row = bench_row_at(0);
    CHECK_EQ_U64(test, row.flags, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED);
    CHECK_EQ_I64(test, row.start_offset, -90);
    CHECK_EQ_I64(test, row.end_offset, 30);
    CHECK_EQ_I64(test, row.pay_cents, 0);
    put = (bench_put){.position = BENCH_HOST, .slot = 1, .person = BENCH_KIM, .fix = STAFF_FIX_PAY,
                      .pay_cents = STAFF_PAY_NONE};
    CHECK_EQ_U64(test, assign_reason(1, &put), 0);
    row = bench_row_at(0);
    CHECK_EQ_I64(test, row.pay_cents, STAFF_PAY_NONE);
    CHECK_EQ_I64(test, row.start_offset, -90);
}

static void t_assign_rejects_a_malformed_request(ctest_t *test) {
    staff_put_shift request = assign_bench_shift(1, &(bench_put){.position = BENCH_BARMAN, .slot = 1, .person = BENCH_ALEX});
    CHECK(test, assign_bench_scene());
    request.reserved[2] = 1;
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ASSIGN, &request, NULL), EVTEST_INVALID);
    CHECK_EQ_U64(test, direct_reason(&request), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 0, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 1, 0, 0, 0, 0, 0}), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){0, 1, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 5, 0}), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 5}), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, STAFF_FIX_PAY, 0, 5, 10}),
                 STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, STAFF_FIX_TIMES, 0, 10, 5}),
                 STAFF_SHIFT_REASON_MALFORMED);
}

static void t_assign_rejects_an_event_position_or_person_it_cannot_take(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK(test, bench_draft(7) && assign_bench_commit_calendar());
    CHECK_EQ_U64(test, assign_reason(9, &(bench_put){9, 1, 99, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK_EQ_U64(test, assign_bench_refusal(0).command, STAFF_SHIFT_COMMAND_ASSIGN);
    CHECK_EQ_U64(test, assign_bench_refusal(0).person, 99);
    CHECK_EQ_U64(test, assign_reason(7, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){9, 1, 99, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 3, 99, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_PERSON);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 3, BENCH_JO, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_PERSON);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 3, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_DOOR, 1, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_U64(test, assign_bench_roster()->n_rejected, 7);
}

static void t_assign_rejects_a_taken_shift_twice_and_bad_fixed_values(ctest_t *test) {
    bench_put wide = {BENCH_BARMAN, 2, BENCH_SAM, STAFF_FIX_TIMES, 0, 9999, 0};
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    wide.slot = 1;
    CHECK_EQ_U64(test, assign_reason(1, &wide), STAFF_SHIFT_REASON_TAKEN);
    CHECK(test, refusal_names(BENCH_BARMAN, 1, BENCH_ALEX));
    wide = (bench_put){BENCH_BARMAN, 2, BENCH_ALEX, STAFF_FIX_TIMES, 0, 9999, 0};
    CHECK_EQ_U64(test, assign_reason(1, &wide), STAFF_SHIFT_REASON_TWICE);
    CHECK(test, refusal_names(BENCH_BARMAN, 1, BENCH_ALEX));
    wide = (bench_put){BENCH_BARMAN, 2, BENCH_SAM, STAFF_FIX_TIMES, 0, 1441, 0};
    CHECK_EQ_U64(test, assign_reason(1, &wide), STAFF_SHIFT_REASON_BAD_TIME);
    wide.start_offset = -1441;
    wide.end_offset = 0;
    CHECK_EQ_U64(test, assign_reason(1, &wide), STAFF_SHIFT_REASON_BAD_TIME);
    wide.start_offset = 420;
    CHECK_EQ_U64(test, assign_reason(1, &wide), STAFF_SHIFT_REASON_BAD_TIME);
    wide.start_offset = 419;
    CHECK_EQ_U64(test, assign_reason(1, &wide), 0);
}

static void t_assign_rejects_a_pay_outside_the_range(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_HOST, 1, BENCH_KIM, STAFF_FIX_PAY, 0, 0, -2}),
                 STAFF_SHIFT_REASON_BAD_PAY);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_HOST, 1, BENCH_KIM, STAFF_FIX_PAY, 0, 0, STAFF_PAY_MAX + 1}),
                 STAFF_SHIFT_REASON_BAD_PAY);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_HOST, 1, BENCH_KIM, STAFF_FIX_PAY, 0, 0, STAFF_PAY_MAX}), 0);
}

static void t_the_same_assignment_again_emits_nothing_and_keeps_the_state(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_HOST, 1, BENCH_ALEX), EVTEST_OK);
    memcpy(&before, assign_bench_roster(), sizeof before);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_HOST, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 1);
    CHECK_EQ_U64(test, assign_bench_outcome(), STAFF_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_answer_person(0), BENCH_ALEX);
    CHECK_EQ_MEM(test, assign_bench_roster(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_HOST, 1), BENCH_ALEX);
}

static void t_another_position_with_an_open_shift_is_refused_as_twice(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_HOST, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_TWICE);
    CHECK(test, refusal_names(BENCH_HOST, 1, BENCH_ALEX));
    CHECK_EQ_U64(test, bench_answer_position(1), BENCH_HOST);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), 0);
}

static void t_another_position_without_an_open_shift_keeps_the_check_order(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_HOST, 1, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_HOST, 1, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_TAKEN);
    CHECK(test, refusal_names(BENCH_HOST, 1, BENCH_SAM));
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_DOOR, 1, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_HOST, 1), BENCH_SAM);
}

static void t_a_second_slot_of_the_held_position_is_refused_as_twice(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_reason(1, &(bench_put){BENCH_BARMAN, 2, BENCH_ALEX, 0, 0, 0, 0}), STAFF_SHIFT_REASON_TWICE);
    CHECK(test, refusal_names(BENCH_BARMAN, 1, BENCH_ALEX));
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), BENCH_ALEX);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 2), 0);
}

CTEST_SUITE("assign_assign",
    {"assign_overlays_a_default_shift_with_a_new_row", t_assign_overlays_a_default_shift_with_a_new_row},
    {"assign_with_fixed_times_and_pay_flags_them", t_assign_with_fixed_times_and_pay_flags_them},
    {"assign_rejects_a_malformed_request", t_assign_rejects_a_malformed_request},
    {"assign_rejects_an_event_position_or_person_it_cannot_take",
     t_assign_rejects_an_event_position_or_person_it_cannot_take},
    {"assign_rejects_a_taken_shift_twice_and_bad_fixed_values",
     t_assign_rejects_a_taken_shift_twice_and_bad_fixed_values},
    {"assign_rejects_a_pay_outside_the_range", t_assign_rejects_a_pay_outside_the_range},
    {"the_same_assignment_again_emits_nothing_and_keeps_the_state",
     t_the_same_assignment_again_emits_nothing_and_keeps_the_state},
    {"another_position_with_an_open_shift_is_refused_as_twice",
     t_another_position_with_an_open_shift_is_refused_as_twice},
    {"another_position_without_an_open_shift_keeps_the_check_order",
     t_another_position_without_an_open_shift_keeps_the_check_order},
    {"a_second_slot_of_the_held_position_is_refused_as_twice", t_a_second_slot_of_the_held_position_is_refused_as_twice})
