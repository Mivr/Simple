#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static void start(uint16_t op, uint32_t id) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    arg.id = id;
    sfx_in_flight(op, &arg);
}

static void fail_now(uint8_t outcome, int64_t now) {
    sfx_finish(sfx_done(ICASH_ANSWER_NONE, 0, 0), outcome, now);
}

static void end_with_note(uint8_t note, uint8_t outcome, int64_t now) {
    icash_done_t done = sfx_done(ICASH_ANSWER_NONE, 0, 0);
    ev_t ended = sfx_ended(sync_slice()->call, note, outcome, &done, now);
    sfx_fold(&ended);
}

static void end_limited(uint16_t retry_after_s, int64_t now) {
    ev_t ended = sfx_ended_limited(sync_slice()->call, retry_after_s, now);
    sfx_fold(&ended);
}

static void t_failures_back_off_from_one_minute_doubling_to_fifteen(ctest_t *t) {
    const int64_t waits[] = {60, 120, 240, 480, 900, 900, 900, 900, 900, 900};
    size_t index;
    sfx_reset();
    for (index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        int64_t now = SFX_EVENING + (int64_t)index * 1000;
        start(ICASH_OP_COMPLETED, 0);
        fail_now(CLUB_NET_UNREACHABLE, now);
        CHECK_EQ_I64(t, sync_slice()->retry_at_utc - now, waits[index]);
        CHECK_EQ_I64(t, sync_slice()->last_failure_utc, now);
    }
    CHECK_EQ_U64(t, sync_slice()->fail_streak, 8);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_UNREACHABLE);
}

static void t_every_failing_outcome_backs_off_and_is_recorded(ctest_t *t) {
    const uint8_t outcomes[] = {CLUB_NET_REFUSED, CLUB_NET_UNREACHABLE, CLUB_NET_TIMEOUT, CLUB_NET_BAD_ANSWER,
                                CLUB_NET_TOO_LARGE, CLUB_NET_UNAUTHORIZED};
    size_t index;
    for (index = 0; index < sizeof outcomes; index++) {
        sfx_reset();
        start(ICASH_OP_DELETED, 0);
        fail_now(outcomes[index], SFX_EVENING);
        CHECK_EQ_U64(t, sync_slice()->last_outcome, outcomes[index]);
        CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + ICASH_RETRY_BASE_S);
        CHECK_EQ_U64(t, sync_slice()->op, 0);
    }
}

static void t_a_rate_limit_waits_for_its_retry_after(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ITEMS, 0);
    end_limited(45, SFX_EVENING);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + 45);
    CHECK_EQ_U64(t, sync_slice()->limited_streak, 1);
    CHECK_EQ_U64(t, sync_slice()->fail_streak, 0);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, sync_slice()->pull_active, 1);
}

static void t_a_rate_limit_without_retry_after_doubles_from_ten_seconds(ctest_t *t) {
    const int64_t waits[] = {10, 20, 40, 80, 160, 320, 640, 900, 900};
    size_t index;
    sfx_reset();
    for (index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        int64_t now = SFX_EVENING + (int64_t)index * 1000;
        start(ICASH_OP_OPEN, 0);
        end_limited(0, now);
        CHECK_EQ_I64(t, sync_slice()->retry_at_utc - now, waits[index]);
    }
}

static void t_a_retry_after_above_an_hour_is_cut_to_an_hour(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_COMPLETED, 0);
    end_limited(50000, SFX_EVENING);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + ICASH_RETRY_AFTER_MAX_S);
}

static void t_a_rate_limited_detail_pauses_details_only(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_RECEIPT, 31);
    end_limited(300, SFX_EVENING + 5);
    CHECK_EQ_I64(t, sync_slice()->detail_pause_utc, SFX_EVENING + 305);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + 5 + ICASH_LIMITED_BASE_S);
    CHECK_EQ_U64(t, sync_slice()->limited_streak, 0);
}

static void t_a_rate_limited_detail_without_retry_after_waits_for_the_window(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_RECEIPT, 31);
    end_limited(0, SFX_EVENING + 100);
    CHECK_EQ_I64(t, sync_slice()->detail_pause_utc, SFX_EVENING + ICASH_DETAIL_WINDOW_S);
    start(ICASH_OP_RECEIPT, 31);
    sync_slice()->detail_window_utc = SFX_EVENING - 3500;
    end_limited(0, SFX_EVENING + 200);
    CHECK_EQ_I64(t, sync_slice()->detail_pause_utc, SFX_EVENING + 200 + ICASH_DETAIL_PAUSE_S);
}

static void t_an_add_of_unknown_outcome_wants_a_pull_before_the_next_push(ctest_t *t) {
    const uint8_t unknown[] = {CLUB_NET_TIMEOUT, CLUB_NET_UNREACHABLE, CLUB_NET_BAD_ANSWER, CLUB_NET_TOO_LARGE};
    size_t index;
    for (index = 0; index < sizeof unknown; index++) {
        sfx_reset();
        start(ICASH_OP_ADD, SFX_CHANGE);
        fail_now(unknown[index], SFX_EVENING);
        CHECK_EQ_U64(t, sync_slice()->pull_before_push, 1);
        CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
    }
    sfx_reset();
    start(ICASH_OP_ADD, SFX_CHANGE);
    end_with_note(ICASH_NOTE_GIVEN_UP, CLUB_NET_TIMEOUT, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_before_push, 1);
}

static void t_an_add_that_surely_did_not_land_or_an_update_needs_no_pull_first(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ADD, SFX_CHANGE);
    fail_now(CLUB_NET_UNAUTHORIZED, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_before_push, 0);
    start(ICASH_OP_ADD, SFX_CHANGE);
    end_limited(0, SFX_EVENING + 100);
    CHECK_EQ_U64(t, sync_slice()->pull_before_push, 0);
    start(ICASH_OP_UPDATE, SFX_CHANGE);
    fail_now(CLUB_NET_TIMEOUT, SFX_EVENING + 200);
    CHECK_EQ_U64(t, sync_slice()->pull_before_push, 0);
}

static void queue_one(uint32_t receipt) {
    ev_t queued = sfx_queued(ICASH_PASS_COMPLETED, &receipt, 1, 0);
    sfx_fold(&queued);
}

static void t_three_unreadable_answers_drop_the_head_as_skipped(ctest_t *t) {
    int64_t now = SFX_EVENING;
    sfx_reset();
    queue_one(41);
    queue_one(42);
    start(ICASH_OP_RECEIPT, 41);
    fail_now(CLUB_NET_REFUSED, now);
    start(ICASH_OP_RECEIPT, 41);
    fail_now(CLUB_NET_BAD_ANSWER, now + 100);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 41);
    CHECK_EQ_U64(t, sync_slice()->head_attempts, 2);
    start(ICASH_OP_RECEIPT, 41);
    fail_now(CLUB_NET_TOO_LARGE, now + 300);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 42);
    CHECK_EQ_U64(t, sync_slice()->head_attempts, 0);
    CHECK_EQ_U64(t, icash_skipped(sync_slice()), 1);
    CHECK_EQ_U64(t, sync_slice()->fetched[0].receipt, 41);
    CHECK_EQ_U64(t, sync_slice()->fetched[0].status, ICASH_FETCHED_SKIPPED);
}

static void t_a_detail_that_times_out_is_not_an_attempt(ctest_t *t) {
    sfx_reset();
    queue_one(41);
    start(ICASH_OP_RECEIPT, 41);
    fail_now(CLUB_NET_TIMEOUT, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->head_attempts, 0);
    CHECK_EQ_U64(t, icash_queue_head(sync_slice()), 41);
}

static void t_a_failure_keeps_the_cursor_so_the_page_is_asked_again(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    sfx_reset();
    sfx_in_flight(ICASH_OP_COMPLETED, &arg);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, 0, 100), CLUB_NET_OK, SFX_EVENING);
    arg.offset = 100;
    sfx_in_flight(ICASH_OP_COMPLETED, &arg);
    fail_now(CLUB_NET_TIMEOUT, SFX_EVENING + 10);
    CHECK_EQ_U64(t, sync_slice()->pass_active, 1);
    CHECK_EQ_U64(t, sync_slice()->pass_offset, 100);
}

static void t_a_build_refusal_records_not_configured_and_waits_fifteen_minutes(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ITEMS, 0);
    end_with_note(ICASH_NOTE_NOT_CONFIGURED, CLUB_NET_REFUSED, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->not_configured, 1);
    CHECK_EQ_I64(t, sync_slice()->config_retry_utc, SFX_EVENING + ICASH_CONFIG_RETRY_S);
    CHECK_EQ_I64(t, sync_slice()->last_failure_utc, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_U64(t, sync_slice()->fail_streak, 0);
}

static void t_a_stale_push_changes_nothing_but_ends_the_call(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_UPDATE, SFX_CHANGE);
    sfx_copy = *sync_slice();
    end_with_note(ICASH_NOTE_STALE, CLUB_NET_REFUSED, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->op, 0);
    sfx_copy.op = 0;
    CHECK_EQ_MEM(t, sync_slice(), sizeof sfx_copy, &sfx_copy, sizeof sfx_copy);
}

static void t_logins_and_lost_sessions_count_until_the_fourth_is_a_failure(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ITEMS, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_LOGGED_IN, 0, 0), CLUB_NET_OK, SFX_EVENING);
    start(ICASH_OP_ITEMS, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_SESSION_LOST, 0, 0), CLUB_NET_REFUSED, SFX_EVENING + 1);
    start(ICASH_OP_ITEMS, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_LOGGED_IN, 0, 0), CLUB_NET_OK, SFX_EVENING + 2);
    CHECK_EQ_U64(t, sync_slice()->relogins, 3);
    CHECK_EQ_I64(t, sync_slice()->last_ok_utc, 0);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 0);
    start(ICASH_OP_ITEMS, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_SESSION_LOST, 0, 0), CLUB_NET_REFUSED, SFX_EVENING + 3);
    CHECK_EQ_U64(t, sync_slice()->relogins, 0);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + 3 + ICASH_RETRY_BASE_S);
}

static void t_a_refused_sort_restarts_the_pull_unsorted(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ITEMS, 0);
    sync_slice()->pull_offset = 200;
    sync_slice()->pull_prev = 4300;
    sfx_finish(sfx_done(ICASH_ANSWER_SORT_REFUSED, 0, 0), CLUB_NET_REFUSED, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->sort_off, 1);
    CHECK_EQ_U64(t, sync_slice()->pull_unsorted, 1);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_prev, 0);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, 0);
}

static void t_a_refused_change_is_a_failure_without_back_off(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_ADD, SFX_CHANGE);
    sfx_finish(sfx_done(ICASH_ANSWER_CHANGE_REFUSED, 0, 0), CLUB_NET_REFUSED, SFX_EVENING);
    CHECK_EQ_I64(t, sync_slice()->last_failure_utc, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, 0);
    CHECK_EQ_U64(t, sync_slice()->fail_streak, 0);
}

static void t_the_status_reports_the_last_failure_and_counts(ctest_t *t) {
    club_sync_status_t status;
    ev_t counts = sfx_counts(3, 1);
    sfx_reset();
    CHECK(t, !icash_status(NULL, &status));
    CHECK(t, !icash_status(sync_slice(), NULL));
    sfx_fold(&counts);
    start(ICASH_OP_DELETED, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0), CLUB_NET_OK, SFX_EVENING);
    start(ICASH_OP_OPEN, 0);
    fail_now(CLUB_NET_TIMEOUT, SFX_EVENING + 5);
    start(ICASH_OP_OPEN, 0);
    sync_slice()->skipped = 70000;
    CHECK(t, icash_status(sync_slice(), &status));
    CHECK_EQ_I64(t, status.last_ok_utc, SFX_EVENING);
    CHECK_EQ_I64(t, status.last_failure_utc, SFX_EVENING + 5);
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, status.waiting_changes, 3);
    CHECK_EQ_U64(t, status.failed_changes, 1);
    CHECK_EQ_U64(t, status.in_flight, 1);
    CHECK_EQ_U64(t, status.skipped_records, UINT16_MAX);
}

CTEST_SUITE("icashsync_backoff",
            {"failures_back_off_from_one_minute_doubling_to_fifteen", t_failures_back_off_from_one_minute_doubling_to_fifteen},
            {"every_failing_outcome_backs_off_and_is_recorded", t_every_failing_outcome_backs_off_and_is_recorded},
            {"a_rate_limit_waits_for_its_retry_after", t_a_rate_limit_waits_for_its_retry_after},
            {"a_rate_limit_without_retry_after_doubles_from_ten_seconds",
             t_a_rate_limit_without_retry_after_doubles_from_ten_seconds},
            {"a_retry_after_above_an_hour_is_cut_to_an_hour", t_a_retry_after_above_an_hour_is_cut_to_an_hour},
            {"a_rate_limited_detail_pauses_details_only", t_a_rate_limited_detail_pauses_details_only},
            {"a_rate_limited_detail_without_retry_after_waits_for_window",
             t_a_rate_limited_detail_without_retry_after_waits_for_the_window},
            {"an_add_of_unknown_outcome_wants_a_pull_before_the_next_push",
             t_an_add_of_unknown_outcome_wants_a_pull_before_the_next_push},
            {"an_add_that_surely_did_not_land_or_an_update_needs_no_pull",
             t_an_add_that_surely_did_not_land_or_an_update_needs_no_pull_first},
            {"three_unreadable_answers_drop_the_head_as_skipped", t_three_unreadable_answers_drop_the_head_as_skipped},
            {"a_detail_that_times_out_is_not_an_attempt", t_a_detail_that_times_out_is_not_an_attempt},
            {"a_failure_keeps_the_cursor_so_the_page_is_asked_again",
             t_a_failure_keeps_the_cursor_so_the_page_is_asked_again},
            {"a_build_refusal_records_not_configured_and_waits", t_a_build_refusal_records_not_configured_and_waits_fifteen_minutes},
            {"a_stale_push_changes_nothing_but_ends_the_call", t_a_stale_push_changes_nothing_but_ends_the_call},
            {"logins_and_lost_sessions_count_until_the_fourth_fails",
             t_logins_and_lost_sessions_count_until_the_fourth_is_a_failure},
            {"a_refused_sort_restarts_the_pull_unsorted", t_a_refused_sort_restarts_the_pull_unsorted},
            {"a_refused_change_is_a_failure_without_back_off", t_a_refused_change_is_a_failure_without_back_off},
            {"the_status_reports_the_last_failure_and_counts", t_the_status_reports_the_last_failure_and_counts})
