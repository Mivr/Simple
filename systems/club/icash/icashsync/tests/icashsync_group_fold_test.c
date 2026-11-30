#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static void start(uint16_t op, uint32_t offset) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, offset);
    sfx_in_flight(op, &arg);
}

static icash_done_t page(uint8_t flags, uint32_t rows, uint32_t total) {
    icash_done_t done = sfx_done(ICASH_ANSWER_DATA, flags, rows);
    done.put = rows;
    done.total = total;
    done.last_id = 40 + rows;
    return done;
}

static void list_ends(uint32_t offset, uint32_t rows, uint32_t total) {
    sync_slice()->op = 0;
    start(ICASH_OP_GROUPS, offset);
    sfx_finish(page(ICASH_DONE_END, rows, total), CLUB_NET_OK, SFX_EVENING + 1);
}

static void t_a_first_group_page_starts_the_pull_in_the_group_phase(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    s->pull_wanted = 1;
    s->pull_offset = 300;
    s->pull_phase = ICASH_PHASE_ITEMS;
    s->skipped = 4;
    s->sort_off = 1;
    start(ICASH_OP_GROUPS, 0);
    CHECK_EQ_U64(t, s->pull_active, 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_GROUPS);
    CHECK_EQ_U64(t, s->pull_wanted, 0);
    CHECK_EQ_I64(t, s->pull_started_utc, SFX_EVENING);
    CHECK_EQ_U64(t, s->pull_offset, 0);
    CHECK_EQ_U64(t, s->pull_unsorted, 0);
    CHECK_EQ_U64(t, s->skipped, 0);
}

static void t_a_complete_list_marks_the_groups_listed_and_turns_to_the_items(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    s->sort_off = 1;
    s->groups_before_push = 1;
    start(ICASH_OP_GROUPS, 0);
    sfx_finish(page(ICASH_DONE_END, 20, 20), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, s->groups_listed, 1);
    CHECK_EQ_U64(t, s->groups_before_push, 0);
    CHECK_EQ_U64(t, s->pull_active, 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_ITEMS);
    CHECK_EQ_U64(t, s->pull_offset, 0);
    CHECK_EQ_U64(t, s->pull_prev, 0);
    CHECK_EQ_U64(t, s->pull_count, 0);
    CHECK_EQ_U64(t, s->pull_unsorted, 1);
    CHECK_EQ_I64(t, s->pull_done_utc, 0);
    CHECK_EQ_I64(t, s->last_ok_utc, SFX_EVENING + 1);
}

static void t_the_item_pages_keep_what_the_group_list_skipped(ctest_t *t) {
    icash_done_t done = page(ICASH_DONE_END, 20, 20);
    sfx_reset();
    start(ICASH_OP_GROUPS, 0);
    done.skipped = 2;
    sfx_finish(done, CLUB_NET_OK, SFX_EVENING + 1);
    start(ICASH_OP_ITEMS, 0);
    CHECK_EQ_U64(t, sync_slice()->skipped, 2);
    CHECK_EQ_U64(t, sync_slice()->pull_phase, ICASH_PHASE_ITEMS);
}

static void t_a_short_page_below_the_total_is_continued_at_its_end(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    icash_done_t done = page(ICASH_DONE_UNSORTED, 30, 50);
    sfx_reset();
    start(ICASH_OP_GROUPS, 0);
    sfx_finish(done, CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_GROUPS);
    CHECK_EQ_U64(t, s->pull_offset, 30);
    CHECK_EQ_U64(t, s->pull_prev, 70);
    CHECK_EQ_U64(t, s->pull_count, 30);
    CHECK_EQ_U64(t, s->pull_unsorted, 1);
    CHECK_EQ_U64(t, s->groups_listed, 0);
    list_ends(30, 20, 50);
    CHECK_EQ_U64(t, s->groups_listed, 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_ITEMS);
}

static void t_a_list_without_a_valid_total_concludes_nothing(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    s->groups_before_push = 1;
    start(ICASH_OP_GROUPS, 0);
    list_ends(0, 20, 0);
    CHECK_EQ_U64(t, s->groups_listed, 0);
    CHECK_EQ_U64(t, s->groups_before_push, 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_ITEMS);
    list_ends(0, 20, 12);
    CHECK_EQ_U64(t, s->groups_listed, 0);
}

static void t_an_empty_list_neither_lists_nor_clears_a_lost_add(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    s->groups_before_push = 1;
    list_ends(0, 0, 0);
    CHECK_EQ_U64(t, s->groups_listed, 0);
    CHECK_EQ_U64(t, s->groups_before_push, 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_ITEMS);
}

static void t_the_group_list_stops_after_two_hundred_rows(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    start(ICASH_OP_GROUPS, 0);
    sfx_finish(page(0, 100, 500), CLUB_NET_OK, SFX_EVENING + 1);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_GROUPS);
    start(ICASH_OP_GROUPS, 100);
    sfx_finish(page(0, 100, 500), CLUB_NET_OK, SFX_EVENING + 2);
    CHECK_EQ_U64(t, s->pull_phase, ICASH_PHASE_ITEMS);
    CHECK_EQ_U64(t, s->pull_offset, 0);
    CHECK_EQ_U64(t, s->groups_listed, 0);
    CHECK_EQ_U64(t, s->pull_active, 1);
}

static void fail_groups(uint8_t outcome, uint8_t answer) {
    sfx_reset();
    start(ICASH_OP_GROUPS, 0);
    sfx_finish(page(0, 100, 300), CLUB_NET_OK, SFX_EVENING);
    start(ICASH_OP_GROUPS, 100);
    sfx_finish(sfx_done(answer, 0, 0), outcome, SFX_EVENING + 10);
}

static void t_an_unusable_group_list_backs_off_and_turns_to_the_items(ctest_t *t) {
    const uint8_t unusable[] = {CLUB_NET_REFUSED, CLUB_NET_BAD_ANSWER, CLUB_NET_TOO_LARGE};
    size_t index;
    for (index = 0; index < sizeof unusable; index++) {
        fail_groups(unusable[index], ICASH_ANSWER_MALFORMED);
        CHECK_EQ_U64(t, sync_slice()->pull_phase, ICASH_PHASE_ITEMS);
        CHECK_EQ_U64(t, sync_slice()->pull_offset, 0);
        CHECK_EQ_U64(t, sync_slice()->pull_active, 1);
        CHECK_EQ_U64(t, sync_slice()->pull_wanted, 0);
        CHECK_EQ_U64(t, sync_slice()->groups_listed, 0);
        CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + 10 + ICASH_RETRY_BASE_S);
        CHECK_EQ_U64(t, sync_slice()->last_outcome, unusable[index]);
    }
}

static void t_other_group_list_failures_ask_the_same_page_again(ctest_t *t) {
    const uint8_t again[] = {CLUB_NET_TIMEOUT, CLUB_NET_UNREACHABLE, CLUB_NET_UNAUTHORIZED, CLUB_NET_LIMITED};
    size_t index;
    for (index = 0; index < sizeof again; index++) {
        fail_groups(again[index], ICASH_ANSWER_NONE);
        CHECK_EQ_U64(t, sync_slice()->pull_phase, ICASH_PHASE_GROUPS);
        CHECK_EQ_U64(t, sync_slice()->pull_offset, 100);
        CHECK(t, sync_slice()->retry_at_utc > SFX_EVENING + 10);
    }
    fail_groups(CLUB_NET_REFUSED, ICASH_ANSWER_SESSION_LOST);
    CHECK_EQ_U64(t, sync_slice()->pull_phase, ICASH_PHASE_GROUPS);
    CHECK_EQ_U64(t, sync_slice()->pull_offset, 100);
}

static void t_a_category_write_that_succeeds_wants_a_pull(ctest_t *t) {
    sfx_reset();
    start(ICASH_OP_GROUP_ADD, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_CHANGE_DONE, 0, 0), CLUB_NET_OK, SFX_EVENING);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
    CHECK_EQ_I64(t, sync_slice()->last_ok_utc, SFX_EVENING);
    sync_slice()->pull_wanted = 0;
    start(ICASH_OP_GROUP_UPDATE, 0);
    sfx_finish(sfx_done(ICASH_ANSWER_CHANGE_REFUSED, 0, 0), CLUB_NET_REFUSED, SFX_EVENING + 1);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
    CHECK_EQ_U64(t, sync_slice()->last_outcome, CLUB_NET_REFUSED);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, 0);
}

static void end_category_write(uint16_t op, uint8_t note, uint8_t outcome) {
    ev_t ended;
    sfx_reset();
    sync_slice()->groups_listed = 1;
    start(op, 0);
    ended = sfx_ended(sync_slice()->call, note, outcome, NULL, SFX_EVENING + 5);
    sfx_fold(&ended);
}

static void t_a_category_add_of_unknown_outcome_waits_for_a_list(ctest_t *t) {
    const uint8_t unknown[] = {CLUB_NET_TIMEOUT, CLUB_NET_UNREACHABLE, CLUB_NET_BAD_ANSWER, CLUB_NET_TOO_LARGE};
    size_t index;
    for (index = 0; index < sizeof unknown; index++) {
        end_category_write(ICASH_OP_GROUP_ADD, ICASH_NOTE_NONE, unknown[index]);
        CHECK_EQ_U64(t, sync_slice()->groups_before_push, 1);
        CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
        CHECK_EQ_U64(t, sync_slice()->pull_before_push, 0);
        CHECK_EQ_I64(t, sync_slice()->retry_at_utc, SFX_EVENING + 5 + ICASH_RETRY_BASE_S);
    }
    end_category_write(ICASH_OP_GROUP_ADD, ICASH_NOTE_GIVEN_UP, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, sync_slice()->groups_before_push, 1);
    end_category_write(ICASH_OP_GROUP_ADD, ICASH_NOTE_NONE, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_U64(t, sync_slice()->groups_before_push, 0);
    end_category_write(ICASH_OP_GROUP_UPDATE, ICASH_NOTE_NONE, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, sync_slice()->groups_before_push, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 0);
}

static void t_a_stale_category_write_waits_for_a_fresh_list(ctest_t *t) {
    end_category_write(ICASH_OP_GROUP_UPDATE, ICASH_NOTE_STALE, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, sync_slice()->op, 0);
    CHECK_EQ_U64(t, sync_slice()->groups_before_push, 1);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 1);
    CHECK_EQ_I64(t, sync_slice()->retry_at_utc, 0);
    CHECK_EQ_I64(t, sync_slice()->last_failure_utc, 0);
    end_category_write(ICASH_OP_UPDATE, ICASH_NOTE_STALE, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, sync_slice()->groups_before_push, 0);
    CHECK_EQ_U64(t, sync_slice()->pull_wanted, 0);
}

static void t_every_new_row_applied_twice_is_once(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    icash_done_t done = page(ICASH_DONE_END, 20, 20);
    ev_t started, ended;
    sfx_reset();
    started = sfx_started(1, ICASH_OP_GROUPS, &arg);
    CHECK(t, sfx_twice_is_once(&started));
    ended = sfx_ended(1, ICASH_NOTE_NONE, CLUB_NET_OK, &done, SFX_EVENING + 1);
    CHECK(t, sfx_twice_is_once(&ended));
    started = sfx_started(2, ICASH_OP_GROUP_ADD, &arg);
    CHECK(t, sfx_twice_is_once(&started));
    ended = sfx_ended(2, ICASH_NOTE_NONE, CLUB_NET_TIMEOUT, NULL, SFX_EVENING + 2);
    CHECK(t, sfx_twice_is_once(&ended));
}

CTEST_SUITE("icashsync_group_fold",
            {"a_first_group_page_starts_the_pull_in_the_group_phase",
             t_a_first_group_page_starts_the_pull_in_the_group_phase},
            {"a_complete_list_marks_the_groups_listed_and_turns_to_items",
             t_a_complete_list_marks_the_groups_listed_and_turns_to_the_items},
            {"the_item_pages_keep_what_the_group_list_skipped", t_the_item_pages_keep_what_the_group_list_skipped},
            {"a_short_page_below_the_total_is_continued_at_its_end",
             t_a_short_page_below_the_total_is_continued_at_its_end},
            {"a_list_without_a_valid_total_concludes_nothing", t_a_list_without_a_valid_total_concludes_nothing},
            {"an_empty_list_neither_lists_nor_clears_a_lost_add", t_an_empty_list_neither_lists_nor_clears_a_lost_add},
            {"the_group_list_stops_after_two_hundred_rows", t_the_group_list_stops_after_two_hundred_rows},
            {"an_unusable_group_list_backs_off_and_turns_to_the_items",
             t_an_unusable_group_list_backs_off_and_turns_to_the_items},
            {"other_group_list_failures_ask_the_same_page_again",
             t_other_group_list_failures_ask_the_same_page_again},
            {"a_category_write_that_succeeds_wants_a_pull", t_a_category_write_that_succeeds_wants_a_pull},
            {"a_category_add_of_unknown_outcome_waits_for_a_list",
             t_a_category_add_of_unknown_outcome_waits_for_a_list},
            {"a_stale_category_write_waits_for_a_fresh_list", t_a_stale_category_write_waits_for_a_fresh_list},
            {"every_new_row_applied_twice_is_once", t_every_new_row_applied_twice_is_once})
