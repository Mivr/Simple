#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { WAIT_TICKS = 60, TOOLS = 3 };

static void check_tools(ctest_t *test, uint32_t count) {
    CHECK_EQ_U64(test, bench_sent(), count);
    for (uint32_t nth = 0; nth < count; nth++) CHECK(test, bench_row_matches(nth, DECLARE_TOOL, (uint16_t)nth));
}

static void t_the_start_sends_the_rows_of_the_table(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    check_tools(test, TOOLS);
}

static void t_declare_rows_writes_its_own_address(ctest_t *test) {
    const call_address own = {5, 3};
    declare_row row;
    CHECK(test, declare_bench_open(BENCH_SMALL, own));
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
    for (uint32_t nth = 0; nth < TOOLS; nth++) {
        CHECK(test, bench_sent_row(nth, &row, NULL));
        CHECK_EQ_U64(test, row.address.system, 5);
        CHECK_EQ_U64(test, row.address.slot, 3);
    }
}

static void t_a_start_sends_at_most_eight_rows(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_MANY));
    check_tools(test, DECLARE_SEND_MAX);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), DECLARE_SEND_MAX);
    CHECK(test, bench_row_is(0, DECLARE_TOOL, 8));
    CHECK(test, bench_row_is(7, DECLARE_TOOL, 15));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), BENCH_MANY_TOOLS - 2u * DECLARE_SEND_MAX);
    CHECK(test, bench_row_is(0, DECLARE_TOOL, 16));
    CHECK(test, bench_silent(1));
}

static void t_a_table_with_every_kind_sends_the_kinds_in_order(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_FRONT));
    CHECK_EQ_U64(test, bench_sent(), 6);
    CHECK(test, bench_row_matches(0, DECLARE_ENDPOINT, 0));
    CHECK(test, bench_row_matches(1, DECLARE_SERVER, 0));
    CHECK(test, bench_row_matches(2, DECLARE_TOOL, 0));
    CHECK(test, bench_row_matches(3, DECLARE_TOOL, 1));
    CHECK(test, bench_row_matches(4, DECLARE_FAMILY, 0));
    CHECK(test, bench_row_matches(5, DECLARE_ACTION, 0));
}

static void t_endpoint_and_server_rows_go_in_the_first_batch(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_WIDE));
    CHECK_EQ_U64(test, bench_sent(), DECLARE_SEND_MAX);
    CHECK(test, bench_row_matches(0, DECLARE_ENDPOINT, 0));
    CHECK(test, bench_row_matches(1, DECLARE_SERVER, 0));
    CHECK(test, bench_row_matches(2, DECLARE_TOOL, 0));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK(test, bench_row_is(0, DECLARE_TOOL, 6));
}

static void t_a_row_sent_is_not_sent_again_within_its_wait(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_silent(WAIT_TICKS));
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 1);
}

static void t_a_row_whose_verdict_was_lost_is_sent_again(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(0, &row, &first));
    CHECK(test, bench_silent(WAIT_TICKS));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    check_tools(test, TOOLS);
    CHECK(test, bench_sent_row(0, &row, &second));
    CHECK(test, second > first);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seq, second);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, WAIT_TICKS);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->fresh, 1);
}

static void t_a_row_sent_again_waits_its_sixty_seconds_again(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_silent(WAIT_TICKS));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
    CHECK(test, bench_silent(WAIT_TICKS));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_row_with_a_verdict_is_not_sent_again(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 0, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 1, ENDPOINTS_NAME_TAKEN), EVTEST_OK);
    CHECK(test, bench_silent(WAIT_TICKS));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 1);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, 2));
}

static void t_a_row_the_view_cannot_write_is_never_sent(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_BAD));
    CHECK_EQ_U64(test, bench_sent(), 1);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, 0));
    CHECK(test, bench_silent(WAIT_TICKS));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 1);
    CHECK(test, bench_row_is(0, DECLARE_TOOL, 0));
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->sent, 0);
}

CTEST_SUITE("declare_send",
            {"the_start_sends_the_rows_of_the_table", t_the_start_sends_the_rows_of_the_table},
            {"declare_rows_writes_its_own_address", t_declare_rows_writes_its_own_address},
            {"a_start_sends_at_most_eight_rows", t_a_start_sends_at_most_eight_rows},
            {"a_table_with_every_kind_sends_the_kinds_in_order", t_a_table_with_every_kind_sends_the_kinds_in_order},
            {"endpoint_and_server_rows_go_in_the_first_batch", t_endpoint_and_server_rows_go_in_the_first_batch},
            {"a_row_sent_is_not_sent_again_within_its_wait", t_a_row_sent_is_not_sent_again_within_its_wait},
            {"a_row_whose_verdict_was_lost_is_sent_again", t_a_row_whose_verdict_was_lost_is_sent_again},
            {"a_row_sent_again_waits_its_sixty_seconds_again", t_a_row_sent_again_waits_its_sixty_seconds_again},
            {"a_row_with_a_verdict_is_not_sent_again", t_a_row_with_a_verdict_is_not_sent_again},
            {"a_row_the_view_cannot_write_is_never_sent", t_a_row_the_view_cannot_write_is_never_sent})
