#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;
static outcall_calls before;

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
}

static void fill_queue(ctest_t *test, uint16_t service) {
    for (uint32_t call = 1; call <= OUTCALL_QUEUE_SLOTS; call++) {
        CHECK_EQ_I64(test, outcall_bench_want(call, service), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    }
}

static outcall_done limited_of(uint32_t call, uint16_t service) {
    outcall_want want = outcall_bench_want_of(call, service, 0, 1);
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.service = service;
    done.operation = want.operation;
    done.outcome = OUTCALL_OUTCOME_LIMITED;
    return done;
}

static void t_the_queue_takes_sixteen_wants(ctest_t *test) {
    open_started(test);
    fill_queue(test, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[OUTCALL_QUEUE_SLOTS - 1].want.call, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_U64(test, outcall_bench_calls()->refused, 0);
}

static void t_a_want_past_the_queue_is_limited_at_once(ctest_t *test) {
    outcall_done expected = limited_of(OUTCALL_QUEUE_SLOTS + 1u, 2);
    open_started(test);
    fill_queue(test, 1);
    memcpy(&before, outcall_bench_calls(), sizeof before);
    CHECK_EQ_I64(test, outcall_bench_want(OUTCALL_QUEUE_SLOTS + 1u, 2), EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
    before.refused = 1;
    CHECK_EQ_MEM(test, outcall_bench_calls(), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_gos(OUTCALL_QUEUE_SLOTS + 1u), 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void check_service_refused(ctest_t *test, uint16_t service) {
    outcall_done expected = limited_of(40, service);
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(40, service), EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->refused, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
}

static void t_a_want_for_service_zero_is_limited(ctest_t *test) {
    check_service_refused(test, 0);
}

static void t_a_want_for_a_service_one_past_the_table_is_limited(ctest_t *test) {
    check_service_refused(test, OUTCALL_QUEUE_SERVICES + 1u);
}

static void t_a_want_for_the_last_service_number_is_limited(ctest_t *test) {
    check_service_refused(test, UINT16_MAX);
}

static void t_the_first_and_last_services_of_the_table_are_taken(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(2, OUTCALL_QUEUE_SERVICES), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 2);
    CHECK_EQ_U64(test, outcall_bench_go_at(1).service, OUTCALL_QUEUE_SERVICES);
}

static void t_a_slot_freed_by_a_done_takes_a_new_want(ctest_t *test) {
    outcall_result result;
    open_started(test);
    fill_queue(test, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    result = outcall_bench_result_of(outcall_bench_go_seq(1), OUTCALL_OUTCOME_OK, 1, 200);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, OUTCALL_QUEUE_SLOTS - 1u);
    CHECK_EQ_I64(test, outcall_bench_want(50, 3), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, OUTCALL_QUEUE_SLOTS);
    CHECK_EQ_I64(test, outcall_bench_want(51, 3), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LIMITED);
}

static void t_two_wants_with_one_call_number_get_a_done_each(ctest_t *test) {
    outcall_result result;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(60, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(60, 1), EVTEST_OK);
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + (int64_t)(round + 1u) * second, 0), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
        result = outcall_bench_result_of(outcall_bench_go_seq(60), OUTCALL_OUTCOME_OK, 1, 200);
        CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
        CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    }
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_book()->lines[0].dones, 2);
}

static void answer_first_flying(ctest_t *test, uint8_t outcome) {
    const outcall_calls *calls = outcall_bench_calls();
    for (uint32_t place = 0; place < calls->count; place++) {
        if (calls->slots[place].phase != OUTCALL_PHASE_FLYING) continue;
        outcall_result result = outcall_bench_result_of(calls->slots[place].go_seq, outcome, 1, 200);
        CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0), EVTEST_OK);
        return;
    }
}

static void t_every_want_gets_exactly_one_done(ctest_t *test) {
    open_started(test);
    for (uint32_t call = 1; call <= OUTCALL_QUEUE_SLOTS + 4u; call++) {
        CHECK_EQ_I64(test, outcall_bench_want(call, (uint16_t)(call % 4u + 1u)), EVTEST_OK);
    }
    for (int64_t elapsed = 1; elapsed <= 40; elapsed++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + elapsed * second, 0), EVTEST_OK);
        if (elapsed % 3 == 0) answer_first_flying(test, OUTCALL_OUTCOME_OK);
        if (elapsed == 20) CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + elapsed * second), EVTEST_OK);
    }
    for (int64_t elapsed = 41; elapsed <= 200 && outcall_bench_calls()->count > 0u; elapsed++) {
        CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + elapsed * second, 0), EVTEST_OK);
    }
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    for (uint32_t call = 1; call <= OUTCALL_QUEUE_SLOTS + 4u; call++) CHECK_EQ_U64(test, outcall_bench_dones(call), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

CTEST_SUITE("outcall_queue", {"the_queue_takes_sixteen_wants", t_the_queue_takes_sixteen_wants},
            {"a_want_past_the_queue_is_limited_at_once", t_a_want_past_the_queue_is_limited_at_once},
            {"a_want_for_service_zero_is_limited", t_a_want_for_service_zero_is_limited},
            {"a_want_for_a_service_one_past_the_table_is_limited", t_a_want_for_a_service_one_past_the_table_is_limited},
            {"a_want_for_the_last_service_number_is_limited", t_a_want_for_the_last_service_number_is_limited},
            {"the_first_and_last_services_of_the_table_are_taken", t_the_first_and_last_services_of_the_table_are_taken},
            {"a_slot_freed_by_a_done_takes_a_new_want", t_a_slot_freed_by_a_done_takes_a_new_want},
            {"two_wants_with_one_call_number_get_a_done_each", t_two_wants_with_one_call_number_get_a_done_each},
            {"every_want_gets_exactly_one_done", t_every_want_gets_exactly_one_done})
