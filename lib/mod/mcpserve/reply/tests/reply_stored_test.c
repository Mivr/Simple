#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

static unsigned char record[MCPSERVE_PENDING_BYTES + MCPSERVE_PENDING_TAIL_MAX];
static char answer[BENCH_ANSWER_ROOM];

static evtest_rc fold_stored(const mcpserve_pending *pending, uint32_t tail_bytes) {
    evtest_event event = {.kind = BENCH_PENDING, .len = (uint32_t)sizeof *pending + tail_bytes, .payload = record,
                          .time_us = bench_t0, .stored = true};
    memcpy(record, pending, sizeof *pending);
    return evtest_kit_fold(bench_kit(), &event);
}

static mcpserve_pending sound(uint64_t conn) {
    mcpserve_pending pending;
    memset(&pending, 0, sizeof pending);
    pending.conn = conn;
    pending.state = MCPSERVE_SENT;
    pending.family = BENCH_FAMILY_TALLY;
    pending.action = BENCH_ACTION_ADD;
    pending.id_bytes = 1;
    record[sizeof pending] = '7';
    return pending;
}

static void check_bare_failure(ctest_t *test, uint64_t conn) {
    char room[256];
    core_buf_t bare;
    CHECK(test, core_buf_init(&bare, room, sizeof room) && httproute_write_bare(500, 0, &bare));
    CHECK_EQ_I64(test, bench_ticks(BENCH_WAIT_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_SEND), 1);
    CHECK_EQ_U64(test, bench_answer(conn, answer, sizeof answer), core_buf_len(&bare));
    CHECK_EQ_MEM(test, answer, core_buf_len(&bare), room, core_buf_len(&bare));
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_a_stored_pending_with_damaged_headers_is_answered_bare(ctest_t *test) {
    mcpserve_pending pending = sound(131);
    CHECK(test, bench_open());
    pending.headers = 200;
    CHECK_EQ_I64(test, fold_stored(&pending, 1), EVTEST_OK);
    check_bare_failure(test, 131);
    pending = sound(132);
    pending.version_bytes = 3;
    CHECK_EQ_I64(test, fold_stored(&pending, 4), EVTEST_OK);
    check_bare_failure(test, 132);
}

static void t_a_stored_pending_naming_no_family_is_answered_bare(ctest_t *test) {
    const uint16_t picks[] = {2, MCPSERVE_FAMILY_MAX, UINT16_MAX};
    for (uint32_t pick = 0; pick < sizeof picks / sizeof picks[0]; pick++) {
        mcpserve_pending pending = sound(133);
        CHECK(test, bench_open());
        pending.family = picks[pick];
        pending.action = pick == 1u ? MCPSERVE_ACTION_MAX : pending.action;
        CHECK_EQ_I64(test, fold_stored(&pending, 1), EVTEST_OK);
        check_bare_failure(test, 133);
    }
}

static void t_a_stored_pending_naming_no_action_is_answered_bare(ctest_t *test) {
    const uint16_t picks[] = {4, MCPSERVE_ACTION_MAX, UINT16_MAX};
    for (uint32_t pick = 0; pick < sizeof picks / sizeof picks[0]; pick++) {
        mcpserve_pending pending = sound(134);
        CHECK(test, bench_open());
        pending.action = picks[pick];
        CHECK_EQ_I64(test, fold_stored(&pending, 1), EVTEST_OK);
        check_bare_failure(test, 134);
    }
}

static void t_a_stored_pending_with_lengths_past_the_cap_is_answered_bare(ctest_t *test) {
    mcpserve_pending pending = sound(135);
    CHECK(test, bench_open());
    pending.id_bytes = MCPSERVE_ID_MAX + 1u;
    memset(record + sizeof pending, '7', pending.id_bytes);
    CHECK_EQ_I64(test, fold_stored(&pending, pending.id_bytes), EVTEST_OK);
    CHECK_EQ_U64(test, bench_used(), 1);
    check_bare_failure(test, 135);
}

static void t_a_stored_pending_with_every_part_at_its_cap_is_answered(ctest_t *test) {
    mcpserve_pending pending = sound(136);
    CHECK(test, bench_open());
    pending.id_bytes = MCPSERVE_ID_MAX;
    pending.version_bytes = MCPSERVE_HEAD_PARTS_MAX;
    pending.method_bytes = MCPSERVE_HEAD_PARTS_MAX;
    pending.name_bytes = MCPSERVE_HEAD_PARTS_MAX;
    pending.headers = 7;
    memset(record + sizeof pending, 'a', MCPSERVE_ID_MAX + 3u * MCPSERVE_HEAD_PARTS_MAX);
    CHECK_EQ_I64(test, fold_stored(&pending, MCPSERVE_ID_MAX + 3u * MCPSERVE_HEAD_PARTS_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, bench_ticks(BENCH_WAIT_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_SEND), 1);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_a_stored_pending_of_the_largest_conn_is_answered(ctest_t *test) {
    mcpserve_pending pending = sound(UINT64_MAX);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, fold_stored(&pending, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_ticks(BENCH_WAIT_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(BENCH_SEND), 1);
    CHECK(test, bench_answer(UINT64_MAX, answer, sizeof answer) > 0u);
    CHECK_EQ_U64(test, bench_used(), 0);
}

CTEST_SUITE("reply_stored",
            {"a_stored_pending_with_damaged_headers_is_answered_bare", t_a_stored_pending_with_damaged_headers_is_answered_bare},
            {"a_stored_pending_naming_no_family_is_answered_bare", t_a_stored_pending_naming_no_family_is_answered_bare},
            {"a_stored_pending_naming_no_action_is_answered_bare", t_a_stored_pending_naming_no_action_is_answered_bare},
            {"a_stored_pending_with_lengths_past_the_cap_is_answered_bare",
             t_a_stored_pending_with_lengths_past_the_cap_is_answered_bare},
            {"a_stored_pending_with_every_part_at_its_cap_is_answered",
             t_a_stored_pending_with_every_part_at_its_cap_is_answered},
            {"a_stored_pending_of_the_largest_conn_is_answered", t_a_stored_pending_of_the_largest_conn_is_answered})
