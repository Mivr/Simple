#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { ROUND_MAX = 80, WAIT_SILENT = 70, EXPECTED_ROWS = 160 + 24 + 192 + 1 + 8 };

static uint8_t seen_tools[BENCH_HUGE_TOOLS];
static uint8_t seen_families[BENCH_HUGE_FAMILIES];
static uint8_t seen_actions[BENCH_HUGE_ACTIONS];
static uint8_t seen_endpoints[BENCH_HUGE_ENDPOINTS];
static uint8_t seen_server;

static void note_row(ctest_t *test, const declare_row *row) {
    switch (row->row_kind) {
    case DECLARE_TOOL: CHECK(test, row->row < ENDPOINTS_TOOLS_MAX); seen_tools[row->row] = 1; return;
    case DECLARE_FAMILY: CHECK(test, row->row < ENDPOINTS_FAMILIES_MAX); seen_families[row->row] = 1; return;
    case DECLARE_ACTION: CHECK(test, row->row <= DECLARE_ROW_MAX); seen_actions[row->row] = 1; return;
    case DECLARE_SERVER: CHECK_EQ_U64(test, row->row, 0); seen_server = 1; return;
    default: CHECK(test, row->row < ENDPOINTS_ROWS_MAX); seen_endpoints[row->row] = 1; return;
    }
}

static uint32_t count_seen(void) {
    uint32_t total = seen_server;
    for (uint32_t index = 0; index < BENCH_HUGE_TOOLS; index++) total += seen_tools[index];
    for (uint32_t index = 0; index < BENCH_HUGE_FAMILIES; index++) total += seen_families[index];
    for (uint32_t index = 0; index < BENCH_HUGE_ACTIONS; index++) total += seen_actions[index];
    for (uint32_t index = 0; index < BENCH_HUGE_ENDPOINTS; index++) total += seen_endpoints[index];
    return total;
}

static void accept_sent(ctest_t *test) {
    declare_row row;
    for (uint32_t nth = 0; nth < bench_sent(); nth++) {
        CHECK(test, bench_sent_row(nth, &row, NULL));
        note_row(test, &row);
        CHECK_EQ_I64(test, bench_verdict_for(&row, ENDPOINTS_ACCEPTED), EVTEST_OK);
    }
}

static void t_a_row_a_verdict_cannot_name_is_never_sent(ctest_t *test) {
    memset(seen_tools, 0, sizeof seen_tools);
    memset(seen_families, 0, sizeof seen_families);
    memset(seen_actions, 0, sizeof seen_actions);
    memset(seen_endpoints, 0, sizeof seen_endpoints);
    seen_server = 0;
    CHECK(test, bench_begin(BENCH_HUGE));
    accept_sent(test);
    for (uint32_t round = 0; round < ROUND_MAX; round++) {
        CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
        accept_sent(test);
    }
    CHECK_EQ_U64(test, count_seen(), EXPECTED_ROWS);
    CHECK_EQ_U64(test, seen_tools[160], 0);
    CHECK_EQ_U64(test, seen_actions[192], 0);
    CHECK_EQ_U64(test, seen_families[24], 0);
    CHECK_EQ_U64(test, seen_endpoints[8], 0);
    CHECK(test, bench_silent(1));
}

static void t_an_own_outside_the_ranges_sends_nothing(ctest_t *test) {
    const call_address owns[] = {{0, 0}, {0, 1}, {1, 0}, {17, 1}, {1, 6}, {UINT16_MAX, UINT16_MAX}, {17, 6}};
    for (uint32_t pick = 0; pick < sizeof owns / sizeof owns[0]; pick++) {
        CHECK(test, declare_bench_open(BENCH_FRONT, owns[pick]));
        CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
        CHECK_EQ_U64(test, declare_bench_outputs(), 0);
        CHECK(test, bench_silent(WAIT_SILENT));
    }
}

static void t_the_corners_of_the_ranges_are_still_sent(ctest_t *test) {
    const call_address owns[] = {{1, 1}, {16, 5}, {1, 5}, {16, 1}};
    for (uint32_t pick = 0; pick < sizeof owns / sizeof owns[0]; pick++) {
        CHECK(test, declare_bench_open(BENCH_SMALL, owns[pick]));
        CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
        CHECK_EQ_U64(test, bench_sent(), 3);
    }
}

CTEST_SUITE("declare_never",
            {"a_row_a_verdict_cannot_name_is_never_sent", t_a_row_a_verdict_cannot_name_is_never_sent},
            {"an_own_outside_the_ranges_sends_nothing", t_an_own_outside_the_ranges_sends_nothing},
            {"the_corners_of_the_ranges_are_still_sent", t_the_corners_of_the_ranges_are_still_sent})
