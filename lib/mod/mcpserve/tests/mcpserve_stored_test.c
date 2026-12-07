#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char far_body[] = "{\"jsonrpc\":\"2.0\",\"id\":12,\"method\":\"tools/call\",\"params\":{\"name\":\"far\","
                               "\"arguments\":{\"action\":\"go\"}}}";
static const char stranger_email[] = "stranger@example.test";
static unsigned char record[MCPSERVE_PENDING_BYTES + MCPSERVE_PENDING_TAIL_MAX];
static mcpserve_calls calls;

static evtest_rc fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_t0, .stored = true};
    return evtest_kit_fold(mcpserve_bench_kit(), &event);
}

static mcpserve_pending pending_of(uint64_t conn) {
    mcpserve_pending pending;
    memset(&pending, 0, sizeof pending);
    pending.conn = conn;
    pending.state = MCPSERVE_PARKED;
    pending.email_bytes = sizeof stranger_email - 1u;
    return pending;
}

static evtest_rc fold_pending(const mcpserve_pending *pending, uint32_t tail_bytes) {
    memcpy(record, pending, sizeof *pending);
    memset(record + sizeof *pending, 'x', tail_bytes);
    return fold_stored(BENCH_PENDING, record, (uint32_t)sizeof *pending + tail_bytes);
}

static void t_stored_pending_extremes_open_nothing(ctest_t *test) {
    mcpserve_pending pending = pending_of(121);
    const uint16_t families[] = {MCPSERVE_FAMILY_MAX + 1u, UINT16_MAX};
    const uint16_t tools[] = {MCPSERVE_TOOL_MAX + 1u, UINT16_MAX};
    uint32_t ignored = 0;
    CHECK(test, mcpserve_bench_open());
    for (uint32_t state = 0; state < 4u; state++) {
        pending.state = (uint8_t)(state == 3u ? UINT8_MAX : state * 3u);
        CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
        CHECK_EQ_U64(test, bench_calls()->ignored, ++ignored);
    }
    pending = pending_of(121);
    pending.reader = UINT8_MAX;
    CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
    for (uint32_t pick = 0; pick < 2u; pick++) {
        pending = pending_of(121);
        pending.family = families[pick];
        CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
        pending = pending_of(121);
        pending.tool = tools[pick];
        CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
    }
    pending = pending_of(121);
    pending.email_bytes = MCPSERVE_EMAIL_MAX + 1u;
    CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
    CHECK_EQ_U64(test, bench_calls()->ignored, ignored + 6u);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_stored_pending_of_the_largest_tail_opens_a_call(ctest_t *test) {
    mcpserve_pending pending = pending_of(122);
    CHECK(test, mcpserve_bench_open());
    pending.email_bytes = MCPSERVE_EMAIL_MAX;
    pending.id_bytes = MCPSERVE_ID_MAX;
    pending.args_bytes = MCPSERVE_PENDING_TAIL_MAX - MCPSERVE_EMAIL_MAX - MCPSERVE_ID_MAX;
    CHECK_EQ_I64(test, fold_pending(&pending, MCPSERVE_PENDING_TAIL_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 1);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
}

static void t_stored_resumed_extremes_change_no_call(ctest_t *test) {
    mcpserve_pending pending = pending_of(123);
    mcpserve_resumed resumed = {123, 5, 0, {0}};
    const uint8_t outcomes[] = {0, 3, UINT8_MAX};
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
    for (uint32_t pick = 0; pick < sizeof outcomes; pick++) {
        resumed.outcome = outcomes[pick];
        CHECK_EQ_I64(test, fold_stored(BENCH_RESUMED, &resumed, sizeof resumed), EVTEST_OK);
    }
    CHECK_EQ_U64(test, bench_calls()->ignored, sizeof outcomes);
    CHECK_EQ_U64(test, bench_call_of(123)->pending.state, MCPSERVE_PARKED);
    resumed = (mcpserve_resumed){123, UINT32_MAX, MCPSERVE_RESUMED_SENT, {0}};
    CHECK_EQ_I64(test, fold_stored(BENCH_RESUMED, &resumed, sizeof resumed), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(123)->person, UINT32_MAX);
    resumed.conn = UINT64_MAX;
    CHECK_EQ_I64(test, fold_stored(BENCH_RESUMED, &resumed, sizeof resumed), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 1);
}

static void t_stored_known_extremes_send_nothing(ctest_t *test) {
    static unsigned char known_record[sizeof(caller_known) + CALLER_EMAIL_MAX];
    bench_http http = mcpserve_bench_call(124, stranger_email, far_body);
    caller_known known = {124, 0, sizeof stranger_email - 1u, 0};
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    memcpy(known_record, &known, sizeof known);
    memcpy(known_record + sizeof known, stranger_email, known.email_bytes);
    mcpserve_bench_store(true);
    CHECK_EQ_I64(test, bench_step_at(BENCH_KNOWN, known_record, sizeof known + known.email_bytes, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    known = (caller_known){UINT64_MAX, UINT32_MAX, CALLER_EMAIL_MAX, 0};
    memset(known_record + sizeof known, 'y', CALLER_EMAIL_MAX);
    memcpy(known_record, &known, sizeof known);
    CHECK_EQ_I64(test, bench_step_at(BENCH_KNOWN, known_record, sizeof known + CALLER_EMAIL_MAX, bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_call_of(124)->pending.state, MCPSERVE_PARKED);
}

static void t_counters_stop_at_their_largest(ctest_t *test) {
    mcpserve_pending pending = pending_of(125);
    CHECK(test, mcpserve_bench_open());
    memcpy(&calls, bench_calls(), sizeof calls);
    calls.ignored = UINT32_MAX;
    calls.damaged = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(mcpserve_bench_kit(), "mcpserve.calls", &calls, sizeof calls), EVTEST_OK);
    pending.state = 0;
    CHECK_EQ_I64(test, fold_pending(&pending, pending.email_bytes), EVTEST_OK);
    CHECK_EQ_U64(test, bench_calls()->ignored, UINT32_MAX);
    CHECK_EQ_U64(test, bench_calls()->damaged, UINT32_MAX);
}

static void t_a_parked_call_no_system_takes_fails_inside(ctest_t *test) {
    static const menu_oracle_mode failing = {MENU_ORACLE_FAIL, {0}, NULL};
    bench_http http = mcpserve_bench_call(126, stranger_email, far_body);
    CHECK(test, mcpserve_bench_open());
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 1);
    CHECK_EQ_I64(test, bench_known(126, 9, stranger_email), EVTEST_OK);
    CHECK(test, bench_same_answer(126, &http, &failing));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 1);
    CHECK(test, bench_call_of(126) == NULL);
}

CTEST_SUITE("mcpserve_stored", {"stored_pending_extremes_open_nothing", t_stored_pending_extremes_open_nothing},
            {"stored_pending_of_the_largest_tail_opens_a_call", t_stored_pending_of_the_largest_tail_opens_a_call},
            {"stored_resumed_extremes_change_no_call", t_stored_resumed_extremes_change_no_call},
            {"stored_known_extremes_send_nothing", t_stored_known_extremes_send_nothing},
            {"counters_stop_at_their_largest", t_counters_stop_at_their_largest},
            {"a_parked_call_no_system_takes_fails_inside", t_a_parked_call_no_system_takes_fails_inside})
