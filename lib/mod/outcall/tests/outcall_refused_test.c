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

static void check_refused_alone(ctest_t *test) {
    ev_head head;
    CHECK_EQ_U64(test, evtest_output_count(&outcall_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&outcall_bench_kit()->bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(outcall_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
}

static uint32_t ticks_until_done(ctest_t *test, uint32_t call, int64_t from_us, uint32_t most) {
    for (uint32_t tick = 1; tick <= most; tick++) {
        CHECK_EQ_I64(test, outcall_bench_tick(from_us + (int64_t)tick * second, 0), EVTEST_OK);
        if (outcall_bench_dones(call) > 0u) return tick;
    }
    return 0;
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    outcall_result result;
    uint64_t go_seq;
    open_started(test);
    go_seq = outcall_bench_send(1, 1, outcall_bench_t0);
    CHECK(test, go_seq != 0u);
    memcpy(&before, outcall_bench_calls(), sizeof before);
    result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_OK, 1, 200);
    outcall_codec_refuse(OUTCALL_REFUSE_DONE);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second / 2), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_MEM(test, outcall_bench_calls(), sizeof before, &before, sizeof before);
    outcall_codec_refuse(0);
    CHECK_EQ_U64(test, ticks_until_done(test, 1, outcall_bench_t0, 40), 31);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, ticks_until_done(test, 2, outcall_bench_t0 + 31 * second, 40), 0);
    CHECK_EQ_U64(test, outcall_bench_dones(1), 1);
    CHECK_EQ_U64(test, outcall_bench_gos(1), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_result_retried_after_a_refused_step_is_answered(ctest_t *test) {
    outcall_result result;
    uint64_t go_seq;
    open_started(test);
    go_seq = outcall_bench_send(2, 3, outcall_bench_t0);
    result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_REFUSED, 1, 409);
    outcall_codec_refuse(OUTCALL_REFUSE_DONE);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second / 2), EVTEST_REFUSED);
    check_refused_alone(test);
    outcall_codec_refuse(0);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second / 2), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).http_status, 409);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, ticks_until_done(test, 3, outcall_bench_t0, 40), 0);
    CHECK_EQ_U64(test, outcall_bench_dones(2), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_refused_tick_step_leaves_the_call_queued(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(4, 2), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->wake_s, 1);
    memcpy(&before, outcall_bench_calls(), sizeof before);
    before.wake_s = 0;
    outcall_codec_refuse(OUTCALL_REFUSE_GO);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_MEM(test, outcall_bench_calls(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_QUEUED);
    outcall_codec_refuse(0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 4);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).attempt, 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].attempts, 1);
    CHECK_EQ_U64(test, ticks_until_done(test, 4, outcall_bench_t0 + 2 * second, 40), 31);
    CHECK_EQ_U64(test, outcall_bench_dones(4), 1);
    CHECK_EQ_U64(test, outcall_bench_gos(4), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_refused_start_step_ends_the_call_lost(ctest_t *test) {
    open_started(test);
    CHECK(test, outcall_bench_send(5, 1, outcall_bench_t0) != 0u);
    CHECK_EQ_I64(test, outcall_bench_want(6, 1), EVTEST_OK);
    outcall_codec_refuse(OUTCALL_REFUSE_DONE);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + second / 2), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_U64(test, outcall_bench_calls()->starts, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 2);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_FLYING);
    outcall_codec_refuse(0);
    CHECK_EQ_U64(test, ticks_until_done(test, 5, outcall_bench_t0, 40), 31);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 32 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).call, 6);
    CHECK_EQ_U64(test, outcall_bench_go_at(0).starts, 2);
    CHECK_EQ_U64(test, outcall_bench_dones(5), 1);
    CHECK_EQ_U64(test, outcall_bench_gos(5), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

CTEST_SUITE("outcall_refused",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_result_retried_after_a_refused_step_is_answered", t_a_result_retried_after_a_refused_step_is_answered},
            {"a_refused_tick_step_leaves_the_call_queued", t_a_refused_tick_step_leaves_the_call_queued},
            {"a_refused_start_step_ends_the_call_lost", t_a_refused_start_step_ends_the_call_lost})
