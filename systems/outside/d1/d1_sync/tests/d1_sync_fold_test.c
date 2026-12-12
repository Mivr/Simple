#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

static d1_sync_sync image;
static d1_sync_sync before;

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static bool unchanged(void) {
    return memcmp(&before, state(), sizeof before) == 0;
}

static const d1_sync_stream *stream(uint8_t which) {
    return &state()->stream[which];
}

static bool end_call(uint32_t call, uint16_t operation) {
    d1_ended ended = d1_sync_bench_ending(OUTCALL_OUTCOME_OK, HTTP_OK, 0, NULL);
    ended.call = call;
    ended.operation = operation;
    ended.done[0] = D1_DONE_ROWS;
    return d1_sync_bench_fold(D1_ENDED, &ended, sizeof ended, false) == EVTEST_OK;
}

static void t_started_takes_the_call(ctest_t *test) {
    d1_arg_page arg = bench_page_arg(0, D1_PAGE_GAPS_OK);
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.stream[D1_SYNC_STREAM_EVENTS].pages = 3;
    image.stream[D1_SYNC_STREAM_EVENTS].skipped = 2;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_EVENTS, &arg));
    CHECK_EQ_U64(test, state()->call, 1);
    CHECK_EQ_U64(test, state()->operation, D1_OP_EVENTS);
    CHECK(test, memcmp(state()->arg, &arg, sizeof arg) == 0);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_CALL], D1_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_HOLD], D1_SYNC_CALL_COST_S);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->going, D1_SYNC_GOING_PAGES);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->pages, 0);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->skipped, 0);
    CHECK(test, memcmp(stream(D1_SYNC_STREAM_EVENTS)->next, &arg, sizeof arg) == 0);
}

static void t_started_of_a_later_page_keeps_the_counts(ctest_t *test) {
    d1_arg_page arg = bench_page_arg(2, D1_PAGE_GAPS_OK);
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.stream[D1_SYNC_STREAM_RESV_ALL].pages = 2;
    image.stream[D1_SYNC_STREAM_RESV_ALL].skipped = 4;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_RESV_ALL, &arg));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_ALL)->pages, 2);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_ALL)->skipped, 4);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_ALL)->going, D1_SYNC_GOING_PAGES);
}

static void t_started_from_the_table_start_marks_a_whole_table_pull(ctest_t *test) {
    d1_arg_changed whole = bench_changed_arg(0, 0), recent = bench_changed_arg(5000, 0);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_RESV_CHANGED, &whole));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_CHANGED)->going, D1_SYNC_GOING_WHOLE_TABLE);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_RESV_CHANGED, &recent));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_CHANGED)->going, D1_SYNC_GOING_PAGES);
}

static void t_started_of_the_missing_check_starts_at_the_lowest_id(ctest_t *test) {
    d1_arg_missing arg;
    memset(&arg, 0, sizeof arg);
    arg.from_lowest = 1;
    arg.count = 3;
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.stream[D1_SYNC_STREAM_RESV_MISSING].pages = 7;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_RESV_MISSING, &arg));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_MISSING)->pages, 0);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_MISSING)->going, D1_SYNC_GOING_PAGES);
}

static void t_started_check_and_push_take_the_change(ctest_t *test) {
    d1_arg_change arg = bench_change_arg(9, 2);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_CHECK, &arg));
    CHECK_EQ_U64(test, state()->push_change, 9);
    CHECK_EQ_U64(test, state()->push_rounds, 2);
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_PUSH, &arg));
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_PUSH);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], 0);
}

static void t_the_bucket_advances_from_the_later_of_itself_and_now(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.left_s[D1_SYNC_COUNT_HOLD] = 50;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_SERIES, NULL));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_HOLD], 50 + D1_SYNC_CALL_COST_S);
    CHECK_EQ_U64(test, state()->fresh & (1u << D1_SYNC_COUNT_HOLD), 0);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_SERIES, NULL));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_HOLD], D1_SYNC_CALL_COST_S);
}

static void t_ended_of_the_call_ends_it(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_SERIES, NULL));
    CHECK(test, end_call(1, D1_OP_SERIES));
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->call, 1);
    CHECK_EQ_U64(test, state()->configured, 1);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_SERIES)->going, D1_SYNC_GOING_NO);
}

static void t_ended_of_another_call_or_op_is_ignored(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_SERIES, NULL));
    before = *state();
    CHECK(test, end_call(2, D1_OP_SERIES) && unchanged());
    CHECK(test, end_call(1, D1_OP_EVENTS) && unchanged());
    CHECK(test, end_call(1, D1_OP_SERIES));
    before = *state();
    CHECK(test, end_call(1, D1_OP_SERIES) && unchanged());
}

static void t_wake_makes_everything_due_and_twice_is_once(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    for (uint32_t count = 0; count < D1_SYNC_COUNTS; count++) image.left_s[count] = 100;
    image.not_configured = 1;
    CHECK(test, d1_sync_bench_preset(&image) && d1_sync_bench_run_wanted(SYNC_ADAPTER_D1));
    for (uint32_t stream_at = 0; stream_at < D1_SYNC_STREAMS; stream_at++) {
        CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_DUE + stream_at], 0);
    }
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], 0);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], 0);
    CHECK_EQ_U64(test, state()->not_configured, 0);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_HOLD], 100);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_CALL], 100);
    before = *state();
    CHECK(test, d1_sync_bench_run_wanted(SYNC_ADAPTER_D1) && unchanged());
}

static void t_the_fold_ignores_foreign_and_unknown_records(ctest_t *test) {
    d1_started started = {.call = 4, .operation = D1_OP_PUSH + 1u};
    CHECK(test, d1_sync_bench_reset());
    before = *state();
    CHECK(test, d1_sync_bench_run_wanted(SYNC_ADAPTER_ICASH) && d1_sync_bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_I64(test, d1_sync_bench_fold(D1_STARTED, &started, sizeof started, true), EVTEST_OK);
    CHECK(test, bench_unsure(BENCH_CHANGE));
    CHECK_EQ_U64(test, unchanged(), 1);
}

static void t_a_started_while_a_call_is_open_is_ignored(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_EVENTS, NULL));
    before = *state();
    CHECK(test, d1_sync_bench_started(9, D1_OP_SERIES, NULL));
    CHECK_EQ_U64(test, unchanged(), 1);
}

static void t_a_restart_keeps_the_open_call_and_the_book_only(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.streak = 3;
    image.configured = 1;
    image.cursor_ms = 9000;
    image.book[2] = (d1_sync_sent){.seq = 70, .change = 4, .operation = D1_OP_CHECK, .open = 1};
    image.book_next = 3;
    CHECK(test, d1_sync_bench_preset(&image) && bench_open_call(D1_OP_SERIES, NULL));
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    memset(&image, 0, sizeof image);
    image.call = 1;
    image.operation = D1_OP_SERIES;
    image.left_s[D1_SYNC_COUNT_CALL] = D1_SYNC_GIVE_UP_S;
    image.fresh = 1u << D1_SYNC_COUNT_CALL;
    image.book[2] = (d1_sync_sent){.seq = 70, .change = 4, .operation = D1_OP_CHECK, .open = 1};
    image.book_next = 3;
    image.wake_s = 1;
    CHECK(test, memcmp(state(), &image, sizeof image) == 0);
}

CTEST_SUITE("d1_sync_fold", {"started_takes_the_call", t_started_takes_the_call},
            {"started_of_a_later_page_keeps_the_counts", t_started_of_a_later_page_keeps_the_counts},
            {"started_from_the_table_start_marks_a_whole_table_pull",
             t_started_from_the_table_start_marks_a_whole_table_pull},
            {"started_of_the_missing_check_starts_at_the_lowest_id",
             t_started_of_the_missing_check_starts_at_the_lowest_id},
            {"started_check_and_push_take_the_change", t_started_check_and_push_take_the_change},
            {"the_bucket_advances_from_the_later_of_itself_and_now",
             t_the_bucket_advances_from_the_later_of_itself_and_now},
            {"ended_of_the_call_ends_it", t_ended_of_the_call_ends_it},
            {"ended_of_another_call_or_op_is_ignored", t_ended_of_another_call_or_op_is_ignored},
            {"wake_makes_everything_due_and_twice_is_once", t_wake_makes_everything_due_and_twice_is_once},
            {"the_fold_ignores_foreign_and_unknown_records", t_the_fold_ignores_foreign_and_unknown_records},
            {"a_started_while_a_call_is_open_is_ignored", t_a_started_while_a_call_is_open_is_ignored},
            {"a_restart_keeps_the_open_call_and_the_book_only", t_a_restart_keeps_the_open_call_and_the_book_only})
