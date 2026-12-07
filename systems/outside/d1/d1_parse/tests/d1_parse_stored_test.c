#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { MOST_OFFSET = 1048576, RETRY_MOST = 3600, BIG_LENGTH = 200 };

static uint64_t go_with(uint16_t operation, uint8_t fill) {
    uint8_t arg[D1_ARG_BYTES];
    memset(arg, fill, sizeof arg);
    return d1_parse_bench_go(operation, arg);
}

static void t_a_stored_go_outside_the_parsed_operations_is_not_claimed(ctest_t *test) {
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    CHECK(test, go_with(UINT16_MAX, 0xFF) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, fx_answer(NULL, 0)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
    CHECK(test, go_with(D1_OP_EVENTS, 0xFF) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, fx_answer(NULL, 0)), EVTEST_OK);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_a_stored_continuation_at_its_extremes_ends_the_walk(ctest_t *test) {
    d1_parse_next next;
    outcall_result result;
    outcall_answered answered;
    uint64_t go_seq;
    CHECK(test, d1_parse_bench_open());
    go_seq = go_with(D1_OP_SERIES, 0);
    answered = d1_parse_bench_answered_of(BENCH_HTTP_OK);
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_OUTCALL_ANSWERED, &answered, sizeof answered, true), EVTEST_OK);
    memset(&next, 0, sizeof next);
    next.go_seq = go_seq;
    next.call = BENCH_CALL;
    next.operation = D1_OP_SERIES;
    next.phase = 7;
    next.offset = MOST_OFFSET;
    next.rows = MOST_OFFSET;
    memset(next.hash, 0xFF, sizeof next.hash);
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_PARSE_NEXT, &next, sizeof next, true), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 1);
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, fx_answer(NULL, 0)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
    CHECK_EQ_I64(test, d1_parse_bench_tick(), EVTEST_OK);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_count(D1_PARSE_SLICE), 1);
    CHECK_EQ_U64(test, bench_total(), 2);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 0);
}

static void t_a_stored_answer_holds_at_most_an_hour_of_retry(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, d1_parse_bench_open());
    CHECK(test, go_with(D1_OP_SERIES, 0) != 0);
    answered = d1_parse_bench_answered_of(BENCH_HTTP_OK);
    answered.retry_after_s = UINT32_MAX;
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_OUTCALL_ANSWERED, &answered, sizeof answered, true), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->calls[0].retry_after_s, RETRY_MOST);
}

static void t_stored_records_of_other_calls_change_nothing(ctest_t *test) {
    static d1_parse_walk before;
    outcall_result result;
    d1_pull_again again;
    CHECK(test, d1_parse_bench_open());
    CHECK(test, go_with(D1_OP_SERIES, 0) != 0);
    before = *d1_parse_bench_walk();
    memset(&result, 0, sizeof result);
    result.go_seq = UINT64_MAX;
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_OUTCALL_RESULT, &result, sizeof result, true), EVTEST_OK);
    memset(&again, 0, sizeof again);
    again.operation = D1_OP_EVENTS;
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_PULL_AGAIN, &again, sizeof again, true), EVTEST_OK);
    CHECK_EQ_MEM(test, d1_parse_bench_walk(), sizeof before, &before, sizeof before);
}

static void t_brands_beyond_their_limits_are_never_put(ctest_t *test) {
    static d1_parse_brands brands;
    uint8_t arg[D1_ARG_BYTES];
    CHECK(test, d1_parse_bench_open());
    bench_default_brands(&brands);
    brands.count = UINT8_MAX;
    brands.brand[1].name_bytes = BIG_LENGTH;
    brands.brand[2] = brands.brand[0];
    brands.brand[2].brand = 0;
    bench_set_brands(&brands);
    memset(arg, 0, sizeof arg);
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_EVENTS, arg, BENCH_HTTP_OK, fx_answer(NULL, 0)), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND), 1);
}

CTEST_SUITE("d1_parse_stored",
            {"a_stored_go_outside_the_parsed_operations_is_not_claimed",
             t_a_stored_go_outside_the_parsed_operations_is_not_claimed},
            {"a_stored_continuation_at_its_extremes_ends_the_walk",
             t_a_stored_continuation_at_its_extremes_ends_the_walk},
            {"a_stored_answer_holds_at_most_an_hour_of_retry", t_a_stored_answer_holds_at_most_an_hour_of_retry},
            {"stored_records_of_other_calls_change_nothing", t_stored_records_of_other_calls_change_nothing},
            {"brands_beyond_their_limits_are_never_put", t_brands_beyond_their_limits_are_never_put})
