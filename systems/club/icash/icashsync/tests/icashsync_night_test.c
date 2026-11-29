#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

enum {
    NOON = 1767268800,
    DOORS = NOON + 6 * 3600,
    CLOSE = DOORS + 8 * 3600,
    RECEIPTS = 300,
    FIRST_RECEIPT = 60001,
    TICK_S = 2
};

static void check_invariants(ctest_t *t) {
    CHECK_EQ_U64(t, shub_stats.icash_facts, 0);
    CHECK(t, shub_stats.max_tick_events <= ICASH_MAX_EMIT);
    CHECK(t, shub_stats.max_input_events <= ICASH_MAX_EMIT);
    CHECK_EQ_U64(t, shub_stats.failed_runs, 0);
    CHECK_EQ_U64(t, shub_stats.lost_signals, 0);
    CHECK(t, shub_one_call_per_second());
}

static void a_busy_night(void) {
    uint32_t index;
    for (index = 0; index < RECEIPTS; index++) {
        shub_receipt(FIRST_RECEIPT + index, DOORS + 60 + (int64_t)index * 95);
    }
}

static size_t complete_in_sales(void) {
    size_t count = 0;
    uint32_t index;
    for (index = 0; index < RECEIPTS; index++) {
        const sales_kept_t *kept = sales_receipt(shub_sales(), FIRST_RECEIPT + index);
        if (kept != NULL && kept->status == SALES_STATUS_COMPLETE) count++;
    }
    return count;
}

static void t_three_hundred_receipts_are_read_once_each_under_every_limit(ctest_t *t) {
    CHECK(t, shub_open());
    shub_item(5001, 450, "Invented Lager");
    CHECK(t, shub_cal_night(DOORS, CLOSE));
    a_busy_night();
    (void)shub_ticks(NOON, CLOSE + 3600, TICK_S);
    CHECK_EQ_U64(t, complete_in_sales(), RECEIPTS);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_RECEIPT), RECEIPTS);
    CHECK(t, shub_most_in_window(ICASH_OP_RECEIPT, ICASH_DETAIL_WINDOW_S) <= ICASH_DETAIL_BUDGET);
    CHECK(t, shub_most_in_window(0, 3600) < 1000);
    CHECK(t, shub_most_in_window(0, 5) <= 5);
    CHECK(t, sales_taken_up_to(shub_sales()) >= DOORS + 60 + (RECEIPTS - 1) * 95 - ICASH_RECEIPTS_RUNNING_S * 3);
    CHECK_EQ_U64(t, icash_queue_len(shub_sync()), 0);
    check_invariants(t);
}

static void t_a_first_start_after_the_night_reads_all_of_it_in_one_detail_window(ctest_t *t) {
    int64_t start = CLOSE + 600;
    CHECK(t, shub_open());
    a_busy_night();
    (void)shub_ticks(start, start + ICASH_DETAIL_WINDOW_S, 1);
    CHECK_EQ_U64(t, complete_in_sales(), RECEIPTS);
    CHECK(t, shub_calls_between(ICASH_OP_RECEIPT, start, start + 600) == RECEIPTS);
    CHECK(t, shub_most_in_window(ICASH_OP_RECEIPT, ICASH_DETAIL_WINDOW_S) <= ICASH_DETAIL_BUDGET);
    check_invariants(t);
}

CTEST_SUITE("icashsync_night",
            {"three_hundred_receipts_are_read_once_each_under_every_limit",
             t_three_hundred_receipts_are_read_once_each_under_every_limit},
            {"a_first_start_after_the_night_reads_all_of_it_in_one_window",
             t_a_first_start_after_the_night_reads_all_of_it_in_one_detail_window})
