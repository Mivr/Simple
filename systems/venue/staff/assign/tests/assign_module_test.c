#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

static shifts_roster before;
static const uint16_t request_kinds[4] = {STAFF_SHIFTS_ASSIGN, STAFF_SHIFTS_UNASSIGN, STAFF_SHIFTS_ADD,
                                          STAFF_SHIFTS_REMOVE};

static void t_the_module_names_its_reads_and_its_requests(ctest_t *test) {
    CHECK_EQ_U64(test, assign_module.selector_count, 0);
    CHECK_EQ_U64(test, assign_module.state_bytes, 0);
    CHECK_EQ_U64(test, assign_module.read_count, 3);
    CHECK_EQ_U64(test, assign_module.handler_count, 4);
    CHECK_EQ_STR(test, assign_module.name, "staff.assign");
    CHECK_EQ_STR(test, assign_module.reads[0].selector, "staff.roster");
    CHECK_EQ_STR(test, assign_module.reads[1].selector, "venue.calendar");
    CHECK_EQ_STR(test, assign_module.reads[2].selector, "venue.people");
    for (unsigned index = 0; index < 4; index++) CHECK_EQ_U64(test, assign_module.handlers[index].kind, request_kinds[index]);
}

static void t_a_request_with_a_call_out_of_range_is_dropped_without_an_answer(ctest_t *test) {
    staff_put_shift put = assign_bench_shift(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0});
    staff_shift_key key = assign_bench_key(1, BENCH_BARMAN, 1);
    CHECK(test, assign_bench_scene());
    put.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ASSIGN, &put, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 0);
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ADD, &put, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 0);
    key.call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_I64(test, bench_send_key(STAFF_SHIFTS_UNASSIGN, &key), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 0);
    key.call = assign_bench_call(STAFF_TOOL_REMOVE_SHIFT);
    key.call.ticket.caller = 0;
    CHECK_EQ_I64(test, bench_send_key(STAFF_SHIFTS_REMOVE, &key), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 0);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), 0);
}

static void t_a_request_with_a_missing_state_answers_nothing(ctest_t *test) {
    static direct_sink sink;
    staff_put_shift put = assign_bench_shift(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0});
    staff_shift_key key = assign_bench_key(1, BENCH_BARMAN, 1);
    direct_call call = {.kind = STAFF_SHIFTS_ASSIGN, .payload = &put, .payload_bytes = sizeof put,
                        .world = {assign_bench_roster(), bench_reader().calendar, NULL}};
    CHECK(test, assign_bench_scene());
    for (unsigned index = 0; index < 4; index++) {
        call.kind = request_kinds[index];
        call.payload = index % 2u == 0u && index != 1u ? (const void *)&put : (const void *)&key;
        call.payload_bytes = index % 2u == 0u && index != 1u ? sizeof put : sizeof key;
        direct_run(&call, &sink);
        CHECK_EQ_U64(test, sink.commits, 0);
    }
}

static void t_a_refused_step_changes_no_state_and_the_retry_succeeds(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    memcpy(&before, assign_bench_roster(), sizeof before);
    assign_bench_refusing(true);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_REFUSED);
    CHECK_EQ_U64(test, evtest_kit_refusal(assign_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_MEM(test, assign_bench_roster(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), 0);
    assign_bench_refusing(false);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    CHECK_EQ_U64(test, bench_answer_outcome(1), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), BENCH_ALEX);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    staff_put_shift request;
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    request = assign_bench_shift(1, &(bench_put){BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0});
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ASSIGN, &request, "keys"), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_add(2, BENCH_DOOR, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_I64(test, bench_unassign(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_remove(1, BENCH_BARMAN, 2), EVTEST_OK);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_I64(test, assign_bench_tick(assign_bench_start(1) + 60), EVTEST_OK);
    memcpy(&before, assign_bench_roster(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(assign_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, assign_bench_roster(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, assign_bench_roster()->n_rejected, 1);
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(assign_bench_count() - 1u), STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(assign_bench_count() - 1u), STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_SAM), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(assign_bench_count() - 1u), STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_I64(test, assign_bench_add(1, BENCH_DOOR, 0), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(assign_bench_count() - 1u), STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_I64(test, bench_unassign(1, BENCH_BARMAN, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(assign_bench_count() - 1u), STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_I64(test, assign_bench_remove(1, BENCH_DOOR, 9), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(assign_bench_count() - 1u), STAFF_ANSWERED_SHIFTS);
}

static void t_a_request_copies_its_call_whole_into_the_answer(ctest_t *test) {
    staff_put_shift request = assign_bench_shift(1, &(bench_put){BENCH_HOST, 1, BENCH_ALEX, 0, 0, 0, 0});
    staff_answered_shifts answered;
    CHECK(test, assign_bench_scene());
    request.call.ticket.conn = 0xA1B2C3D4E5F60718u;
    request.call.ticket.person = 4242;
    request.call.starts = 77;
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ASSIGN, &request, NULL), EVTEST_OK);
    answered = assign_bench_answered(1);
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &request.call, sizeof request.call);
}

CTEST_SUITE("assign_module",
    {"the_module_names_its_reads_and_its_requests", t_the_module_names_its_reads_and_its_requests},
    {"a_request_with_a_call_out_of_range_is_dropped_without_an_answer",
     t_a_request_with_a_call_out_of_range_is_dropped_without_an_answer},
    {"a_request_with_a_missing_state_answers_nothing", t_a_request_with_a_missing_state_answers_nothing},
    {"a_refused_step_changes_no_state_and_the_retry_succeeds",
     t_a_refused_step_changes_no_state_and_the_retry_succeeds},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"every_request_ends_with_answered", t_every_request_ends_with_answered},
    {"a_request_copies_its_call_whole_into_the_answer", t_a_request_copies_its_call_whole_into_the_answer})
