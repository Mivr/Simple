#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char member_email[] = "member@example.test";
static const char stranger_email[] = "stranger@example.test";

static uint32_t wakes(void) {
    return evtest_wake_count(&mcpserve_bench_kit()->bench);
}

static uint32_t wake_after(void) {
    evtest_wake_record wake;
    memset(&wake, 0, sizeof wake);
    if (!evtest_wake(&mcpserve_bench_kit()->bench, 0, &wake)) return 0;
    return wake.after_s;
}

static evtest_rc route_back(uint64_t origin_seq) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.at_seq = 9000;
    refused.origin_seq = origin_seq;
    refused.reason = 1;
    refused.origin_system = BENCH_FRONT;
    return mcpserve_bench_route(&refused);
}

static void t_a_call_opened_posts_1_unless_wake_s_is_1(ctest_t *test) {
    bench_http first = mcpserve_bench_call(81, member_email, ping_body);
    bench_http second = mcpserve_bench_call(82, member_email, ping_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&first), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, wake_after(), 1);
    CHECK_EQ_U64(test, bench_calls()->wake_s, 1);
    CHECK_EQ_I64(test, bench_step_http(&second), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 2);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_a_known_that_sends_every_parked_call_posts_no_wake(ctest_t *test) {
    bench_http first = mcpserve_bench_call(83, stranger_email, ping_body);
    bench_http second = mcpserve_bench_call(84, stranger_email, ping_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_step_http(&first), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&second), EVTEST_OK);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, mcpserve_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, wake_after(), 100);
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, bench_known(83, 9, stranger_email), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(83)->pending.state, MCPSERVE_SENT);
    CHECK_EQ_U64(test, bench_call_of(84)->pending.state, MCPSERVE_SENT);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_a_routed_refused_call_posts_1(ctest_t *test) {
    bench_http http = mcpserve_bench_call(85, member_email, ping_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, mcpserve_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, wake_after(), 100);
    CHECK_EQ_I64(test, route_back(9999), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, route_back(bench_call_of(85)->envelope_seq), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(85)->refused, 1);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, wake_after(), 1);
}

static void t_a_held_call_closed_by_timeout_is_counted(ctest_t *test) {
    bench_http http = mcpserve_bench_call(86, member_email, ping_body);
    http_closed closed = {.conn = 86, .reason = HTTP_CLOSED_TIMEOUT};
    http_closed again = {.conn = 86, .reason = HTTP_CLOSED_TIMEOUT};
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_at(BENCH_CLOSED, &closed, sizeof closed, mcpserve_bench_time()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 0);
    CHECK_EQ_U64(test, bench_calls()->held_timeouts, 1);
    CHECK_EQ_I64(test, bench_step_at(BENCH_CLOSED, &again, sizeof again, mcpserve_bench_time()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_calls()->held_timeouts, 1);
}

CTEST_SUITE("mcpserve_wake",
            {"a_call_opened_posts_1_unless_wake_s_is_1", t_a_call_opened_posts_1_unless_wake_s_is_1},
            {"a_known_that_sends_every_parked_call_posts_no_wake", t_a_known_that_sends_every_parked_call_posts_no_wake},
            {"a_routed_refused_call_posts_1", t_a_routed_refused_call_posts_1},
            {"a_held_call_closed_by_timeout_is_counted", t_a_held_call_closed_by_timeout_is_counted})
