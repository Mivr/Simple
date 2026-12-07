#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char member_email[] = "member@example.test";
static const char stranger_email[] = "stranger@example.test";
static mcpserve_calls before;

static void open_bench(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
}

static void check_refused_alone(ctest_t *test) {
    ev_head head;
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 1);
    CHECK(test, evtest_output(&mcpserve_bench_kit()->bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_MEM(test, bench_calls(), sizeof before, &before, sizeof before);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    bench_http http = mcpserve_bench_call(81, member_email, ping_body);
    open_bench(test);
    memcpy(&before, bench_calls(), sizeof before);
    mcpserve_bench_refuse(BENCH_REFUSE_PENDING);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_REFUSED);
    check_refused_alone(test);
    mcpserve_bench_refuse(0);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1), 1);
    CHECK_EQ_U64(test, bench_call_of(81)->pending.state, MCPSERVE_SENT);
}

static void t_a_refused_ask_leaves_the_call_unparked(ctest_t *test) {
    bench_http http = mcpserve_bench_call(82, stranger_email, ping_body);
    open_bench(test);
    memcpy(&before, bench_calls(), sizeof before);
    mcpserve_bench_refuse(BENCH_REFUSE_ASK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_REFUSED);
    check_refused_alone(test);
    mcpserve_bench_refuse(0);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 1);
    CHECK_EQ_U64(test, bench_call_of(82)->pending.state, MCPSERVE_PARKED);
}

static void t_a_refused_resume_is_done_again_at_the_next_tick(ctest_t *test) {
    bench_http http = mcpserve_bench_call(83, stranger_email, ping_body);
    open_bench(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    memcpy(&before, bench_calls(), sizeof before);
    mcpserve_bench_refuse(BENCH_REFUSE_RESUMED);
    CHECK_EQ_I64(test, bench_known(83, 9, stranger_email), EVTEST_REFUSED);
    check_refused_alone(test);
    mcpserve_bench_refuse(0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1), 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 1);
    CHECK_EQ_U64(test, bench_call_of(83)->person, 9);
}

static void t_a_call_ending_at_this_tick_is_not_resumed(ctest_t *test) {
    bench_http http = mcpserve_bench_call(84, stranger_email, ping_body);
    open_bench(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    mcpserve_bench_refuse(BENCH_REFUSE_RESUMED);
    CHECK_EQ_I64(test, bench_known(84, 9, stranger_email), EVTEST_REFUSED);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_call_of(84)->fresh, 0);
    mcpserve_bench_refuse(0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(MCPSERVE_WAIT_S, bench_t0 + 2 * BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_call_of(84)->left_s, 0);
}

static evtest_rc route_back(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.at_seq = 9000;
    refused.origin_seq = origin_seq;
    refused.reason = 1;
    refused.origin_system = origin_system;
    return mcpserve_bench_fold(EV_KIND_STEP_REFUSED, &refused, sizeof refused);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    bench_http http = mcpserve_bench_call(85, member_email, ping_body);
    open_bench(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_I64(test, route_back(bench_call_of(85)->envelope_seq, BENCH_FRONT), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(85)->refused, 1);
    http = mcpserve_bench_call(86, stranger_email, ping_body);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    http = mcpserve_bench_call(87, stranger_email, ping_body);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_I64(test, route_back(bench_call_of(86)->ask_seq, BENCH_FRONT), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(86)->refused, 1);
    CHECK_EQ_U64(test, bench_call_of(87)->refused, 1);
    CHECK_EQ_I64(test, bench_known(86, 9, stranger_email), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_used(), 3);
}

static void t_a_refusal_of_a_step_of_its_own_marks_nothing(ctest_t *test) {
    bench_http http = mcpserve_bench_call(88, member_email, ping_body);
    open_bench(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    memcpy(&before, bench_calls(), sizeof before);
    CHECK_EQ_I64(test, route_back(0, 0), EVTEST_OK);
    CHECK_EQ_I64(test, route_back(bench_call_of(88)->envelope_seq + 1000u, BENCH_FRONT), EVTEST_OK);
    CHECK_EQ_I64(test, route_back(bench_call_of(88)->opened_seq, BENCH_FRONT), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_calls(), sizeof before, &before, sizeof before);
}

static void t_a_late_refusal_of_an_ask_leaves_a_resumed_call_alone(ctest_t *test) {
    bench_http http = mcpserve_bench_call(89, stranger_email, ping_body);
    uint64_t ask_seq = 0;
    open_bench(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    ask_seq = bench_call_of(89)->ask_seq;
    CHECK_EQ_I64(test, bench_known(89, 9, stranger_email), EVTEST_OK);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(89)->pending.state, MCPSERVE_SENT);
    memcpy(&before, bench_calls(), sizeof before);
    CHECK_EQ_I64(test, route_back(ask_seq, BENCH_FRONT), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(89)->refused, 0);
    CHECK_EQ_MEM(test, bench_calls(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("mcpserve_refused",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_ask_leaves_the_call_unparked", t_a_refused_ask_leaves_the_call_unparked},
            {"a_refused_resume_is_done_again_at_the_next_tick", t_a_refused_resume_is_done_again_at_the_next_tick},
            {"a_call_ending_at_this_tick_is_not_resumed", t_a_call_ending_at_this_tick_is_not_resumed},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_of_a_step_of_its_own_marks_nothing", t_a_refusal_of_a_step_of_its_own_marks_nothing},
            {"a_late_refusal_of_an_ask_leaves_a_resumed_call_alone", t_a_late_refusal_of_an_ask_leaves_a_resumed_call_alone})
