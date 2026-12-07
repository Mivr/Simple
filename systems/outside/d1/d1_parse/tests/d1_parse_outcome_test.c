#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { STATUSES = 8, READS = 6, BROKEN = 9, BRANDS = 2, PAGE_RESERVED_AT = 35 };

static bool zero(const uint8_t *done) {
    for (size_t place = 0; place < D1_DONE_BYTES; place++) {
        if (done[place] != 0) return false;
    }
    return true;
}

static void arg_for(uint16_t operation, uint8_t arg[D1_ARG_BYTES]) {
    memset(arg, 0, D1_ARG_BYTES);
    if (operation == D1_OP_CHECK || operation == D1_OP_PUSH) arg[offsetof(d1_arg_change, kind)] = RESERVATIONS_KIND_CANCEL;
}

static uint8_t call_op(uint16_t operation, uint16_t status, core_str_t body, uint8_t done[D1_DONE_BYTES]) {
    uint8_t arg[D1_ARG_BYTES];
    outcall_result result;
    uint8_t outcome;
    arg_for(operation, arg);
    memset(done, 0xAA, D1_DONE_BYTES);
    outcome = d1_parse_bench_call(operation, arg, status, body);
    if (bench_result(&result)) memcpy(done, result.done_arg, D1_DONE_BYTES);
    return outcome;
}

static void t_other_statuses_map_to_outcomes_without_reading_the_body(ctest_t *test) {
    const uint16_t operations[READS] = {D1_OP_RESV_CHANGED, D1_OP_RESV_ALL, D1_OP_RESV_MISSING,
                                        D1_OP_EVENTS,       D1_OP_SERIES,   D1_OP_CHECK};
    const uint16_t statuses[STATUSES] = {401, 403, 429, 404, 400, 500, 503, 302};
    const uint8_t want[STATUSES] = {OUTCALL_OUTCOME_UNAUTHORIZED, OUTCALL_OUTCOME_UNAUTHORIZED, OUTCALL_OUTCOME_LIMITED,
                                    OUTCALL_OUTCOME_REFUSED,      OUTCALL_OUTCOME_REFUSED,      OUTCALL_OUTCOME_UNREACHABLE,
                                    OUTCALL_OUTCOME_UNREACHABLE,  OUTCALL_OUTCOME_REFUSED};
    uint8_t done[D1_DONE_BYTES];
    uint32_t puts = 0;
    CHECK(test, d1_parse_bench_open());
    for (size_t operation = 0; operation < READS; operation++) {
        for (size_t place = 0; place < STATUSES; place++) {
            CHECK_EQ_U64(test, call_op(operations[operation], statuses[place], fx_answer(NULL, 0), done), want[place]);
            CHECK(test, zero(done));
            puts += bench_total() - 1;
        }
    }
    CHECK_EQ_U64(test, puts, 0);
}

static void t_a_complete_successful_answer_is_ok(ctest_t *test) {
    uint8_t done[D1_DONE_BYTES];
    fx_row row;
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    row = fx_resv_row(fx_quoted(fx_resv_one));
    CHECK_EQ_U64(test, call_op(D1_OP_RESV_ALL, BENCH_HTTP_OK, fx_answer(&row, 1), done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done[0], D1_DONE_ROWS);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.http_status, BENCH_HTTP_OK);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, result.go_seq, bench_last_go());
    CHECK_EQ_U64(test, result.commands, 1);
    CHECK_EQ_U64(test, call_op(D1_OP_SERIES, BENCH_HTTP_OK, fx_text("{\"success\":true,\"result\":[{\"results\":[]}]}"),
                               done),
                 OUTCALL_OUTCOME_OK);
}

static void t_a_broken_or_unsuccessful_answer_is_a_bad_answer_with_zero_done(ctest_t *test) {
    const char *bodies[BROKEN] = {"{\"result\":[{\"results\":[],\"success\":true}],\"success\":false}",
                                  "{\"result\":[{\"results\":[],\"success\":false}],\"success\":true}",
                                  "{\"result\":[],\"success\":true}",
                                  "{\"result\":{},\"success\":true}",
                                  "[{\"result\":[{\"results\":[]}],\"success\":true}]",
                                  "{\"result\":[{\"results\":[]}],\"success\":true",
                                  "{\"result\":[{\"results\":[]}],\"success\":true}x",
                                  "{\"result\":[{\"results\":[{\"name\":\"\xc3\x28\"}]}],\"success\":true}",
                                  "{\"result\":[{\"results\":[{\"a\":[[[[[1]]]]]}]}],\"success\":true}"};
    uint8_t done[D1_DONE_BYTES];
    uint8_t arg[D1_ARG_BYTES];
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    arg_for(D1_OP_SERIES, arg);
    for (size_t place = 0; place < BROKEN; place++) {
        d1_parse_bench_forget();
        CHECK(test, d1_parse_bench_go(D1_OP_SERIES, arg) != 0);
        CHECK_EQ_I64(test, d1_parse_bench_answer_blob(BENCH_HTTP_OK, fx_text(bodies[place])), EVTEST_OK);
        CHECK(test, bench_result(&result));
        CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK(test, zero(result.done_arg));
        CHECK_EQ_U64(test, bench_total(), 1);
    }
    CHECK_EQ_U64(test, call_op(D1_OP_SERIES, BENCH_HTTP_OK, fx_text(""), done), OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_unknown_keys_and_later_results_are_skipped_at_any_depth(ctest_t *test) {
    uint8_t done[D1_DONE_BYTES];
    d1_done_page page;
    const char *body = "{\"x\":{\"results\":[{\"id\":1}]},\"result\":[{\"meta\":{\"a\":[1,{\"b\":2}],\"changes\":3},"
                       "\"results\":[{\"id\":\"3a3a3a3a-0000-4000-8000-000000000001\",\"name\":\"A\",\"z\":{\"k\":[]}},"
                       "7],\"success\":true},{\"results\":[{\"id\":\"3a3a3a3a-0000-4000-8000-000000000002\","
                       "\"name\":\"B\"}]}],\"errors\":[{\"code\":1,\"message\":\"m\"}],\"success\":true}";
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, call_op(D1_OP_SERIES, BENCH_HTTP_OK, fx_text(body), done), OUTCALL_OUTCOME_OK);
    memcpy(&page, done, sizeof page);
    CHECK_EQ_U64(test, page.rows, 2);
    CHECK_EQ_U64(test, page.skipped, 1);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), 1);
}

static void t_an_unparsed_operation_is_unclaimed_and_a_bad_window_is_bad(ctest_t *test) {
    uint8_t done[D1_DONE_BYTES];
    uint8_t arg[D1_ARG_BYTES];
    CHECK(test, d1_parse_bench_open());
    memset(arg, 0, sizeof arg);
    CHECK_EQ_U64(test, d1_parse_bench_call(8, arg, BENCH_HTTP_OK, fx_answer(NULL, 0)), UINT8_MAX - 1);
    CHECK_EQ_U64(test, d1_parse_bench_call(0, arg, BENCH_HTTP_OK, fx_answer(NULL, 0)), UINT8_MAX - 1);
    CHECK_EQ_U64(test, bench_total(), 0);
    arg[PAGE_RESERVED_AT + 3] = 1;
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_EVENTS, arg, BENCH_HTTP_OK, fx_answer(NULL, 0)), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_total(), 1);
    memset(arg, 0, sizeof arg);
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_PUSH, arg, BENCH_HTTP_OK, fx_answer(NULL, 0)), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, call_op(D1_OP_EVENTS, BENCH_HTTP_OK, fx_answer(NULL, 0), done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND), BRANDS);
}

static void t_a_missing_blob_or_short_tail_is_a_bad_answer(ctest_t *test) {
    uint8_t arg[D1_ARG_BYTES];
    outcall_answered fixed;
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    arg_for(D1_OP_EVENTS, arg);
    CHECK(test, d1_parse_bench_go(D1_OP_EVENTS, arg) != 0);
    fixed = d1_parse_bench_answered_of(BENCH_HTTP_OK);
    fixed.in_blob = 1;
    memset(fixed.blob_hash, 0x77, sizeof fixed.blob_hash);
    CHECK_EQ_I64(test, d1_parse_bench_answered(&fixed, fx_text("")), EVTEST_OK);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, bench_total(), 1);
}

CTEST_SUITE("d1_parse_outcome",
            {"other_statuses_map_to_outcomes_without_reading_the_body",
             t_other_statuses_map_to_outcomes_without_reading_the_body},
            {"a_complete_successful_answer_is_ok", t_a_complete_successful_answer_is_ok},
            {"a_broken_or_unsuccessful_answer_is_a_bad_answer_with_zero_done",
             t_a_broken_or_unsuccessful_answer_is_a_bad_answer_with_zero_done},
            {"unknown_keys_and_later_results_are_skipped_at_any_depth",
             t_unknown_keys_and_later_results_are_skipped_at_any_depth},
            {"an_unparsed_operation_is_unclaimed_and_a_bad_window_is_bad",
             t_an_unparsed_operation_is_unclaimed_and_a_bad_window_is_bad},
            {"a_missing_blob_or_short_tail_is_a_bad_answer", t_a_missing_blob_or_short_tail_is_a_bad_answer})
