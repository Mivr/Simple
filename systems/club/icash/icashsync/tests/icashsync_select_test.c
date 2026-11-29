#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static bool needs(uint32_t receipt, uint8_t status) {
    return icash_needs_fetch(sync_slice(), &sfx_world.sales, receipt, status);
}

static void remember(uint32_t receipt, uint8_t status) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    icash_done_t done = sfx_done(ICASH_ANSWER_DATA, 0, 0);
    arg.id = receipt;
    sfx_in_flight(ICASH_OP_RECEIPT, &arg);
    done.status = status;
    sfx_finish(done, CLUB_NET_OK, SFX_EVENING);
}

static void queue_one(uint32_t receipt) {
    ev_t queued = sfx_queued(ICASH_PASS_COMPLETED, &receipt, 1, 0);
    sfx_fold(&queued);
}

static void t_a_completed_row_is_fetched_unless_sales_has_it_complete(ctest_t *t) {
    sfx_reset();
    sfx_sales_receipt(11, SALES_STATUS_OPEN, 0);
    sfx_sales_receipt(12, SALES_STATUS_COMPLETE, SFX_EVENING);
    sfx_sales_receipt(13, SALES_STATUS_VOID, 0);
    CHECK(t, needs(10, SALES_STATUS_COMPLETE));
    CHECK(t, needs(11, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(12, SALES_STATUS_COMPLETE));
    CHECK(t, needs(13, SALES_STATUS_COMPLETE));
}

static void t_a_queued_receipt_is_not_fetched_twice(ctest_t *t) {
    sfx_reset();
    queue_one(10);
    CHECK(t, !needs(10, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(10, SALES_STATUS_OPEN));
}

static void t_a_fetch_that_sales_refused_is_not_repeated(ctest_t *t) {
    sfx_reset();
    remember(20, SALES_STATUS_COMPLETE);
    remember(21, ICASH_FETCHED_SKIPPED);
    remember(22, SALES_STATUS_OPEN);
    CHECK(t, !needs(20, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(21, SALES_STATUS_COMPLETE));
    CHECK(t, needs(22, SALES_STATUS_COMPLETE));
}

static void t_a_receipt_that_left_the_open_list_is_fetched_until_seen_closed(ctest_t *t) {
    sfx_reset();
    remember(30, SALES_STATUS_OPEN);
    remember(31, SALES_STATUS_COMPLETE);
    remember(32, SALES_STATUS_VOID);
    remember(33, ICASH_FETCHED_SKIPPED);
    CHECK(t, needs(29, SALES_STATUS_OPEN));
    CHECK(t, needs(30, SALES_STATUS_OPEN));
    CHECK(t, !needs(31, SALES_STATUS_OPEN));
    CHECK(t, !needs(32, SALES_STATUS_OPEN));
    CHECK(t, !needs(33, SALES_STATUS_OPEN));
}

static void t_needs_fetch_refuses_bad_arguments(ctest_t *t) {
    sfx_reset();
    CHECK(t, !icash_needs_fetch(NULL, &sfx_world.sales, 10, SALES_STATUS_COMPLETE));
    CHECK(t, !icash_needs_fetch(sync_slice(), NULL, 10, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(0, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(10, SALES_STATUS_VOID));
}

static void t_the_ring_of_fetched_ids_overwrites_its_oldest(ctest_t *t) {
    uint32_t receipt;
    sfx_reset();
    for (receipt = 1; receipt <= ICASH_FETCHED_CAP + 1u; receipt++) remember(1000 + receipt, SALES_STATUS_COMPLETE);
    CHECK(t, needs(1001, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(1002, SALES_STATUS_COMPLETE));
    CHECK(t, !needs(1000 + ICASH_FETCHED_CAP + 1u, SALES_STATUS_COMPLETE));
}

static void t_queue_selectors_on_null_and_empty(ctest_t *t) {
    sfx_reset();
    CHECK_EQ_U64(t, icash_queue_head(NULL), 0);
    CHECK_EQ_U64(t, icash_queue_len(NULL), 0);
    CHECK_EQ_U64(t, icash_skipped(NULL), 0);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 0);
    queue_one(88);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 88);
    CHECK_EQ_U64(t, icash_queue_len(sync_slice()), 1);
}

static void open_receipts(const uint32_t *ids, size_t n) {
    size_t index;
    for (index = 0; index < n; index++) sfx_sales_receipt(ids[index], SALES_STATUS_OPEN, 0);
}

static bool queued_exactly(const uint32_t *ids, uint8_t n, uint8_t overflow) {
    icash_queued_t queued;
    if (sfx_out.n != 1 || sfx_out.ev[0].h.type != ICASH_QUEUED) return n == 0 && overflow == 0 && sfx_out.n == 0;
    memcpy(&queued, sfx_out.ev[0].p.b, sizeof queued);
    return queued.pass == ICASH_PASS_OPEN && queued.n == n && queued.overflow == overflow &&
           memcmp(queued.ids, ids, n * sizeof ids[0]) == 0;
}

static void t_open_receipts_between_listed_ids_have_left_the_open_list(ctest_t *t) {
    const uint32_t open[] = {100, 105, 110, 120, 130};
    const uint32_t listed[] = {110, 125};
    const uint32_t left[] = {105, 120};
    ev_t event = sfx_listed(ICASH_PASS_OPEN, listed, 2, 100, 0);
    sfx_reset();
    open_receipts(open, 5);
    (void)sfx_react(&event);
    CHECK(t, queued_exactly(left, 2, 0));
}

static void t_the_last_chunk_also_covers_everything_above_it(ctest_t *t) {
    const uint32_t open[] = {100, 105, 110, 120, 130};
    const uint32_t listed[] = {110, 125};
    const uint32_t left[] = {100, 105, 120, 130};
    ev_t event = sfx_listed(ICASH_PASS_OPEN, listed, 2, 0, ICASH_LISTED_END);
    sfx_reset();
    open_receipts(open, 5);
    (void)sfx_react(&event);
    CHECK(t, queued_exactly(left, 4, 0));
}

static void t_an_empty_last_chunk_covers_everything_above_its_prev(ctest_t *t) {
    const uint32_t open[] = {100, 105, 110, 120, 130};
    const uint32_t left[] = {120, 130};
    ev_t event = sfx_listed(ICASH_PASS_OPEN, NULL, 0, 115, ICASH_LISTED_END);
    sfx_reset();
    open_receipts(open, 5);
    (void)sfx_react(&event);
    CHECK(t, queued_exactly(left, 2, 0));
}

static void t_a_listing_out_of_order_finds_nothing(ctest_t *t) {
    const uint32_t open[] = {100, 105};
    const uint32_t listed[] = {110};
    ev_t event = sfx_listed(ICASH_PASS_OPEN, listed, 1, 0, ICASH_LISTED_END | ICASH_LISTED_UNSORTED);
    sfx_reset();
    open_receipts(open, 2);
    CHECK_EQ_U64(t, sfx_react(&event), 0);
}

static void t_receipts_seen_closed_or_queued_are_not_queued_again(ctest_t *t) {
    const uint32_t open[] = {100, 105, 110};
    const uint32_t left[] = {110};
    ev_t event = sfx_listed(ICASH_PASS_OPEN, NULL, 0, 0, ICASH_LISTED_END);
    sfx_reset();
    open_receipts(open, 3);
    remember(100, SALES_STATUS_VOID);
    queue_one(105);
    (void)sfx_react(&event);
    CHECK(t, queued_exactly(left, 1, 0));
}

static void t_more_than_sixteen_left_set_overflow(ctest_t *t) {
    uint32_t receipt;
    ev_t event = sfx_listed(ICASH_PASS_OPEN, NULL, 0, 0, ICASH_LISTED_END);
    icash_queued_t queued;
    sfx_reset();
    for (receipt = 201; receipt <= 220; receipt++) sfx_sales_receipt(receipt, SALES_STATUS_OPEN, 0);
    CHECK_EQ_U64(t, sfx_react(&event), 1);
    memcpy(&queued, sfx_out.ev[0].p.b, sizeof queued);
    CHECK_EQ_U64(t, queued.n, ICASH_LISTED_IDS);
    CHECK_EQ_U64(t, queued.overflow, 1);
    CHECK_EQ_U64(t, queued.ids[0], 201);
    CHECK_EQ_U64(t, queued.ids[15], 216);
}

static void t_a_full_queue_overflows_the_pass_which_then_sets_no_mark(ctest_t *t) {
    const uint32_t ids[] = {9001, 9002};
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t event = sfx_listed(ICASH_PASS_COMPLETED, ids, 2, 0, ICASH_LISTED_END);
    sfx_reset();
    sfx_in_flight(ICASH_OP_COMPLETED, &arg);
    sync_slice()->queue_len = ICASH_QUEUE_CAP - 1u;
    (void)sfx_step(&event);
    CHECK_EQ_U64(t, sync_slice()->pass_overflow, 1);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 2), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_I64(t, sync_slice()->mark_utc, 0);
}

static bool running_at(int64_t now) {
    return icash_running(sync_slice(), &sfx_world.cal, now);
}

static void t_a_published_event_runs_from_an_hour_before_to_an_hour_after(ctest_t *t) {
    int64_t start = SFX_EVENING, end = SFX_EVENING + 6 * 3600;
    sfx_reset();
    sfx_cal_event(1, start, end, SFX_CAL_PUBLISHED, 1);
    CHECK(t, !running_at(start - ICASH_EVENT_LEAD_S - 1));
    CHECK(t, running_at(start - ICASH_EVENT_LEAD_S));
    CHECK(t, running_at(end + ICASH_EVENT_TAIL_S - 1));
    CHECK(t, !running_at(end + ICASH_EVENT_TAIL_S));
}

static void t_a_completed_event_runs_and_a_cancelled_one_does_not(ctest_t *t) {
    sfx_reset();
    sfx_cal_event(1, SFX_EVENING, SFX_EVENING + 3600, SFX_CAL_COMPLETED, 1);
    CHECK(t, running_at(SFX_EVENING + 60));
    sfx_reset();
    sfx_cal_event(1, SFX_EVENING, SFX_EVENING + 3600, SFX_CAL_CANCELLED, 1);
    CHECK(t, !running_at(SFX_EVENING + 60));
}

static void t_an_entry_without_a_core_is_not_an_event(ctest_t *t) {
    sfx_reset();
    sfx_cal_event(1, SFX_EVENING, SFX_EVENING + 3600, SFX_CAL_PUBLISHED, 0);
    CHECK(t, !running_at(SFX_EVENING + 60));
}

static void t_a_receipt_in_the_last_half_hour_makes_the_night_run(ctest_t *t) {
    sfx_reset();
    sync_slice()->newest_utc = SFX_EVENING;
    CHECK(t, running_at(SFX_EVENING + ICASH_ACTIVE_S - 1));
    CHECK(t, !running_at(SFX_EVENING + ICASH_ACTIVE_S));
    CHECK(t, icash_running(sync_slice(), NULL, SFX_EVENING + 10));
    CHECK(t, !icash_running(NULL, &sfx_world.cal, SFX_EVENING));
}

CTEST_SUITE("icashsync_select",
            {"a_completed_row_is_fetched_unless_sales_has_it_complete",
             t_a_completed_row_is_fetched_unless_sales_has_it_complete},
            {"a_queued_receipt_is_not_fetched_twice", t_a_queued_receipt_is_not_fetched_twice},
            {"a_fetch_that_sales_refused_is_not_repeated", t_a_fetch_that_sales_refused_is_not_repeated},
            {"a_receipt_that_left_the_open_list_is_fetched_until_closed",
             t_a_receipt_that_left_the_open_list_is_fetched_until_seen_closed},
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
