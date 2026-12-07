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
static const menu_oracle_mode failing = {MENU_ORACLE_FAIL, 0, {0}, NULL};
static reply_calls before;

static void open_with(ctest_t *test, const bench_pending *spec) {
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(spec), EVTEST_OK);
}

static void check_refused_alone(ctest_t *test) {
    ev_head head;
    CHECK_EQ_U64(test, reply_bench_outputs(), 1);
    CHECK(test, evtest_output(&reply_bench_kit()->bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
}

static void check_answer(ctest_t *test, const bench_pending *spec, const menu_oracle_mode *mode) {
    mcp_in_t request = reply_bench_request(spec, core_str_from_cstr(add_body));
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_same_answer(spec->conn, &request, mode));
    CHECK(test, reply_bench_call_of(spec->conn) == NULL);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    bench_pending spec = reply_bench_sent(111);
    open_with(test, &spec);
    CHECK_EQ_I64(test, bench_ticks(BENCH_WAIT_S), EVTEST_OK);
    memcpy(&before, reply_bench_calls(), sizeof before);
    reply_bench_refuse(BENCH_REFUSE_SEND);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_U64(test, reply_bench_call_of(111)->left_s, 0);
    CHECK_EQ_U64(test, reply_bench_call_of(111)->used, before.calls[0].used);
    reply_bench_refuse(0);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    check_answer(test, &spec, &unknown);
}

static void t_a_refused_reply_is_answered_when_it_comes_again(ctest_t *test) {
    bench_pending spec = reply_bench_sent(112);
    menu_oracle_mode plain = {MENU_ORACLE_ADMIT, 0, {0}, "Added."};
    open_with(test, &spec);
    memcpy(&before, reply_bench_calls(), sizeof before);
    reply_bench_refuse(BENCH_REFUSE_SEND);
    CHECK_EQ_I64(test, bench_reply(112, "Added.", 0), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_MEM(test, reply_bench_calls(), sizeof before, &before, sizeof before);
    reply_bench_refuse(0);
    CHECK_EQ_I64(test, bench_reply(112, "Added.", 0), EVTEST_OK);
    check_answer(test, &spec, &plain);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    bench_pending sent = reply_bench_sent(113);
    bench_pending parked = bench_parked(114);
    open_with(test, &sent);
    CHECK_EQ_I64(test, reply_bench_open_call(&parked), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_refused(reply_bench_call_of(113)->envelope_seq, 1), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_refused(reply_bench_call_of(114)->ask_seq, 1), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 2);
    CHECK_EQ_U64(test, reply_bench_used(), 0);
}

static void t_a_refusal_answers_with_todays_internal_failure(ctest_t *test) {
    bench_pending spec = reply_bench_sent(115);
    const uint8_t reasons[] = {0, 1, 7, UINT8_MAX};
    for (uint32_t pick = 0; pick < sizeof reasons; pick++) {
        open_with(test, &spec);
        CHECK_EQ_I64(test, reply_bench_refused(reply_bench_call_of(115)->envelope_seq, reasons[pick]), EVTEST_OK);
        CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
        check_answer(test, &spec, &failing);
    }
}

static void t_a_reply_to_a_refused_call_changes_nothing(ctest_t *test) {
    bench_pending spec = reply_bench_sent(116);
    open_with(test, &spec);
    CHECK_EQ_I64(test, reply_bench_refused(reply_bench_call_of(116)->envelope_seq, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_reply(116, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    check_answer(test, &spec, &failing);
}

static void t_a_refusal_of_another_step_marks_nothing(ctest_t *test) {
    bench_pending spec = reply_bench_sent(117);
    open_with(test, &spec);
    CHECK_EQ_I64(test, reply_bench_refused(0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_refused(reply_bench_call_of(117)->envelope_seq + 1000u, 1), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_refused(reply_bench_call_of(117)->opened_seq, 1), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_U64(test, reply_bench_call_of(117)->refused, 0);
}

CTEST_SUITE("reply_refused",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_reply_is_answered_when_it_comes_again", t_a_refused_reply_is_answered_when_it_comes_again},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_answers_with_todays_internal_failure", t_a_refusal_answers_with_todays_internal_failure},
            {"a_reply_to_a_refused_call_changes_nothing", t_a_reply_to_a_refused_call_changes_nothing},
            {"a_refusal_of_another_step_marks_nothing", t_a_refusal_of_another_step_marks_nothing})
