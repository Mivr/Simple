#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

static void t_each_tick_opens_one_notification_and_never_twice(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_U64(test, bench_overdue(), 2);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK(test, bench_open_raised());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 1), EVTEST_OK);
    CHECK(test, bench_raised_about(2));
    CHECK(test, bench_open_raised());
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S + 2), 0);
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S + BENCH_DAY_S), 0);
    CHECK(test, watch_raised(watch_bench_raises(), 1) && watch_raised(watch_bench_raises(), 2));
    CHECK(test, !watch_waiting(watch_bench_raises(), 1) && !watch_waiting(watch_bench_raises(), 2));
    CHECK_EQ_U64(test, watch_bench_raises()->n_ignored, 0);
    CHECK_EQ_U64(test, watch_bench_raises()->n_pending_full, 0);
}

static void t_a_requested_payment_waits_and_a_cancelled_one_is_raised(ctest_t *test) {
    uint32_t ids[2] = {0, 0};
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    watch_bench_put_request(1, MONEY_BANK_REQUESTED);
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    CHECK(test, watch_bench_link(1, INVOICES_PAID_BY_REQUEST, 1));
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S), 0);
    watch_bench_put_request(1, MONEY_BANK_CANCELLED);
    CHECK_EQ_I64(test, watch_bench_preset_bank(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 120), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK_EQ_U64(test, money_invoices_of_request(watch_bench_invoices(), 1, ids, 2), 1);
    CHECK_EQ_U64(test, ids[0], 1);
}

CTEST_SUITE("watch_hub",
            {"each_tick_opens_one_notification_and_never_twice", t_each_tick_opens_one_notification_and_never_twice},
            {"a_requested_payment_waits_and_a_cancelled_one_is_raised",
             t_a_requested_payment_waits_and_a_cancelled_one_is_raised})
