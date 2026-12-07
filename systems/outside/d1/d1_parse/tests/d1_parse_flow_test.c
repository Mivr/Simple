#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { DRIVER_OUTCOMES = 10, RETRY_SECONDS = 120, OTHER_SYSTEM = 7 };

static const char series_prefix[] = "3a3a3a3a-0000-4000-8000-00000000";

static d1_arg_page page_arg(void) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    return arg;
}

static core_str_t series_body(size_t count) {
    static fx_row rows[D1_PARSE_SERIES_PAGE];
    for (size_t place = 0; place < count; place++) {
        rows[place] = fx_series_row(fx_quoted(fx_numbered_id(series_prefix, place + 1)), "\"Серия\"");
    }
    return fx_answer(rows, count);
}

static void t_driver_outcomes_map_without_reading_the_body(ctest_t *test) {
    const uint8_t want[DRIVER_OUTCOMES] = {
        OUTCALL_OUTCOME_OK,          OUTCALL_OUTCOME_UNREACHABLE,    OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT,
        OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_BAD_ANSWER,     OUTCALL_OUTCOME_NOT_CONFIGURED,
        OUTCALL_OUTCOME_LIMITED,     OUTCALL_OUTCOME_TOO_LARGE,      OUTCALL_OUTCOME_UNKNOWN};
    d1_arg_page arg = page_arg();
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    for (uint8_t outcome = 1; outcome < DRIVER_OUTCOMES; outcome++) {
        outcall_answered fixed;
        d1_parse_bench_forget();
        CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
        fixed = d1_parse_bench_answered_of(BENCH_HTTP_OK);
        fixed.outcome = outcome;
        fixed.exchanged = outcome % 2;
        fixed.retry_after_s = RETRY_SECONDS;
        CHECK_EQ_I64(test, d1_parse_bench_answered(&fixed, series_body(1)), EVTEST_OK);
        CHECK(test, bench_result(&result));
        CHECK_EQ_U64(test, result.outcome, want[outcome]);
        CHECK_EQ_U64(test, result.exchanged, outcome % 2);
        CHECK_EQ_U64(test, result.retry_after_s, RETRY_SECONDS);
        CHECK_EQ_U64(test, bench_total(), 1);
    }
}

static void t_unknown_push_goes_to_check(ctest_t *test) {
    d1_arg_change arg;
    outcall_answered fixed;
    outcall_result result;
    outcall_done lost;
    CHECK(test, d1_parse_bench_open());
    memset(&arg, 0, sizeof arg);
    arg.kind = RESERVATIONS_KIND_CANCEL;
    CHECK(test, d1_parse_bench_go(D1_OP_PUSH, &arg) != 0);
    fixed = d1_parse_bench_answered_of(0);
    fixed.outcome = D1_PARSE_DRIVER_AGAIN;
    CHECK_EQ_I64(test, d1_parse_bench_answered(&fixed, fx_text("")), EVTEST_OK);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    d1_parse_bench_forget();
    CHECK(test, d1_parse_bench_go(D1_OP_PUSH, &arg) != 0);
    memset(&lost, 0, sizeof lost);
    lost.call = BENCH_CALL;
    lost.service = BENCH_SERVICE;
    lost.operation = D1_OP_PUSH;
    lost.outcome = OUTCALL_OUTCOME_LOST;
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_OUTCALL_DONE, &lost, sizeof lost, true), EVTEST_OK);
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, fx_text("{\"success\":true}")), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(bench_last_go() + 1, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
}

static void t_an_answer_is_read_once_and_only_for_its_go(ctest_t *test) {
    d1_arg_page arg = page_arg();
    outcall_answered fixed;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, series_body(1)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
    CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
    fixed = d1_parse_bench_answered_of(BENCH_HTTP_OK);
    fixed.go_seq = bench_last_go() + 100;
    CHECK_EQ_I64(test, d1_parse_bench_answered(&fixed, series_body(1)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, series_body(1)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(D1_OUTCALL_RESULT), 1);
    CHECK_EQ_I64(test, d1_parse_bench_answer(BENCH_HTTP_OK, series_body(1)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(D1_OUTCALL_RESULT), 1);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->calls[0].answered, 1);
}

static void t_a_refold_rebuilds_the_walk_from_the_records(ctest_t *test) {
    static d1_parse_walk before;
    d1_arg_page arg = page_arg();
    CHECK(test, d1_parse_bench_open());
    CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_answer_blob(BENCH_HTTP_OK, series_body(D1_PARSE_SERIES_PAGE)), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 1);
    before = *d1_parse_bench_walk();
    CHECK_EQ_I64(test, evtest_kit_refold(d1_parse_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, d1_parse_bench_walk(), sizeof before, &before, sizeof before);
}

static void t_a_walk_open_at_a_restart_is_dropped(ctest_t *test) {
    d1_arg_page arg = page_arg();
    CHECK(test, d1_parse_bench_open());
    CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_answer_blob(BENCH_HTTP_OK, series_body(D1_PARSE_SERIES_PAGE)), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 1);
    CHECK_EQ_I64(test, evtest_kit_start(d1_parse_bench_kit(), 2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 0);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->calls[0].go_seq, 0);
    d1_parse_bench_forget();
    CHECK_EQ_I64(test, d1_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_total(), 0);
}

static void t_each_tick_reads_one_slice_in_a_parse_slice_step(ctest_t *test) {
    d1_arg_page arg = page_arg();
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_answer_blob(BENCH_HTTP_OK, series_body(D1_PARSE_SERIES_PAGE)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(D1_PARSE_NEXT), 1);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SLICE_ROWS);
    CHECK_EQ_I64(test, d1_parse_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(D1_PARSE_SLICE), 1);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), 2 * D1_PARSE_SLICE_ROWS);
    CHECK_EQ_U64(test, bench_ticks_until_result(D1_PARSE_SLICES_MAX), 2);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(D1_PARSE_SLICE), 3);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SERIES_PAGE);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 0);
}

static void t_an_answer_to_an_earlier_go_in_the_table_is_read(ctest_t *test) {
    d1_arg_page arg = page_arg();
    outcall_answered fixed;
    outcall_result result;
    CHECK(test, d1_parse_bench_open());
    CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
    fixed = d1_parse_bench_answered_of(BENCH_HTTP_OK);
    CHECK(test, d1_parse_bench_go(D1_OP_EVENTS, &arg) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_answered(&fixed, series_body(1)), EVTEST_OK);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.go_seq, fixed.go_seq);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), 1);
}

static uint64_t first_put_seq(void) {
    uint64_t seq = 0;
    (void)d1_parse_bench_record(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, 0, NULL, &seq);
    return seq;
}

static void t_a_routed_refusal_of_a_put_pulls_the_window_again_once(ctest_t *test) {
    d1_arg_page arg = page_arg();
    d1_pull_again again;
    uint64_t put;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_SERIES, &arg, BENCH_HTTP_OK, series_body(3)), OUTCALL_OUTCOME_OK);
    put = first_put_seq();
    CHECK(test, put != 0);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(put, OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_step_outputs(), 0);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_step_outputs(), 0);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(put, BENCH_SYSTEM), EVTEST_OK);
    memset(&again, 0, sizeof again);
    again.operation = D1_OP_SERIES;
    memcpy(again.arg, &arg, sizeof again.arg);
    CHECK(test, evtest_only_output(&d1_parse_bench_kit()->bench, &(evtest_expect){D1_PULL_AGAIN, sizeof again, &again}));
    CHECK_EQ_I64(test, d1_parse_bench_refusal(put + 1, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_step_outputs(), 0);
}

static void t_a_refusal_of_the_previous_walk_still_pulls_again(ctest_t *test) {
    d1_arg_page arg = page_arg();
    uint64_t put;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_SERIES, &arg, BENCH_HTTP_OK, series_body(2)), OUTCALL_OUTCOME_OK);
    put = first_put_seq();
    arg.page = 1;
    CHECK(test, d1_parse_bench_go(D1_OP_SERIES, &arg) != 0);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(put, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_step_outputs(), 1);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(bench_last_go(), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_step_outputs(), 0);
}

static void t_a_refused_check_put_pulls_nothing(ctest_t *test) {
    d1_arg_change arg;
    fx_row row;
    CHECK(test, d1_parse_bench_open());
    memset(&arg, 0, sizeof arg);
    arg.kind = RESERVATIONS_KIND_CANCEL;
    fx_id(fx_resv_one, arg.resv);
    row = fx_resv_row(fx_quoted(fx_resv_one));
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_CHECK, &arg, BENCH_HTTP_OK, fx_answer(&row, 1)), OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, d1_parse_bench_refusal(bench_last_go() + 2, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_step_outputs(), 0);
}

CTEST_SUITE("d1_parse_flow",
            {"driver_outcomes_map_without_reading_the_body", t_driver_outcomes_map_without_reading_the_body},
            {"unknown_push_goes_to_check", t_unknown_push_goes_to_check},
            {"an_answer_is_read_once_and_only_for_its_go", t_an_answer_is_read_once_and_only_for_its_go},
            {"a_refold_rebuilds_the_walk_from_the_records", t_a_refold_rebuilds_the_walk_from_the_records},
            {"a_walk_open_at_a_restart_is_dropped", t_a_walk_open_at_a_restart_is_dropped},
            {"each_tick_reads_one_slice_in_a_parse_slice_step", t_each_tick_reads_one_slice_in_a_parse_slice_step},
            {"an_answer_to_an_earlier_go_in_the_table_is_read", t_an_answer_to_an_earlier_go_in_the_table_is_read},
            {"a_routed_refusal_of_a_put_pulls_the_window_again_once",
             t_a_routed_refusal_of_a_put_pulls_the_window_again_once},
            {"a_refusal_of_the_previous_walk_still_pulls_again", t_a_refusal_of_the_previous_walk_still_pulls_again},
            {"a_refused_check_put_pulls_nothing", t_a_refused_check_put_pulls_nothing})
