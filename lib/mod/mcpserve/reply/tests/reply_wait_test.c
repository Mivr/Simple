#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char unknown_text[] = "The server did not finish this call in time. Whether it took effect is unknown; check "
                                   "before trying again.";
static const menu_oracle_mode unknown = {MENU_ORACLE_ADMIT, 1, {0}, unknown_text};

static void quiet_ticks(ctest_t *test, uint32_t count) {
    for (uint32_t tick = 0; tick < count; tick++) {
        CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
        CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    }
}

static void check_unknown_outcome(ctest_t *test, uint64_t conn, const bench_pending *spec) {
    mcp_in_t request = reply_bench_request(spec, core_str_from_cstr(add_body));
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_same_answer(conn, &request, &unknown));
    CHECK(test, reply_bench_call_of(conn) == NULL);
}

static void t_a_reply_at_100_seconds_counted_by_ticks(ctest_t *test) {
    bench_pending spec = reply_bench_sent(51);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    quiet_ticks(test, BENCH_WAIT_S);
    CHECK_EQ_U64(test, reply_bench_call_of(51)->left_s, 1);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    check_unknown_outcome(test, 51, &spec);
    quiet_ticks(test, 2);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    bench_pending sent = reply_bench_sent(51);
    bench_pending parked = bench_parked(52);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&sent), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_open_call(&parked), EVTEST_OK);
    quiet_ticks(test, BENCH_WAIT_S);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
    CHECK(test, reply_bench_same_answer(51, &(mcp_in_t){{NULL, 0}, {NULL, 0}, {NULL, 0}, core_str_from_cstr(add_body)}, &unknown));
    CHECK(test, reply_bench_same_answer(52, &(mcp_in_t){{NULL, 0}, {NULL, 0}, {NULL, 0}, core_str_from_cstr(add_body)}, &unknown));
    CHECK_EQ_U64(test, reply_bench_used(), 0);
}

static void t_a_wait_ends_with_the_peer_gone_and_no_http_closed(ctest_t *test) {
    bench_pending spec = reply_bench_sent(53);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    quiet_ticks(test, 40);
    CHECK_EQ_U64(test, reply_bench_used(), 1);
    quiet_ticks(test, 60);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    check_unknown_outcome(test, 53, &spec);
}

static void t_a_call_whose_peer_closed_is_not_answered(ctest_t *test) {
    bench_pending spec = reply_bench_sent(54);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    CHECK_EQ_I64(test, bench_closed(54), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_used(), 0);
    quiet_ticks(test, BENCH_WAIT_S + 2);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    bench_pending sent = reply_bench_sent(55);
    bench_pending parked = bench_parked(56);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&sent), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_open_call(&parked), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(reply_bench_kit(), 2, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_used(), 0);
    CHECK_EQ_U64(test, reply_bench_calls()->starts, 2);
    CHECK_EQ_I64(test, bench_reply(55, "late", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    quiet_ticks(test, BENCH_WAIT_S + 2);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    bench_pending spec = reply_bench_sent(57);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    quiet_ticks(test, BENCH_WAIT_S);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    check_unknown_outcome(test, 57, &spec);
    CHECK_EQ_I64(test, bench_reply(57, "too late", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    quiet_ticks(test, 2);
}

static void t_a_tick_answers_every_call_that_ends(ctest_t *test) {
    CHECK(test, reply_bench_open());
    for (uint64_t conn = 61; conn < 65; conn++) {
        bench_pending spec = conn % 2u == 0u ? reply_bench_sent(conn) : bench_parked(conn);
        CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    }
    CHECK_EQ_U64(test, reply_bench_used(), 4);
    quiet_ticks(test, BENCH_WAIT_S);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 4);
    CHECK_EQ_U64(test, reply_bench_used(), 0);
}

static void t_a_call_opened_later_keeps_its_own_count(ctest_t *test) {
    bench_pending first = reply_bench_sent(71);
    bench_pending second = reply_bench_sent(72);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&first), EVTEST_OK);
    quiet_ticks(test, 30);
    CHECK_EQ_I64(test, reply_bench_open_call(&second), EVTEST_OK);
    quiet_ticks(test, 70);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_call_of(71) == NULL);
    CHECK_EQ_U64(test, reply_bench_call_of(72)->left_s, 30);
    quiet_ticks(test, 29);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_call_of(72) == NULL);
}

CTEST_SUITE("reply_wait", {"a_reply_at_100_seconds_counted_by_ticks", t_a_reply_at_100_seconds_counted_by_ticks},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"a_wait_ends_with_the_peer_gone_and_no_http_closed", t_a_wait_ends_with_the_peer_gone_and_no_http_closed},
            {"a_call_whose_peer_closed_is_not_answered", t_a_call_whose_peer_closed_is_not_answered},
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"a_tick_answers_every_call_that_ends", t_a_tick_answers_every_call_that_ends},
            {"a_call_opened_later_keeps_its_own_count", t_a_call_opened_later_keeps_its_own_count})
