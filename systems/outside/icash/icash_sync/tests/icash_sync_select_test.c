#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static bool needs(uint32_t receipt, uint8_t status) {
    return icash_sync_needs_fetch(bench_sync(), bench_money(), receipt, status);
}

static bool remember(uint32_t receipt, uint8_t status) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    arg.item_id = receipt;
    done.status = status;
    return bench_in_flight(ICASH_OP_RECEIPT, &arg) && bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool queue_one(uint32_t receipt) {
    return bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0);
}

static void t_a_completed_row_is_fetched_unless_sales_has_it_complete(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, bench_sales_receipt(11, MONEY_RECEIPT_OPEN, 0));
    CHECK(test, bench_sales_receipt(12, MONEY_RECEIPT_COMPLETE, BENCH_EVENING));
    CHECK(test, bench_sales_receipt(13, MONEY_RECEIPT_VOID, 0));
    CHECK(test, needs(10, MONEY_RECEIPT_COMPLETE));
    CHECK(test, needs(11, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(12, MONEY_RECEIPT_COMPLETE));
    CHECK(test, needs(13, MONEY_RECEIPT_COMPLETE));
}

static void t_a_queued_receipt_is_not_fetched_twice(ctest_t *test) {
    CHECK(test, bench_reset() && queue_one(10));
    CHECK(test, !needs(10, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(10, MONEY_RECEIPT_OPEN));
}

static void t_a_fetch_that_sales_refused_is_not_repeated(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, remember(20, MONEY_RECEIPT_COMPLETE));
    CHECK(test, remember(21, ICASH_SYNC_FETCHED_SKIPPED));
    CHECK(test, remember(22, MONEY_RECEIPT_OPEN));
    CHECK(test, !needs(20, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(21, MONEY_RECEIPT_COMPLETE));
    CHECK(test, needs(22, MONEY_RECEIPT_COMPLETE));
}

static bool remember_each_status(void) {
    if (!bench_reset() || !remember(30, MONEY_RECEIPT_OPEN) || !remember(31, MONEY_RECEIPT_COMPLETE)) return false;
    return remember(32, MONEY_RECEIPT_VOID) && remember(33, ICASH_SYNC_FETCHED_SKIPPED);
}

static bool none_needed(uint32_t first, uint32_t last) {
    for (uint32_t receipt = first; receipt <= last; receipt++) {
        if (needs(receipt, MONEY_RECEIPT_OPEN)) return false;
    }
    return true;
}

static void t_a_receipt_that_left_the_open_list_is_fetched_until_closed(ctest_t *test) {
    CHECK(test, remember_each_status());
    CHECK(test, needs(29, MONEY_RECEIPT_OPEN));
    CHECK(test, needs(30, MONEY_RECEIPT_OPEN));
    CHECK(test, none_needed(31, 33));
}

static void t_needs_fetch_refuses_bad_arguments(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, !icash_sync_needs_fetch(NULL, bench_money(), 10, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !icash_sync_needs_fetch(bench_sync(), NULL, 10, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(0, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(10, MONEY_RECEIPT_VOID));
}

static void t_the_ring_of_fetched_ids_overwrites_its_oldest(ctest_t *test) {
    bool all = true;
    CHECK(test, bench_reset());
    for (uint32_t receipt = 1; receipt <= ICASH_SYNC_FETCHED_CAP + 1u; receipt++) {
        all = remember(1000 + receipt, MONEY_RECEIPT_COMPLETE) && all;
    }
    CHECK(test, all);
    CHECK(test, needs(1001, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(1002, MONEY_RECEIPT_COMPLETE));
    CHECK(test, !needs(1000 + ICASH_SYNC_FETCHED_CAP + 1u, MONEY_RECEIPT_COMPLETE));
}

static void t_queue_selectors_on_null_and_empty(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK_EQ_U64(test, icash_sync_queue_head(NULL), 0);
    CHECK_EQ_U64(test, icash_sync_queue_len(NULL), 0);
    CHECK_EQ_U64(test, icash_sync_skipped(NULL), 0);
    CHECK_EQ_U64(test, icash_sync_queue_head(bench_sync()), 0);
    CHECK(test, queue_one(88));
    CHECK_EQ_U64(test, icash_sync_queue_head(bench_sync()), 88);
    CHECK_EQ_U64(test, icash_sync_queue_len(bench_sync()), 1);
}

static bool open_receipts(const uint32_t *ids, uint32_t count) {
    bool all = true;
    for (uint32_t index = 0; index < count; index++) all = bench_sales_receipt(ids[index], MONEY_RECEIPT_OPEN, 0) && all;
    return all;
}

static bool queued_exactly(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t overflow) {
    icash_queued queued;
    if (icash_sync_bench_outputs() == 0) return count == 0 && overflow == 0;
    if (icash_sync_bench_outputs() != 1 || !bench_output(ICASH_QUEUED, &queued, sizeof queued)) return false;
    return queued.listing == listing && queued.count == count && queued.overflow == overflow &&
           memcmp(queued.ids, ids, count * sizeof ids[0]) == 0;
}

static evtest_rc react_listed(const icash_listed *listed) {
    return bench_deliver(ICASH_LISTED, listed, sizeof *listed, false);
}

static void t_open_receipts_between_listed_ids_have_left_the_open_list(ctest_t *test) {
    const uint32_t open[] = {100, 105, 110, 120, 130};
    const uint32_t ids[] = {110, 125};
    const uint32_t left[] = {105, 120};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, ids, 2, 0);
    listed.prev_id = 100;
    CHECK(test, bench_reset() && open_receipts(open, 5));
    CHECK_EQ_I64(test, react_listed(&listed), EVTEST_OK);
    CHECK(test, queued_exactly(ICASH_LISTING_OPEN, left, 2, 0));
}

static void t_the_last_chunk_also_covers_everything_above_it(ctest_t *test) {
    const uint32_t open[] = {100, 105, 110, 120, 130};
    const uint32_t ids[] = {110, 125};
    const uint32_t left[] = {100, 105, 120, 130};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, ids, 2, ICASH_LISTED_END);
    CHECK(test, bench_reset() && open_receipts(open, 5));
    CHECK_EQ_I64(test, react_listed(&listed), EVTEST_OK);
    CHECK(test, queued_exactly(ICASH_LISTING_OPEN, left, 4, 0));
}

static void t_an_empty_last_chunk_covers_everything_above_its_prev(ctest_t *test) {
    const uint32_t open[] = {100, 105, 110, 120, 130};
    const uint32_t left[] = {120, 130};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, NULL, 0, ICASH_LISTED_END);
    listed.prev_id = 115;
    CHECK(test, bench_reset() && open_receipts(open, 5));
    CHECK_EQ_I64(test, react_listed(&listed), EVTEST_OK);
    CHECK(test, queued_exactly(ICASH_LISTING_OPEN, left, 2, 0));
}

static void t_a_listing_out_of_order_finds_nothing(ctest_t *test) {
    const uint32_t open[] = {100, 105};
    const uint32_t ids[] = {110};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, ids, 1, ICASH_LISTED_END | ICASH_LISTED_UNSORTED);
    CHECK(test, bench_reset() && open_receipts(open, 2));
    CHECK_EQ_I64(test, react_listed(&listed), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
}

static void t_receipts_seen_closed_or_queued_are_not_queued_again(ctest_t *test) {
    const uint32_t open[] = {100, 105, 110};
    const uint32_t left[] = {110};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, NULL, 0, ICASH_LISTED_END);
    CHECK(test, bench_reset() && open_receipts(open, 3));
    CHECK(test, remember(100, MONEY_RECEIPT_VOID) && queue_one(105));
    CHECK_EQ_I64(test, react_listed(&listed), EVTEST_OK);
    CHECK(test, queued_exactly(ICASH_LISTING_OPEN, left, 1, 0));
}

static void t_more_than_sixteen_left_set_overflow(ctest_t *test) {
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, NULL, 0, ICASH_LISTED_END);
    icash_queued queued;
    bool all = true;
    CHECK(test, bench_reset());
    for (uint32_t receipt = 201; receipt <= 220; receipt++) {
        all = bench_sales_receipt(receipt, MONEY_RECEIPT_OPEN, 0) && all;
    }
    CHECK(test, all);
    CHECK_EQ_I64(test, react_listed(&listed), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK(test, bench_output(ICASH_QUEUED, &queued, sizeof queued));
    CHECK_EQ_U64(test, queued.count, ICASH_LISTED_IDS);
    CHECK_EQ_U64(test, queued.overflow, 1);
    CHECK_EQ_U64(test, queued.ids[0], 201);
    CHECK_EQ_U64(test, queued.ids[15], 216);
}

static void t_a_full_queue_overflows_the_pass_which_then_sets_no_mark(ctest_t *test) {
    static icash_sync_sync image;
    const uint32_t ids[] = {9001, 9002};
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_listed listed = bench_listed(ICASH_LISTING_COMPLETED, ids, 2, ICASH_LISTED_END);
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 2);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_COMPLETED, &arg));
    image = *bench_sync();
    for (uint32_t index = 0; index < ICASH_SYNC_QUEUE_CAP - 1u; index++) image.queue[index] = 50000 + index;
    image.queue_len = ICASH_SYNC_QUEUE_CAP - 1u;
    CHECK(test, bench_preset(&image));
    CHECK_EQ_I64(test, icash_sync_bench_step(ICASH_LISTED, &listed, sizeof listed, false), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sync()->pass_overflow, 1);
    CHECK_EQ_U64(test, bench_sync()->queue_len, ICASH_SYNC_QUEUE_CAP);
    icash_sync_bench_at(BENCH_EVENING + 1);
    CHECK(test, bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_I64(test, bench_sync()->mark_utc, 0);
}

static bool running_at(int64_t now_s) {
    return icash_sync_running(bench_sync(), icash_sync_bench_venue(), now_s);
}

static void t_a_published_event_runs_from_an_hour_before_to_an_hour_after(ctest_t *test) {
    int64_t start = BENCH_EVENING, end = BENCH_EVENING + 6 * 3600;
    CHECK(test, bench_reset() && icash_sync_bench_cal_event(1, start, end, BENCH_CAL_PUBLISHED));
    CHECK(test, !running_at(start - ICASH_SYNC_EVENT_LEAD_S - 1));
    CHECK(test, running_at(start - ICASH_SYNC_EVENT_LEAD_S));
    CHECK(test, running_at(end + ICASH_SYNC_EVENT_TAIL_S - 1));
    CHECK(test, !running_at(end + ICASH_SYNC_EVENT_TAIL_S));
}

static void t_a_completed_event_runs_and_a_cancelled_one_does_not(ctest_t *test) {
    CHECK(test, bench_reset() && icash_sync_bench_cal_event(1, BENCH_EVENING, BENCH_EVENING + 3600, BENCH_CAL_COMPLETED));
    CHECK(test, running_at(BENCH_EVENING + 60));
    CHECK(test, bench_reset() && icash_sync_bench_cal_event(1, BENCH_EVENING, BENCH_EVENING + 3600, BENCH_CAL_CANCELLED));
    CHECK(test, !running_at(BENCH_EVENING + 60));
}

static void t_an_entry_without_a_core_is_not_an_event(ctest_t *test) {
    calendar_event_set core = bench_cal_core(1, BENCH_EVENING, BENCH_EVENING + 3600, BENCH_CAL_PUBLISHED);
    core.brand = 0;
    CHECK(test, bench_reset());
    CHECK_EQ_I64(test, bench_fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, true), EVTEST_OK);
    CHECK(test, !running_at(BENCH_EVENING + 60));
}

static void t_a_receipt_in_the_last_half_hour_makes_the_night_run(ctest_t *test) {
    static icash_sync_sync image;
    CHECK(test, bench_reset());
    image = *bench_sync();
    image.newest_utc = BENCH_EVENING;
    CHECK(test, icash_sync_running(&image, icash_sync_bench_venue(), BENCH_EVENING + ICASH_SYNC_ACTIVE_S - 1));
    CHECK(test, !icash_sync_running(&image, icash_sync_bench_venue(), BENCH_EVENING + ICASH_SYNC_ACTIVE_S));
    CHECK(test, icash_sync_running(&image, NULL, BENCH_EVENING + 10));
    CHECK(test, !icash_sync_running(NULL, icash_sync_bench_venue(), BENCH_EVENING));
    CHECK(test, !icash_sync_running(&image, icash_sync_bench_venue(), 0));
}

CTEST_SUITE("icash_sync_select",
            {"a_completed_row_is_fetched_unless_sales_has_it_complete",
             t_a_completed_row_is_fetched_unless_sales_has_it_complete},
            {"a_queued_receipt_is_not_fetched_twice", t_a_queued_receipt_is_not_fetched_twice},
            {"a_fetch_that_sales_refused_is_not_repeated", t_a_fetch_that_sales_refused_is_not_repeated},
            {"a_receipt_that_left_the_open_list_is_fetched_until_closed",
             t_a_receipt_that_left_the_open_list_is_fetched_until_closed},
            {"needs_fetch_refuses_bad_arguments", t_needs_fetch_refuses_bad_arguments},
            {"the_ring_of_fetched_ids_overwrites_its_oldest", t_the_ring_of_fetched_ids_overwrites_its_oldest},
            {"queue_selectors_on_null_and_empty", t_queue_selectors_on_null_and_empty},
            {"open_receipts_between_listed_ids_have_left_the_open_list",
             t_open_receipts_between_listed_ids_have_left_the_open_list},
            {"the_last_chunk_also_covers_everything_above_it", t_the_last_chunk_also_covers_everything_above_it},
            {"an_empty_last_chunk_covers_everything_above_its_prev", t_an_empty_last_chunk_covers_everything_above_its_prev},
            {"a_listing_out_of_order_finds_nothing", t_a_listing_out_of_order_finds_nothing},
            {"receipts_seen_closed_or_queued_are_not_queued_again", t_receipts_seen_closed_or_queued_are_not_queued_again},
            {"more_than_sixteen_left_set_overflow", t_more_than_sixteen_left_set_overflow},
            {"a_full_queue_overflows_the_pass_which_then_sets_no_mark",
             t_a_full_queue_overflows_the_pass_which_then_sets_no_mark},
            {"a_published_event_runs_from_an_hour_before_to_an_hour_after",
             t_a_published_event_runs_from_an_hour_before_to_an_hour_after},
            {"a_completed_event_runs_and_a_cancelled_one_does_not", t_a_completed_event_runs_and_a_cancelled_one_does_not},
            {"an_entry_without_a_core_is_not_an_event", t_an_entry_without_a_core_is_not_an_event},
            {"a_receipt_in_the_last_half_hour_makes_the_night_run", t_a_receipt_in_the_last_half_hour_makes_the_night_run})
