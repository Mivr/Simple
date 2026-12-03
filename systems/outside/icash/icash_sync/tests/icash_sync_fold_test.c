#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static icash_sync_sync image;
static icash_sync_sync before;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static void load(void) {
    image = *bench_sync();
}

static bool save(void) {
    return bench_preset(&image);
}

static bool start(uint16_t operation, uint32_t offset) {
    icash_arg arg = bench_arg(BENCH_EVENING, offset);
    arg.from_utc = BENCH_NOON;
    return bench_in_flight(operation, &arg);
}

static bool finish(uint8_t answer, uint8_t flags, uint32_t rows) {
    icash_done done = bench_done(answer, flags, rows);
    return bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool end_call(void) {
    load();
    image.operation = ICASH_SYNC_OPERATION_NONE;
    return save();
}

static void t_started_records_the_call_and_arg(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = 77;
    CHECK(test, bench_reset() && bench_started(5, ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_U64(test, state()->call, 5);
    CHECK_EQ_U64(test, state()->operation, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, state()->arg.item_id, 77);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CALL], ICASH_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, state()->fresh, 1u << ICASH_SYNC_COUNT_CALL);
}

static void t_started_with_an_old_call_number_or_no_op_is_ignored(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_started none;
    CHECK(test, bench_reset());
    load();
    image.call = 9;
    CHECK(test, save() && bench_started(9, ICASH_OP_ITEMS, &arg));
    memset(&none, 0, sizeof none);
    none.call = 10;
    CHECK_EQ_I64(test, bench_fold(ICASH_STARTED, &none, sizeof none, true), EVTEST_OK);
    none.operation = ICASH_OP_GROUP_UPDATE + 1u;
    CHECK_EQ_I64(test, bench_fold(ICASH_STARTED, &none, sizeof none, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, 0);
    CHECK_EQ_U64(test, state()->call, 9);
    CHECK_EQ_U64(test, state()->pull_active, 0);
}

static void t_a_first_items_page_starts_a_pull_and_clears_the_skipped(ctest_t *test) {
    CHECK(test, bench_reset());
    load();
    image.pull_wanted = 1;
    image.pull_offset = 300;
    image.skipped = 4;
    image.sort_off = 1;
    CHECK(test, save() && start(ICASH_OP_ITEMS, 0));
    CHECK_EQ_U64(test, state()->pull_active, 1);
    CHECK_EQ_U64(test, state()->pull_wanted, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PULL], ICASH_SYNC_CATALOG_S);
    CHECK_EQ_U64(test, state()->pull_offset, 0);
    CHECK_EQ_U64(test, state()->pull_unsorted, 1);
    CHECK_EQ_U64(test, state()->skipped, 0);
}

static void t_a_later_items_page_keeps_the_cursor(ctest_t *test) {
    CHECK(test, bench_reset());
    load();
    image.pull_active = 1;
    image.pull_offset = 100;
    image.left_s[ICASH_SYNC_COUNT_PULL] = 450;
    CHECK(test, save() && start(ICASH_OP_ITEMS, 100));
    CHECK_EQ_U64(test, state()->pull_offset, 100);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PULL], 450);
}

static void t_first_pages_of_the_receipt_passes_start_their_passes(ctest_t *test) {
    CHECK(test, bench_reset());
    load();
    image.pass_overflow = 1;
    image.open_prev = 50;
    image.open_unsorted = 1;
    CHECK(test, save() && start(ICASH_OP_COMPLETED, 0));
    CHECK_EQ_U64(test, state()->pass_active, 1);
    CHECK_EQ_I64(test, state()->pass_from_utc, BENCH_NOON);
    CHECK_EQ_I64(test, state()->pass_listed_utc, BENCH_EVENING);
    CHECK_EQ_U64(test, state()->pass_overflow, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PASS_IDLE], ICASH_SYNC_RECEIPTS_IDLE_S);
    CHECK(test, end_call() && start(ICASH_OP_DELETED, 0));
    CHECK_EQ_U64(test, state()->deleted_active, 1);
    CHECK_EQ_I64(test, state()->deleted_from_utc, BENCH_NOON);
    CHECK(test, end_call() && start(ICASH_OP_OPEN, 0));
    CHECK_EQ_U64(test, state()->open_active, 1);
    CHECK_EQ_U64(test, state()->open_prev, 0);
    CHECK_EQ_U64(test, state()->open_unsorted, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_OPEN], ICASH_SYNC_SIDE_PASS_S);
}

static void t_a_receipt_call_opens_or_counts_the_detail_window(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_I64(test, state()->detail_window_utc, BENCH_EVENING);
    CHECK_EQ_U64(test, state()->detail_calls, 1);
    arg.now_utc = BENCH_EVENING + 3599;
    CHECK(test, end_call() && bench_in_flight(ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_U64(test, state()->detail_calls, 2);
    arg.now_utc = BENCH_EVENING + 3600;
    CHECK(test, end_call() && bench_in_flight(ICASH_OP_RECEIPT, &arg));
    CHECK_EQ_I64(test, state()->detail_window_utc, BENCH_EVENING + 3600);
    CHECK_EQ_U64(test, state()->detail_calls, 1);
}

static void t_ended_for_no_call_or_another_call_changes_nothing(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 3);
    icash_ended ended;
    CHECK(test, bench_reset());
    ended = bench_ending(ICASH_NOTE_NONE, OUTCALL_OUTCOME_OK, &done);
    ended.call = 1;
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_I64(test, state()->last_ok_utc, 0);
    CHECK(test, start(ICASH_OP_ITEMS, 0));
    before = *state();
    ended.call = state()->call + 1u;
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_a_success_records_the_time_and_clears_the_streaks(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    CHECK(test, bench_reset());
    load();
    image.fail_streak = 3;
    image.limited_streak = 2;
    image.not_configured = 1;
    image.relogins = 2;
    image.last_outcome = OUTCALL_OUTCOME_TIMEOUT;
    CHECK(test, save() && start(ICASH_OP_DELETED, 0));
    done.skipped = 2;
    bench_at(BENCH_EVENING + 1);
    CHECK(test, bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->operation, 0);
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING + 1);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
    CHECK_EQ_U64(test, state()->limited_streak, 0);
    CHECK_EQ_U64(test, state()->not_configured, 0);
    CHECK_EQ_U64(test, state()->relogins, 0);
    CHECK_EQ_U64(test, state()->skipped, 2);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
}

static void t_an_end_of_unknown_time_keeps_the_last_ok_time(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_DELETED, 0) && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 0));
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING);
    CHECK(test, start(ICASH_OP_DELETED, 0));
    bench_at(0);
    CHECK(test, finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 0));
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING);
    CHECK_EQ_U64(test, state()->operation, 0);
}

static void t_items_pages_move_the_cursor_and_the_last_ends_the_pull(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_UNSORTED, 100);
    CHECK(test, bench_reset());
    load();
    image.pull_before_push = 1;
    CHECK(test, save() && start(ICASH_OP_ITEMS, 0));
    page.last_id = 4400;
    page.put = 98;
    CHECK(test, bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pull_offset, 100);
    CHECK_EQ_U64(test, state()->pull_prev, 4400);
    CHECK_EQ_U64(test, state()->pull_count, 98);
    CHECK_EQ_U64(test, state()->pull_unsorted, 1);
    CHECK_EQ_U64(test, state()->pull_active, 1);
    CHECK(test, start(ICASH_OP_ITEMS, 100) && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 16));
    CHECK_EQ_U64(test, state()->pull_active, 0);
    CHECK_EQ_U64(test, state()->pulled, 1);
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
}

static void t_a_pull_stops_after_eight_pages(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS, 0));
    load();
    image.pull_offset = 700;
    CHECK(test, save() && finish(ICASH_ANSWER_DATA, 0, 99));
    CHECK_EQ_U64(test, state()->pull_active, 1);
    CHECK(test, start(ICASH_OP_ITEMS, 799) && finish(ICASH_ANSWER_DATA, 0, 1));
    CHECK_EQ_U64(test, state()->pull_active, 0);
    CHECK_EQ_U64(test, state()->pull_offset, 800);
}

static void t_a_completed_pass_sets_the_mark_at_its_end(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, 0, 100);
    CHECK(test, bench_reset() && start(ICASH_OP_COMPLETED, 0));
    page.newest_utc = BENCH_EVENING - 30;
    CHECK(test, bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_offset, 100);
    CHECK_EQ_I64(test, state()->newest_utc, BENCH_EVENING - 30);
    CHECK_EQ_I64(test, state()->mark_utc, 0);
    bench_at(BENCH_EVENING + 1);
    CHECK(test, start(ICASH_OP_COMPLETED, 100) && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 4));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_EVENING - ICASH_SYNC_COMPLETE_LAG_S);
    CHECK_EQ_I64(test, state()->newest_utc, BENCH_EVENING - 30);
}

static void t_an_overflowed_pass_sets_no_mark(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_COMPLETED, 0));
    load();
    image.pass_overflow = 1;
    CHECK(test, save() && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 4));
    CHECK_EQ_I64(test, state()->mark_utc, 0);
}

static void t_a_mark_sent_by_the_first_page_is_cleared(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    CHECK(test, bench_reset());
    load();
    image.mark_utc = BENCH_NOON;
    arg.mark_utc = BENCH_NOON;
    CHECK(test, save() && bench_in_flight(ICASH_OP_COMPLETED, &arg) && finish(ICASH_ANSWER_DATA, 0, 100));
    CHECK_EQ_I64(test, state()->mark_utc, 0);
}

static void t_a_pass_stops_after_twenty_pages_without_a_mark(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_COMPLETED, 0));
    load();
    image.pass_offset = 1900;
    CHECK(test, save() && finish(ICASH_ANSWER_DATA, 0, 100));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_I64(test, state()->mark_utc, 0);
}

static void t_deleted_and_open_passes_page_and_end(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_UNSORTED, 100);
    CHECK(test, bench_reset() && start(ICASH_OP_DELETED, 0) && bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->deleted_offset, 100);
    CHECK(test, start(ICASH_OP_DELETED, 100) && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 3));
    CHECK_EQ_U64(test, state()->deleted_active, 0);
    page.last_id = 812;
    CHECK(test, start(ICASH_OP_OPEN, 0) && bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->open_offset, 100);
    CHECK_EQ_U64(test, state()->open_prev, 812);
    CHECK_EQ_U64(test, state()->open_unsorted, 1);
    CHECK(test, start(ICASH_OP_OPEN, 100) && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 0));
    CHECK_EQ_U64(test, state()->open_active, 0);
}

static void t_side_passes_stop_after_ten_pages(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_DELETED, 0));
    load();
    image.deleted_offset = 900;
    CHECK(test, save() && finish(ICASH_ANSWER_DATA, 0, 100));
    CHECK_EQ_U64(test, state()->deleted_active, 0);
    CHECK(test, start(ICASH_OP_OPEN, 0));
    load();
    image.open_offset = 900;
    CHECK(test, save() && finish(ICASH_ANSWER_DATA, 0, 100));
    CHECK_EQ_U64(test, state()->open_active, 0);
}

static void t_a_fetched_receipt_leaves_the_queue_and_is_remembered(ctest_t *test) {
    const uint32_t ids[] = {610, 611};
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    arg.item_id = 610;
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_COMPLETED, ids, 2, 0));
    CHECK(test, bench_in_flight(ICASH_OP_RECEIPT, &arg));
    load();
    image.head_attempts = 2;
    done.status = MONEY_RECEIPT_COMPLETE;
    CHECK(test, save() && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 1);
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 611);
    CHECK_EQ_U64(test, state()->fetched[0].receipt, 610);
    CHECK_EQ_U64(test, state()->fetched[0].status, MONEY_RECEIPT_COMPLETE);
    CHECK_EQ_U64(test, state()->head_attempts, 0);
}

static void t_a_done_push_asks_for_a_pull(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ADD, 0) && finish(ICASH_ANSWER_CHANGE_DONE, 0, 0));
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    load();
    image.pull_wanted = 0;
    CHECK(test, save() && start(ICASH_OP_UPDATE, 0) && finish(ICASH_ANSWER_CHANGE_DONE, 0, 0));
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
}

static void t_queued_appends_new_ids_only(ctest_t *test) {
    const uint32_t first[] = {501, 502};
    const uint32_t again[] = {502, 503};
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_OPEN, first, 2, 0));
    CHECK(test, bench_queued(ICASH_LISTING_OPEN, again, 2, 0));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 3);
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 501);
    CHECK_EQ_U64(test, state()->pass_overflow, 0);
}

static void t_an_overflow_of_a_completed_pass_marks_the_pass(ctest_t *test) {
    const uint32_t ids[] = {901};
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_OPEN, ids, 1, 1));
    CHECK_EQ_U64(test, state()->pass_overflow, 0);
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, ids, 1, 1));
    CHECK_EQ_U64(test, state()->pass_overflow, 1);
}

static void t_a_full_queue_drops_ids_and_marks_the_pass(ctest_t *test) {
    const uint32_t ids[] = {70001, 70002};
    bool all = true;
    CHECK(test, bench_reset());
    for (uint32_t index = 0; index < ICASH_SYNC_QUEUE_CAP - 1u; index++) {
        uint32_t receipt = index + 1u;
        all = bench_queued(ICASH_LISTING_OPEN, &receipt, 1, 0) && all;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), ICASH_SYNC_QUEUE_CAP - 1u);
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, ids, 2, 0));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), ICASH_SYNC_QUEUE_CAP);
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), 70001, MONEY_RECEIPT_COMPLETE));
    CHECK(test, icash_sync_needs_fetch(state(), bench_money(), 70002, MONEY_RECEIPT_COMPLETE));
    CHECK_EQ_U64(test, state()->pass_overflow, 1);
}

static void t_a_sync_request_wants_everything_and_clears_the_back_off(ctest_t *test) {
    CHECK(test, bench_reset());
    load();
    image.left_s[ICASH_SYNC_COUNT_RETRY] = 300;
    image.retry_set = 1;
    image.fail_streak = 4;
    image.left_s[ICASH_SYNC_COUNT_CONFIG] = 300;
    image.config_set = 1;
    image.last_outcome = OUTCALL_OUTCOME_TIMEOUT;
    CHECK(test, save() && bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_U64(test, state()->pull_wanted + state()->pass_wanted, 2);
    CHECK_EQ_U64(test, state()->deleted_wanted + state()->open_wanted, 2);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], 0);
    CHECK_EQ_U64(test, state()->retry_set, 0);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CONFIG], 0);
    CHECK_EQ_U64(test, state()->config_set, 0);
}

static void t_a_sync_request_keeps_a_rate_limit(ctest_t *test) {
    CHECK(test, bench_reset());
    load();
    image.left_s[ICASH_SYNC_COUNT_RETRY] = 300;
    image.retry_set = 1;
    image.last_outcome = OUTCALL_OUTCOME_LIMITED;
    CHECK(test, save() && bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], 300);
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
}

static void t_a_sync_request_for_another_adapter_changes_nothing(ctest_t *test) {
    static const icash_sync_sync empty;
    CHECK(test, bench_reset() && bench_run_wanted(SYNC_ADAPTER_ICASH + 1u));
    CHECK_EQ_MEM(test, state(), sizeof empty, &empty, sizeof empty);
}

static bool twice_is_once(uint16_t kind, const void *bytes, uint32_t length) {
    if (bench_fold(kind, bytes, length, false) != EVTEST_OK) return false;
    before = *state();
    if (bench_fold(kind, bytes, length, false) != EVTEST_OK) return false;
    return memcmp(&before, state(), sizeof before) == 0;
}

static void t_every_signal_applied_twice_is_once(ctest_t *test) {
    icash_queued queued = {.listing = ICASH_LISTING_COMPLETED, .count = 2, .overflow = 1, .ids = {801, 802}};
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 2);
    icash_started started = {.call = 1, .operation = ICASH_OP_COMPLETED};
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_ended ended;
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_ICASH};
    memcpy(started.arg, &arg, sizeof started.arg);
    CHECK(test, bench_reset());
    CHECK(test, twice_is_once(ICASH_STARTED, &started, sizeof started));
    ended = bench_ending(ICASH_NOTE_NONE, OUTCALL_OUTCOME_OK, &done);
    bench_at(BENCH_EVENING + 1);
    CHECK(test, twice_is_once(ICASH_ENDED, &ended, sizeof ended));
    CHECK(test, twice_is_once(ICASH_QUEUED, &queued, sizeof queued));
    CHECK(test, twice_is_once(BENCH_RUN_WANTED, &wanted, sizeof wanted));
}

static void t_other_kinds_and_a_tick_change_nothing_in_an_empty_state(ctest_t *test) {
    static const icash_sync_sync empty;
    clock_tick tick = {.missed = 0};
    icash_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = ICASH_OP_ADD;
    CHECK(test, bench_reset());
    CHECK_EQ_I64(test, bench_fold(ICASH_CLOCK_TICK, &tick, sizeof tick, false), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold(ICASH_PULL_AGAIN, &again, sizeof again, false), EVTEST_OK);
    CHECK(test, bench_sales_taken(BENCH_NOON) && bench_unsure(BENCH_CHANGE, ICASH_OP_ADD));
    CHECK(test, bench_refusal_text(1, "no such group"));
    CHECK_EQ_MEM(test, state(), sizeof empty, &empty, sizeof empty);
}

CTEST_SUITE("icash_sync_fold",
            {"started_records_the_call_and_arg", t_started_records_the_call_and_arg},
            {"started_with_an_old_call_number_or_no_op_is_ignored", t_started_with_an_old_call_number_or_no_op_is_ignored},
            {"a_first_items_page_starts_a_pull_and_clears_the_skipped",
             t_a_first_items_page_starts_a_pull_and_clears_the_skipped},
            {"a_later_items_page_keeps_the_cursor", t_a_later_items_page_keeps_the_cursor},
            {"first_pages_of_the_receipt_passes_start_their_passes", t_first_pages_of_the_receipt_passes_start_their_passes},
            {"a_receipt_call_opens_or_counts_the_detail_window", t_a_receipt_call_opens_or_counts_the_detail_window},
            {"ended_for_no_call_or_another_call_changes_nothing", t_ended_for_no_call_or_another_call_changes_nothing},
            {"a_success_records_the_time_and_clears_the_streaks", t_a_success_records_the_time_and_clears_the_streaks},
            {"an_end_of_unknown_time_keeps_the_last_ok_time", t_an_end_of_unknown_time_keeps_the_last_ok_time},
            {"items_pages_move_the_cursor_and_the_last_ends_the_pull",
             t_items_pages_move_the_cursor_and_the_last_ends_the_pull},
            {"a_pull_stops_after_eight_pages", t_a_pull_stops_after_eight_pages},
            {"a_completed_pass_sets_the_mark_at_its_end", t_a_completed_pass_sets_the_mark_at_its_end},
            {"an_overflowed_pass_sets_no_mark", t_an_overflowed_pass_sets_no_mark},
            {"a_mark_sent_by_the_first_page_is_cleared", t_a_mark_sent_by_the_first_page_is_cleared},
            {"a_pass_stops_after_twenty_pages_without_a_mark", t_a_pass_stops_after_twenty_pages_without_a_mark},
            {"deleted_and_open_passes_page_and_end", t_deleted_and_open_passes_page_and_end},
            {"side_passes_stop_after_ten_pages", t_side_passes_stop_after_ten_pages},
            {"a_fetched_receipt_leaves_the_queue_and_is_remembered",
             t_a_fetched_receipt_leaves_the_queue_and_is_remembered},
            {"a_done_push_asks_for_a_pull", t_a_done_push_asks_for_a_pull},
            {"queued_appends_new_ids_only", t_queued_appends_new_ids_only},
            {"an_overflow_of_a_completed_pass_marks_the_pass", t_an_overflow_of_a_completed_pass_marks_the_pass},
            {"a_full_queue_drops_ids_and_marks_the_pass", t_a_full_queue_drops_ids_and_marks_the_pass},
            {"a_sync_request_wants_everything_and_clears_the_back_off",
             t_a_sync_request_wants_everything_and_clears_the_back_off},
            {"a_sync_request_keeps_a_rate_limit", t_a_sync_request_keeps_a_rate_limit},
            {"a_sync_request_for_another_adapter_changes_nothing", t_a_sync_request_for_another_adapter_changes_nothing},
            {"every_signal_applied_twice_is_once", t_every_signal_applied_twice_is_once},
            {"other_kinds_and_a_tick_change_nothing_in_an_empty_state",
             t_other_kinds_and_a_tick_change_nothing_in_an_empty_state})
