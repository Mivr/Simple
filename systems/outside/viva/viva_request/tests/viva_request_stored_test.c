#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_request/tests/viva_request_direct.h"

static void t_difference_on_a_stored_window_past_the_limit_is_refused(ctest_t *test) {
    viva_arg arg;
    CHECK(test, viva_request_bench_open());
    arg = bench_window(BENCH_WINTER_NOW, INT64_MIN, INT64_MAX);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = bench_window(BENCH_WINTER_NOW, INT64_MAX, INT64_MIN);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = bench_window(BENCH_WINTER_NOW, 1, VIVA_REQUEST_UTC_MAX - 1);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = bench_window(BENCH_WINTER_NOW, VIVA_REQUEST_UTC_MAX - 1, 1);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = bench_window(BENCH_WINTER_NOW, 1, 1 + VIVA_REQUEST_WINDOW_LIMIT_S);
    CHECK(test, !bench_refused_go(VIVA_OP_SALES, &arg));
}

static void t_extreme_clock_values_are_refused(ctest_t *test) {
    viva_arg arg = viva_request_bench_arg(INT64_MAX);
    CHECK(test, viva_request_bench_open());
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_TOKEN; operation++) {
        arg.now_utc = INT64_MAX;
        arg.page = 1;
        CHECK(test, bench_refused_go(operation, &arg));
        arg.now_utc = INT64_MIN;
        CHECK(test, bench_refused_go(operation, &arg));
    }
}

static void t_the_largest_page_and_wallet_are_written_whole(ctest_t *test) {
    static bench_sent sent;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    arg.page = UINT32_MAX;
    arg.wallet = UINT64_MAX;
    CHECK(test, viva_request_bench_built(VIVA_OP_ACCOUNT_TXNS, &arg, &sent));
    CHECK(test, viva_request_bench_is(sent.path, "/dataservices/v2/accounttransactions/Search?PageSize=500&Page=4294967295"
                                    "&OrderBy=Ascending"));
    CHECK(test, bench_holds(sent.body.ptr, sent.body.len, ",\"WalletId\":18446744073709551615}"));
}

static void t_a_stored_start_day_at_the_extremes_is_refused(ctest_t *test) {
    viva_parse_config config;
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    CHECK(test, viva_request_bench_open());
    memset(&config, 0, sizeof config);
    config.start_set = UINT8_MAX;
    config.start_day = INT32_MIN;
    bench_set_config(&config);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    config.start_day = INT32_MAX;
    bench_set_config(&config);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    config.start_day = BENCH_OCTOBER_FIRST;
    bench_set_config(&config);
    CHECK(test, !bench_refused_go(VIVA_OP_SALES, &arg));
}

static void t_the_head_time_decides_nothing(ctest_t *test) {
    static unsigned char first[DIRECT_OUT_BYTES];
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    outcall_go outgoing = viva_request_bench_go_of(VIVA_OP_SALES, &arg);
    direct_setup setup = direct_default();
    const unsigned char *bytes;
    uint16_t kind = 0;
    uint32_t length = 0;
    uint32_t first_length;
    setup.time_us = (int64_t)BENCH_WINTER_NOW * 1000000;
    CHECK(test, direct_go(&outgoing, &setup) && (bytes = viva_request_direct_output(&kind, &length)) != NULL);
    first_length = length;
    memcpy(first, bytes, length);
    setup.time_us = INT64_MIN;
    CHECK(test, direct_go(&outgoing, &setup) && (bytes = viva_request_direct_output(&kind, &length)) != NULL);
    CHECK_EQ_U64(test, length, first_length);
    CHECK(test, memcmp(first, bytes, length) == 0);
}

static void t_stored_gos_with_extreme_fields_change_nothing(ctest_t *test) {
    static bench_sent before;
    static bench_sent after;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    outcall_go stored = viva_request_bench_go_of(VIVA_OP_ACCOUNT_TXNS, &arg);
    CHECK(test, viva_request_bench_open());
    CHECK(test, viva_request_bench_built(VIVA_OP_SALES, &arg, &before));
    memset(stored.arg, 0xFF, sizeof stored.arg);
    stored.call = UINT32_MAX;
    stored.budget_ms = UINT32_MAX;
    for (int round = 0; round < 6; round++) CHECK(test, viva_request_bench_fold(VIVA_OUTCALL_GO, &stored, sizeof stored) == EVTEST_OK);
    CHECK(test, viva_request_bench_built(VIVA_OP_SALES, &arg, &after));
    CHECK(test, viva_request_bench_is(after.path, "/api/transactions?dateFrom=2026-11-28T12:00:00&dateTo=2026-11-29T12:00:00"));
    CHECK_EQ_U64(test, after.fixed.path_bytes, before.fixed.path_bytes);
}

CTEST_SUITE("viva_request_stored",
            {"difference_on_a_stored_window_past_the_limit_is_refused",
             t_difference_on_a_stored_window_past_the_limit_is_refused},
            {"extreme_clock_values_are_refused", t_extreme_clock_values_are_refused},
            {"the_largest_page_and_wallet_are_written_whole", t_the_largest_page_and_wallet_are_written_whole},
            {"a_stored_start_day_at_the_extremes_is_refused", t_a_stored_start_day_at_the_extremes_is_refused},
            {"the_head_time_decides_nothing", t_the_head_time_decides_nothing},
            {"stored_gos_with_extreme_fields_change_nothing", t_stored_gos_with_extreme_fields_change_nothing})
