#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static void start(uint16_t op, uint32_t offset) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, offset);
    arg.from_utc = SFX_NOON;
    sfx_in_flight(op, &arg);
}

static void t_started_records_the_call_and_arg(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t started;
    sfx_reset();
    arg.id = 77;
    started = sfx_started(5, ICASH_OP_RECEIPT, &arg);
    sfx_fold(&started);
    CHECK_EQ_U64(t, sync_slice()->call, 5);
    CHECK_EQ_U64(t, sync_slice()->op, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(t, sync_slice()->arg.id, 77);
    CHECK_EQ_I64(t, sync_slice()->started_utc, SFX_EVENING);
}

static void t_started_with_an_old_call_number_or_no_op_is_ignored(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t old, none;
    sfx_reset();
    sync_slice()->call = 9;
    old = sfx_started(9, ICASH_OP_ITEMS, &arg);
    none = sfx_started(10, ICASH_OP_NONE, &arg);
    sfx_fold(&old);
    sfx_fold(&none);
    CHECK_EQ_U64(t, sync_slice()->op, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 0);
}

static void t_a_first_items_page_starts_a_pull_and_clears_the_skipped_count(ctest_t *t) {
    sfx_reset();
    sync_slice()->pull_wanted = 1;
    sync_slice()->pull_offset = 300;
    sync_slice()->skipped = 4;
    sync_slice()->sort_off = 1;
    start(ICASH_OP_ITEMS, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 1);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 0);
    CHECK_EQ_I64(t, sync_slice()->pull_started_utc, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_unsorted, 1);
    CHECK_EQ_U64(t, sync_slice()->skipped, 0);
}

static void t_a_later_items_page_keeps_the_cursor(ctest_t *t) {
    sfx_reset();
    sync_slice()->pull_active = 1;
    sync_slice()->pull_offset = 100;
    sync_slice()->pull_started_utc = SFX_NOON;
    start(ICASH_OP_ITEMS, 100);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 100);
    CHECK_EQ_I64(t, sync_slice()->pull_started_utc, SFX_NOON);
}

static void t_first_pages_of_the_receipt_passes_start_their_passes(ctest_t *t) {
    sfx_reset();
    sync_slice()->pass_overflow = 1;
    sync_slice()->open_prev = 50;
    sync_slice()->open_unsorted = 1;
    start(ICASH_OP_COMPLETED, 0);
    CHECK_EQ_U64(t, sync_slice()->pass_active, 1);
    CHECK_EQ_I64(t, sync_slice()->pass_from_utc, SFX_NOON);
    CHECK_EQ_U64(t, sync_slice()->pass_overflow, 0);
    sync_slice()->op = 0;
    start(ICASH_OP_DELETED, 0);
    CHECK_EQ_U64(t, sync_slice()->deleted_active, 1);
    CHECK_EQ_I64(t, sync_slice()->deleted_from_utc, SFX_NOON);
    sync_slice()->op = 0;
    start(ICASH_OP_OPEN, 0);
    CHECK_EQ_U64(t, sync_slice()->open_active, 1);
    CHECK_EQ_U64(t, sync_slice()->open_prev, 0);
    CHECK_EQ_U64(t, sync_slice()->open_unsorted, 0);
    CHECK_EQ_I64(t, sync_slice()->open_started_utc, SFX_EVENING);
}

static void t_a_receipt_call_opens_or_counts_the_detail_window(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    sfx_reset();
    sfx_in_flight(ICASH_OP_RECEIPT, &arg);
    CHECK_EQ_I64(t, sync_slice()->detail_window_utc, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->detail_calls, 1);
    sync_slice()->op = 0;
    arg.now_utc = SFX_EVENING + 3599;
    sfx_in_flight(ICASH_OP_RECEIPT, &arg);
    CHECK_EQ_U64(t, sync_slice()->detail_calls, 2);
    sync_slice()->op = 0;
    arg.now_utc = SFX_EVENING + 3600;
    sfx_in_flight(ICASH_OP_RECEIPT, &arg);
    CHECK_EQ_I64(t, sync_slice()->detail_window_utc, SFX_EVENING + 3600);
    CHECK_EQ_U64(t, sync_slice()->detail_calls, 1);
}

static void t_ended_for_no_call_or_another_call_changes_nothing(ctest_t *t) {
    icash_done_t done = sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 3);
    ev_t ended;
    sfx_reset();
    ended = sfx_ended(1, ICASH_NOTE_NONE, CLUB_NET_OK, &done, SFX_EVENING);
    sfx_fold(&ended);
    CHECK_EQ_I64(t, sync_slice()->last_ok_utc, 0);
    start(ICASH_OP_ITEMS, 0);
    sfx_copy = *sync_slice();
    ended = sfx_ended(sync_slice()->call + 1u, ICASH_NOTE_NONE, CLUB_NET_OK, &done, SFX_EVENING);
    sfx_fold(&ended);
    CHECK_EQ_MEM(t, sync_slice(), sizeof sfx_copy, &sfx_copy, sizeof sfx_copy);
}

static void t_a_success_records_the_time_and_clears_the_streaks(ctest_t *t) {
    icash_done_t done = sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    sfx_reset();
    sync_slice()->fail_streak = 3;
    sync_slice()->limited_streak = 2;
    sync_slice()->not_configured = 1;
    sync_slice()->relogins = 2;
    sync_slice()->last_outcome = CLUB_NET_TIMEOUT;
    start(ICASH_OP_DELETED, 0);
    done.skipped = 2;
    sfx_finish(done, CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->op, 0);
    CHECK_EQ_I64(t, sync_slice()->last_ok_utc, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->fail_streak, 0);
    CHECK_EQ_U64(t, sync_slice()->limited_streak, 0);
    CHECK_EQ_U64(t, sync_slice()->not_configured, 0);
    CHECK_EQ_U64(t, sync_slice()->relogins, 0);
    CHECK_EQ_U64(t, sync_slice()->skipped, 2);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_TIMEOUT);
}

static void t_an_end_without_a_time_uses_the_start_time(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_DELETED, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0), CLUB_NET_OK, 0);
    CHECK_EQ_I64(t, sync_slice()->last_ok_utc, SFX_EVENING);
}

static void t_items_pages_move_the_cursor_and_the_last_ends_the_pull(ctest_t *t) {
    icash_done_t page = sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_UNSORTED, 100);
    sfx_reset();
    sync_slice()->pull_before_push = 1;
    start(ICASH_OP_ITEMS, 0);
    page.last_id = 4400;
    page.put = 98;
    sfx_finish(page, CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 100);
    CHECK_EQ_U64(t, sync_slice()->pull_prev, 4400);
    CHECK_EQ_U64(t, sync_slice()->pull_count, 98);
    CHECK_EQ_U64(t, sync_slice()->pull_unsorted, 1);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 1);
    start(ICASH_OP_ITEMS, 100);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 16), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 0);
    CHECK_EQ_I64(t, sync_slice()->pull_done_utc, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->pull_before_push, 0);
}

static void t_a_pull_stops_after_eight_pages(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ITEMS, 0);
    sync_slice()->pull_offset = 700;
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 99), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 1);
    start(ICASH_OP_ITEMS, 799);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 1), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 800);
}

static void t_a_completed_pass_sets_the_mark_at_its_end(ctest_t *t) {
    icash_done_t page = sfx_done(ICASH_ANSWER_DATA, 0, 100);
    sfx_reset();
    start(ICASH_OP_COMPLETED, 0);
    page.newest_utc = SFX_EVENING - 30;
    sfx_finish(page, CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pass_offset, 100);
    CHECK_EQ_I64(t, sync_slice()->newest_utc, SFX_EVENING - 30);
    CHECK_EQ_I64(t, sync_slice()->mark_utc, 0);
    start(ICASH_OP_COMPLETED, 100);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 4), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->pass_active, 0);
    CHECK_EQ_I64(t, sync_slice()->mark_utc, SFX_EVENING - ICASH_COMPLETE_LAG_S);
    CHECK_EQ_I64(t, sync_slice()->newest_utc, SFX_EVENING - 30);
}

static void t_an_overflowed_pass_sets_no_mark(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_COMPLETED, 0);
    sync_slice()->pass_overflow = 1;
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 4), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_I64(t, sync_slice()->mark_utc, 0);
}

static void t_a_mark_sent_by_the_first_page_is_cleared(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    sfx_reset();
    sync_slice()->mark_utc = SFX_NOON;
    arg.mark_utc = SFX_NOON;
    sfx_in_flight(ICASH_OP_COMPLETED, &arg);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 100), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_I64(t, sync_slice()->mark_utc, 0);
}

static void t_a_pass_stops_after_twenty_pages_without_a_mark(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_COMPLETED, 0);
    sync_slice()->pass_offset = 1900;
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 100), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pass_active, 0);
    CHECK_EQ_I64(t, sync_slice()->mark_utc, 0);
}

static void t_deleted_and_open_passes_page_and_end(ctest_t *t) {
    icash_done_t page = sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_UNSORTED, 100);
    sfx_reset();
    start(ICASH_OP_DELETED, 0);
    sfx_finish(page, CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->deleted_offset, 100);
    start(ICASH_OP_DELETED, 100);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 3), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->deleted_active, 0);
    start(ICASH_OP_OPEN, 0);
    page.last_id = 812;
    sfx_finish(page, CLUB_NET_OK, SFX_EVENING + 2);
    CHECK_EQ_U64(t, sync_slice()->open_offset, 100);
    CHECK_EQ_U64(t, sync_slice()->open_prev, 812);
    CHECK_EQ_U64(t, sync_slice()->open_unsorted, 1);
    start(ICASH_OP_OPEN, 100);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0), CLUB_NET_OK, SFX_EVENING + 3);
    CHECK_EQ_U64(t, sync_slice()->open_active, 0);
}

static void t_side_passes_stop_after_ten_pages(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_DELETED, 0);
    sync_slice()->deleted_offset = 900;
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 100), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->deleted_active, 0);
    start(ICASH_OP_OPEN, 0);
    sync_slice()->open_offset = 900;
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 100), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->open_active, 0);
}

static void t_a_fetched_receipt_leaves_the_queue_and_is_remembered(ctest_t *t) {
    const uint32_t ids[] = {610, 611};
    ev_t queued = sfx_queued(ICASH_PASS_COMPLETED, ids, 2, 0);
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    icash_done_t done = sfx_done(ICASH_ANSWER_DATA, 0, 0);
    sfx_reset();
    sfx_fold(&queued);
    arg.id = 610;
    sfx_in_flight(ICASH_OP_RECEIPT, &arg);
    sync_slice()->head_attempts = 2;
    done.status = SALES_STATUS_COMPLETE;
    sfx_finish(done, CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, icash_queue_len(sync_slice()), 1);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 611);
    CHECK_EQ_U64(t, sync_slice()->fetched[0].receipt, 610);
    CHECK_EQ_U64(t, sync_slice()->fetched[0].status, SALES_STATUS_COMPLETE);
    CHECK_EQ_U64(t, sync_slice()->head_attempts, 0);
}

static void t_a_done_push_asks_for_a_pull(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ADD, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_CHANGE_DONE, 0, 0), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
    sync_slice()->pull_wanted = 0;
    start(ICASH_OP_UPDATE, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_CHANGE_DONE, 0, 0), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
}

static void t_queued_appends_new_ids_only(ctest_t *t) {
    const uint32_t first[] = {501, 502};
    const uint32_t again[] = {502, 503, 0};
    ev_t one = sfx_queued(ICASH_PASS_OPEN, first, 2, 0);
    ev_t two = sfx_queued(ICASH_PASS_OPEN, again, 3, 0);
    sfx_reset();
    sfx_fold(&one);
    sfx_fold(&two);
    CHECK_EQ_U64(t, icash_queue_len(sync_slice()), 3);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 501);
    CHECK_EQ_U64(t, sync_slice()->pass_overflow, 0);
}

static void t_an_overflow_of_a_completed_pass_marks_the_pass(ctest_t *t) {
    const uint32_t ids[] = {901};
    ev_t open = sfx_queued(ICASH_PASS_OPEN, ids, 1, 1);
    ev_t completed = sfx_queued(ICASH_PASS_COMPLETED, ids, 1, 1);
    sfx_reset();
    sfx_fold(&open);
    CHECK_EQ_U64(t, sync_slice()->pass_overflow, 0);
    sfx_fold(&completed);
    CHECK_EQ_U64(t, sync_slice()->pass_overflow, 1);
}

static void t_a_full_queue_drops_ids_and_marks_the_pass(ctest_t *t) {
    const uint32_t ids[] = {70001, 70002};
    ev_t queued = sfx_queued(ICASH_PASS_COMPLETED, ids, 2, 0);
    uint32_t index;
    sfx_reset();
    for (index = 0; index < ICASH_QUEUE_CAP - 1u; index++) {
        uint32_t receipt = index + 1u;
        ev_t one = sfx_queued(ICASH_PASS_OPEN, &receipt, 1, 0);
        sfx_fold(&one);
    }
    CHECK_EQ_U64(t, icash_queue_len(sync_slice()), ICASH_QUEUE_CAP - 1u);
    sfx_fold(&queued);
    CHECK_EQ_U64(t, icash_queue_len(sync_slice()), ICASH_QUEUE_CAP);
    CHECK(t, !icash_needs_fetch(sync_slice(), &sfx_world.sales, 70001, SALES_STATUS_COMPLETE));
    CHECK(t, icash_needs_fetch(sync_slice(), &sfx_world.sales, 70002, SALES_STATUS_COMPLETE));
    CHECK_EQ_U64(t, sync_slice()->pass_overflow, 1);
}

static void t_counts_are_copied(ctest_t *t) {
    ev_t counts = sfx_counts(4, 1);
    sfx_reset();
    sfx_fold(&counts);
    CHECK_EQ_U64(t, sync_slice()->waiting, 4);
    CHECK_EQ_U64(t, sync_slice()->failed, 1);
}

static void t_a_sync_request_wants_everything_and_clears_the_back_off(ctest_t *t) {
    ev_t requested = sfx_sync_requested();
    sfx_reset();
    sync_slice()->retry_at_utc = SFX_EVENING;
    sync_slice()->fail_streak = 4;
    sync_slice()->config_retry_utc = SFX_EVENING;
    sync_slice()->last_outcome = CLUB_NET_TIMEOUT;
    sfx_fold(&requested);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted + sync_slice()->pass_wanted, 2);
    CHECK_EQ_U64(t, sync_slice()->deleted_wanted + sync_slice()->open_wanted, 2);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, 0);
    CHECK_EQ_U64(t, sync_slice()->fail_streak, 0);
    CHECK_EQ_I64(t, sync_slice()->config_retry_utc, 0);
}

static void t_a_sync_request_keeps_a_rate_limit(ctest_t *t) {
    ev_t requested = sfx_sync_requested();
    sfx_reset();
    sync_slice()->retry_at_utc = SFX_EVENING;
    sync_slice()->last_outcome = CLUB_NET_LIMITED;
    sfx_fold(&requested);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
}

static void t_rejections_are_counted_and_saturate(ctest_t *t) {
    ev_t rejected = sfx_rejected();
    sfx_reset();
    sfx_fold(&rejected);
    sfx_fold(&rejected);
    CHECK_EQ_U64(t, sync_slice()->n_rejected, 2);
    sync_slice()->n_rejected = UINT32_MAX;
    sfx_fold(&rejected);
    CHECK_EQ_U64(t, sync_slice()->n_rejected, UINT32_MAX);
}

static void t_every_signal_but_rejected_applied_twice_is_once(ctest_t *t) {
    const uint32_t ids[] = {801, 802};
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    icash_done_t done = sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 2);
    ev_t event;
    sfx_reset();
    event = sfx_started(1, ICASH_OP_COMPLETED, &arg);
    CHECK(t, sfx_twice_is_once(&event));
    event = sfx_ended(1, ICASH_NOTE_NONE, CLUB_NET_OK, &done, SFX_EVENING + 1);
    CHECK(t, sfx_twice_is_once(&event));
    event = sfx_queued(ICASH_PASS_COMPLETED, ids, 2, 1);
    CHECK(t, sfx_twice_is_once(&event));
    event = sfx_counts(2, 0);
    CHECK(t, sfx_twice_is_once(&event));
    event = sfx_sync_requested();
    CHECK(t, sfx_twice_is_once(&event));
}

static void t_other_types_wrong_versions_and_null_change_nothing(ctest_t *t) {
    ev_t event = sfx_tick(SFX_EVENING);
    sfx_reset();
    sfx_fold(&event);
    icash_fold(NULL, &event);
    icash_fold(sync_slice(), NULL);
    event = sfx_counts(3, 3);
    event.h.ver = 2;
    sfx_fold(&event);
    memset(&sfx_copy, 0, sizeof sfx_copy);
    CHECK_EQ_MEM(t, sync_slice(), sizeof sfx_copy, &sfx_copy, sizeof sfx_copy);
}

CTEST_SUITE("icashsync_fold",
            {"started_records_the_call_and_arg", t_started_records_the_call_and_arg},
            {"started_with_an_old_call_number_or_no_op_is_ignored", t_started_with_an_old_call_number_or_no_op_is_ignored},
            {"a_first_items_page_starts_a_pull_and_clears_the_skipped", t_a_first_items_page_starts_a_pull_and_clears_the_skipped_count},
            {"a_later_items_page_keeps_the_cursor", t_a_later_items_page_keeps_the_cursor},
            {"first_pages_of_the_receipt_passes_start_their_passes", t_first_pages_of_the_receipt_passes_start_their_passes},
            {"a_receipt_call_opens_or_counts_the_detail_window", t_a_receipt_call_opens_or_counts_the_detail_window},
            {"ended_for_no_call_or_another_call_changes_nothing", t_ended_for_no_call_or_another_call_changes_nothing},
            {"a_success_records_the_time_and_clears_the_streaks", t_a_success_records_the_time_and_clears_the_streaks},
            {"an_end_without_a_time_uses_the_start_time", t_an_end_without_a_time_uses_the_start_time},
            {"items_pages_move_the_cursor_and_the_last_ends_the_pull", t_items_pages_move_the_cursor_and_the_last_ends_the_pull},
            {"a_pull_stops_after_eight_pages", t_a_pull_stops_after_eight_pages},
            {"a_completed_pass_sets_the_mark_at_its_end", t_a_completed_pass_sets_the_mark_at_its_end},
            {"an_overflowed_pass_sets_no_mark", t_an_overflowed_pass_sets_no_mark},
            {"a_mark_sent_by_the_first_page_is_cleared", t_a_mark_sent_by_the_first_page_is_cleared},
            {"a_pass_stops_after_twenty_pages_without_a_mark", t_a_pass_stops_after_twenty_pages_without_a_mark},
            {"deleted_and_open_passes_page_and_end", t_deleted_and_open_passes_page_and_end},
            {"side_passes_stop_after_ten_pages", t_side_passes_stop_after_ten_pages},
            {"a_fetched_receipt_leaves_the_queue_and_is_remembered", t_a_fetched_receipt_leaves_the_queue_and_is_remembered},
            {"a_done_push_asks_for_a_pull", t_a_done_push_asks_for_a_pull},
            {"queued_appends_new_ids_only", t_queued_appends_new_ids_only},
            {"an_overflow_of_a_completed_pass_marks_the_pass", t_an_overflow_of_a_completed_pass_marks_the_pass},
            {"a_full_queue_drops_ids_and_marks_the_pass", t_a_full_queue_drops_ids_and_marks_the_pass},
            {"counts_are_copied", t_counts_are_copied},
            {"a_sync_request_wants_everything_and_clears_the_back_off", t_a_sync_request_wants_everything_and_clears_the_back_off},
            {"a_sync_request_keeps_a_rate_limit", t_a_sync_request_keeps_a_rate_limit},
            {"rejections_are_counted_and_saturate", t_rejections_are_counted_and_saturate},
            {"every_signal_but_rejected_applied_twice_is_once", t_every_signal_but_rejected_applied_twice_is_once},
            {"other_types_wrong_versions_and_null_change_nothing", t_other_types_wrong_versions_and_null_change_nothing})
