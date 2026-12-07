#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const menu_oracle_mode failing = {MENU_ORACLE_FAIL, 0, {0}, NULL};
static const menu_oracle_mode plain = {MENU_ORACLE_ADMIT, 0, {0}, "Added."};
static unsigned char tail[BENCH_TAIL_ROOM];
static char text[32770];

static void open_sent(ctest_t *test, uint64_t conn) {
    bench_pending spec = reply_bench_sent(conn);
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
}

static void check_failure(ctest_t *test, uint64_t conn, const call_reply *fixed, uint32_t tail_bytes) {
    bench_pending spec = reply_bench_sent(conn);
    mcp_in_t request = reply_bench_request(&spec, core_str_from_cstr(add_body));
    reply_bench_store(true);
    CHECK_EQ_I64(test, bench_reply_raw(fixed, tail, tail_bytes), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_same_answer(conn, &request, &failing));
    CHECK(test, reply_bench_call_of(conn) == NULL);
}

static void t_a_reply_flag_not_known_is_answered_internal_failure(ctest_t *test) {
    const uint8_t flags[] = {2, 3, UINT8_MAX};
    for (uint32_t pick = 0; pick < sizeof flags; pick++) {
        call_reply fixed;
        uint32_t bytes = 0;
        open_sent(test, 91);
        bytes = bench_reply_tail(&(bench_text){"Added.", 91, 0, {0}}, &fixed, tail);
        fixed.is_error = flags[pick];
        check_failure(test, 91, &fixed, bytes);
        open_sent(test, 92);
        fixed.conn = 92;
        fixed.is_error = 0;
        fixed.overflow = flags[pick];
        check_failure(test, 92, &fixed, bytes);
    }
}

static void t_an_overflowing_reply_is_answered_internal_failure(ctest_t *test) {
    call_reply fixed;
    uint32_t bytes = 0;
    open_sent(test, 93);
    bytes = bench_reply_tail(&(bench_text){"Added.", 93, 0, {0}}, &fixed, tail);
    fixed.overflow = 1;
    check_failure(test, 93, &fixed, bytes);
}

static void t_a_text_above_the_cap_is_answered_internal_failure(ctest_t *test) {
    call_reply fixed;
    uint32_t bytes = 0;
    memset(text, 'x', 32768);
    open_sent(test, 94);
    bytes = bench_reply_tail(&(bench_text){text, 94, 0, {0}}, &fixed, tail);
    check_failure(test, 94, &fixed, bytes);
}

static void t_a_text_at_the_cap_is_answered_as_today(ctest_t *test) {
    bench_pending spec = reply_bench_sent(95);
    menu_oracle_mode largest = {MENU_ORACLE_ADMIT, 0, {0}, text};
    mcp_in_t request = reply_bench_request(&spec, core_str_from_cstr(add_body));
    memset(text, 'x', 32767);
    text[32767] = '\0';
    open_sent(test, 95);
    CHECK_EQ_I64(test, bench_reply(95, text, 0), EVTEST_OK);
    CHECK(test, reply_bench_same_answer(95, &request, &largest));
}

static void t_a_reply_with_rows_not_well_formed_is_answered_internal_failure(ctest_t *test) {
    call_reply fixed = {96, 0, 0, 1, 3};
    open_sent(test, 96);
    memset(tail, 0xff, 3);
    check_failure(test, 96, &fixed, 3);
}

static void t_a_reply_with_no_rows_is_answered_internal_failure(ctest_t *test) {
    call_reply fixed = {98, 0, 0, 0, 0};
    open_sent(test, 98);
    check_failure(test, 98, &fixed, 0);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    open_sent(test, 101);
    CHECK_EQ_I64(test, bench_reply(101, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK_EQ_I64(test, bench_reply(101, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_reply(101, "Different.", 1), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    bench_pending parked = bench_parked(103);
    open_sent(test, 102);
    CHECK_EQ_I64(test, reply_bench_open_call(&parked), EVTEST_OK);
    CHECK_EQ_I64(test, bench_reply(104, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_reply(103, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_reply(0, "Added.", 0), EVTEST_OK);
    CHECK_EQ_I64(test, bench_reply(UINT64_MAX, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_U64(test, reply_bench_used(), 2);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    open_sent(test, 105);
    CHECK_EQ_I64(test, reply_bench_send_last(105), EVTEST_OK);
    CHECK(test, reply_bench_call_of(105) == NULL);
    CHECK_EQ_I64(test, bench_reply(105, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
}

static void t_a_first_reply_for_a_seen_unanswered_request_is_answered(ctest_t *test) {
    bench_pending spec = reply_bench_sent(106);
    mcp_in_t request = reply_bench_request(&spec, core_str_from_cstr(add_body));
    open_sent(test, 106);
    CHECK_EQ_I64(test, bench_reply(107, "Other.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
    CHECK_EQ_I64(test, reply_bench_tick(0, reply_bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, bench_reply(106, "Added.", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_same_answer(106, &request, &plain));
    CHECK(test, reply_bench_call_of(106) == NULL);
}

CTEST_SUITE("reply_flag",
            {"a_reply_flag_not_known_is_answered_internal_failure", t_a_reply_flag_not_known_is_answered_internal_failure},
            {"an_overflowing_reply_is_answered_internal_failure", t_an_overflowing_reply_is_answered_internal_failure},
            {"a_text_above_the_cap_is_answered_internal_failure", t_a_text_above_the_cap_is_answered_internal_failure},
            {"a_text_at_the_cap_is_answered_as_today", t_a_text_at_the_cap_is_answered_as_today},
            {"a_reply_with_rows_not_well_formed_is_internal_failure", t_a_reply_with_rows_not_well_formed_is_answered_internal_failure},
            {"a_reply_with_no_rows_is_internal_failure", t_a_reply_with_no_rows_is_answered_internal_failure},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_first_reply_for_a_seen_unanswered_request_is_answered",
             t_a_first_reply_for_a_seen_unanswered_request_is_answered})
